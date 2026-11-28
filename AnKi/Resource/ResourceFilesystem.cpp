// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#include <AnKi/Resource/ResourceFilesystem.h>
#include <AnKi/Util/Filesystem.h>
#include <AnKi/Util/Tracer.h>
#include <ZLib/contrib/minizip/unzip.h>
#if ANKI_OS_ANDROID
#	include <android_native_app_glue.h>
#endif
#include <filesystem>

namespace anki {

static Error tokenizePath(CString path, ResourceString& actualPath, ResourceStringList& includedWords, ResourceStringList& excludedWords)
{
	ResourceStringList tokens;
	tokens.splitString(path, '|');

	const PtrSize count = tokens.getSize();
	if(count != 1 && count != 2)
	{
		ANKI_RESOURCE_LOGE("Tokenization of path failed: {}", path);
		return Error::kUserData;
	}

	actualPath = tokens.getFront();

	// Further tokenization
	if(count == 2)
	{
		const ResourceString excludeInclude = *(tokens.getBegin() + 1);

		ResourceStringList tokens;
		tokens.splitString(excludeInclude, ',');

		for(const auto& word : tokens)
		{
			if(word[0] == '!')
			{
				ResourceString w(&word[1], word.getEnd());
				excludedWords.emplaceBack(std::move(w));
			}
			else
			{
				includedWords.emplaceBack(word);
			}
		}
	}

	return Error::kNone;
}

// C resource file
class CResourceFile final : public ResourceFile
{
public:
	File m_file;

	Error read(void* buff, PtrSize size) override
	{
		ANKI_TRACE_SCOPED_EVENT(RsrcFileRead);
		return m_file.read(buff, size);
	}

	Error readAllText(ResourceString& out) override
	{
		ANKI_TRACE_SCOPED_EVENT(RsrcFileRead);
		return m_file.readAllText(out);
	}

	Error readU32(U32& u) override
	{
		ANKI_TRACE_SCOPED_EVENT(RsrcFileRead);
		return m_file.readU32(u);
	}

	Error readF32(F32& f) override
	{
		ANKI_TRACE_SCOPED_EVENT(RsrcFileRead);
		return m_file.readF32(f);
	}

	Error seek(PtrSize offset, FileSeekOrigin origin) override
	{
		return m_file.seek(offset, origin);
	}

	PtrSize getSize() const override
	{
		return m_file.getSize();
	}
};

// ZIP file
class ZipResourceFile final : public ResourceFile
{
public:
	unzFile m_archive = nullptr;
	PtrSize m_size = 0;

	~ZipResourceFile()
	{
		if(m_archive)
		{
			// It's open
			unzClose(m_archive);
			m_archive = nullptr;
			m_size = 0;
		}
	}

	Error open(CString archive, CString archivedFname)
	{
		// Open archive
		m_archive = unzOpen(&archive[0]);
		if(m_archive == nullptr)
		{
			ANKI_RESOURCE_LOGE("Failed to open archive");
			return Error::kFileAccess;
		}

		// Locate archived
		const int caseSensitive = 1;
		if(unzLocateFile(m_archive, &archivedFname[0], caseSensitive) != UNZ_OK)
		{
			ANKI_RESOURCE_LOGE("Failed to locate file in archive");
			return Error::kFileAccess;
		}

		// Open file
		if(unzOpenCurrentFile(m_archive) != UNZ_OK)
		{
			ANKI_RESOURCE_LOGE("unzOpenCurrentFile() failed");
			return Error::kFileAccess;
		}

		// Get size just in case
		unz_file_info zinfo;
		zinfo.uncompressed_size = 0;
		unzGetCurrentFileInfo(m_archive, &zinfo, nullptr, 0, nullptr, 0, nullptr, 0);
		m_size = zinfo.uncompressed_size;
		ANKI_ASSERT(m_size != 0);

		return Error::kNone;
	}

	void close()
	{
		if(m_archive)
		{
			unzClose(m_archive);
			m_archive = nullptr;
			m_size = 0;
		}
	}

	Error read(void* buff, PtrSize size) override
	{
		ANKI_TRACE_SCOPED_EVENT(RsrcFileRead);

		I64 readSize = unzReadCurrentFile(m_archive, buff, U32(size));

		if(I64(size) != readSize)
		{
			ANKI_RESOURCE_LOGE("File read failed");
			return Error::kFileAccess;
		}

		return Error::kNone;
	}

	Error readAllText(ResourceString& out) override
	{
		ANKI_ASSERT(m_size);
		out = ResourceString('?', m_size);
		return read(&out[0], m_size);
	}

	Error readU32(U32& u) override
	{
		// Assume machine and file have same endianness
		ANKI_CHECK(read(&u, sizeof(u)));
		return Error::kNone;
	}

	Error readF32(F32& u) override
	{
		// Assume machine and file have same endianness
		ANKI_CHECK(read(&u, sizeof(u)));
		return Error::kNone;
	}

	Error seek(PtrSize offset, FileSeekOrigin origin) override
	{
		// Rewind if needed
		if(origin == FileSeekOrigin::kBeginning)
		{
			if(unzCloseCurrentFile(m_archive) || unzOpenCurrentFile(m_archive))
			{
				ANKI_RESOURCE_LOGE("Rewind failed");
				return Error::kFunctionFailed;
			}
		}

		// Move forward by reading dummy data
		Array<char, 128> buff;
		while(offset != 0)
		{
			PtrSize toRead = min<PtrSize>(offset, sizeof(buff));
			ANKI_CHECK(read(&buff[0], toRead));
			offset -= toRead;
		}

		return Error::kNone;
	}

	PtrSize getSize() const override
	{
		ANKI_ASSERT(m_size > 0);
		return m_size;
	}
};

ResourceFilesystem::~ResourceFilesystem()
{
}

Error ResourceFilesystem::init()
{
	return refreshAll();
}

Error ResourceFilesystem::addNewPath(CString path_, const ResourceStringList& includedStrings, const ResourceStringList& excludedStrings,
									 DataPaths& dataPaths)
{
	if(path_.isEmpty())
	{
		ANKI_RESOURCE_LOGE("Empty path");
		return Error::kUserData;
	}

	// Remove the last /
	ResourceString pathWithoutSlash;
	CString path;
	if(path_[path_.getLength() - 1] == '/')
	{
		pathWithoutSlash = ResourceString(path_.getBegin(), path_.getEnd() - 1);
		path = pathWithoutSlash;
	}
	else
	{
		path = path_;
	}

	for(const DataPath& dpath : dataPaths.m_dataPaths)
	{
		if(dpath.m_path == path)
		{
			ANKI_RESOURCE_LOGE("Can't include the same data path more than once: {}", path);
			return Error::kUserData;
		}
	}

	ANKI_RESOURCE_LOGI("Adding new resource path: {}", path);

	U32 fileCount = 0; // Count files manually because it's slower to get that number from the list
	ResourceStringList filepathList;
	constexpr CString archiveExtension(".ankizip");
	constexpr CString allowedExtensions[] = {".ankiprog", ".ankiprogbin", ".ankitex", ".ankimtl", ".ankimesh", ".ankiskel", ".ankianim", ".ankiscene",
											 ".ankipart", ".png",         ".jpg",     ".jpeg",    ".tga",      ".lua",      ".ttf"};

	auto endsWith = [](CString str, CString suffix) -> Bool {
		const PtrSize len = str.getLength();
		const PtrSize suffixLen = suffix.getLength();
		return len >= suffixLen && memcmp(str.cstr() + len - suffixLen, suffix.cstr(), suffixLen) == 0;
	};

	auto includePath = [&](CString p) -> Bool {
		Bool extensionGood = false;
		for(CString allowedExtension : allowedExtensions)
		{
			if(endsWith(p, allowedExtension))
			{
				extensionGood = true;
				break;
			}
		}

		if(!extensionGood)
		{
			return false;
		}

		for(const ResourceString& s : excludedStrings)
		{
			const Bool found = p.find(s) != CString::kNpos;
			if(found)
			{
				return false;
			}
		}

		if(!includedStrings.isEmpty())
		{
			for(const ResourceString& s : includedStrings)
			{
				const Bool found = p.find(s) != CString::kNpos;
				if(found)
				{
					return true;
				}
			}

			return false;
		}

		return true;
	};

	DataPath dataPath;
	if(endsWith(path, archiveExtension))
	{
		// It's an archive

		// Open
		unzFile zfile = unzOpen(path.cstr());
		if(!zfile)
		{
			ANKI_RESOURCE_LOGE("Failed to open archive");
			return Error::kFileAccess;
		}

		// List files
		if(unzGoToFirstFile(zfile) != UNZ_OK)
		{
			unzClose(zfile);
			ANKI_RESOURCE_LOGE("unzGoToFirstFile() failed. Empty archive?");
			return Error::kFileAccess;
		}

		do
		{
			Array<Char, 1024> filename;

			unz_file_info info;
			if(unzGetCurrentFileInfo(zfile, &info, &filename[0], filename.getSize(), nullptr, 0, nullptr, 0) != UNZ_OK)
			{
				unzClose(zfile);
				ANKI_RESOURCE_LOGE("unzGetCurrentFileInfo() failed");
				return Error::kFileAccess;
			}

			const Bool itsADir = info.uncompressed_size == 0;
			if(!itsADir && includePath(&filename[0]))
			{
				filepathList.pushBack(filename.getBegin());
				++fileCount;
			}
		} while(unzGoToNextFile(zfile) == UNZ_OK);

		unzClose(zfile);

		dataPath.m_isArchive = true;
	}
#if ANKI_OS_ANDROID
	else if(path == ".apk assets")
	{
		File dirStructureFile;
		ANKI_CHECK(dirStructureFile.open("DirStructure.txt", FileOpenFlag::kRead | FileOpenFlag::kSpecial));

		ResourceString fileTxt;
		ANKI_CHECK(dirStructureFile.readAllText(fileTxt));

		ResourceStringList lines;
		lines.splitString(fileTxt, '\n');

		for(const auto& line : lines)
		{
			if(includePath(line))
			{
				filepathList.pushBack(line);
				++fileCount;
			}
		}

		dataPath.m_isSpecial = true;
	}
#endif
	else
	{
		// It's simple directory

		ANKI_CHECK(walkDirectoryTree(path, [&](WalkDirectoryArgs& args) -> Error {
			if(!args.m_isDirectory && includePath(args.m_path))
			{
				filepathList.pushBack(args.m_path);
				++fileCount;
			}

			return Error::kNone;
		}));
	}

	ANKI_ASSERT(filepathList.getSize() == fileCount);
	if(fileCount == 0)
	{
		ANKI_RESOURCE_LOGW("Ignoring empty resource path: {}", path);
	}
	else
	{
		dataPath.m_path = path;

		dataPath.m_files.resize(fileCount);
		U32 count = 0;
		for(const ResourceString& str : filepathList)
		{
			dataPath.m_files[count].m_filepath = str;
			dataPath.m_files[count].m_filepathHash = str.computeHash();

			// Update the shadow level
			for(DataPath& dp : dataPaths.m_dataPaths)
			{
				for(FileInfo& fi : dp.m_files)
				{
					if(fi.m_filepathHash == dataPath.m_files[count].m_filepathHash)
					{
						// Filepath already exists, the new one shadows it
						ANKI_RESOURCE_LOGV("Resource exists in multiple data paths: {}", str);
						++fi.m_shadowLevel;
						break;
					}
				}
			}

			++count;
		}

		dataPaths.m_dataPaths.emplaceFront(std::move(dataPath));

		ANKI_RESOURCE_LOGI("Added new data path \"{}\" that contains {} files", path, fileCount);
	}

	if(false && dataPaths.m_dataPaths.getSize())
	{
		for(const FileInfo& s : dataPaths.m_dataPaths.getFront().m_files)
		{
			printf("%s\n", s.m_filepath.cstr());
		}
	}

	return Error::kNone;
}

Error ResourceFilesystem::openFile(CString filepath, ResourceFilePtr& filePtr) const
{
	ResourceFile* rfile;

	IntrusiveNoDelPtr<DataPaths> dataPaths = getLatestDataPaths();

	Error err = openFileInternal(*dataPaths, filepath, rfile);

	if(err)
	{
		ANKI_RESOURCE_LOGE("Resource file not found: {}", filepath);
		deleteInstance(ResourceMemoryPool::getSingleton(), rfile);
	}
	else
	{
		ANKI_ASSERT(rfile);
		filePtr.reset(rfile);
	}

	return err;
}

Error ResourceFilesystem::openFileInternal(const DataPaths& dataPaths, CString filepath, ResourceFile*& rfile)
{
	ANKI_RESOURCE_LOGV("Opening resource file: {}", filepath);
	rfile = nullptr;

	std::pair<const FileInfo*, const DataPath*> pair = tryFindFile(dataPaths, filepath);

	if(pair.first)
	{
		// Found

		if(pair.second->m_isArchive)
		{
			ZipResourceFile* file = newInstance<ZipResourceFile>(ResourceMemoryPool::getSingleton());
			rfile = file;

			ANKI_CHECK(file->open(pair.second->m_path.toCString(), pair.first->m_filepath.toCString()));
		}
		else
		{
			ResourceString diskFilepath;
			if(!pair.second->m_isSpecial)
			{
				diskFilepath.format("{}/{}", pair.second->m_path, pair.first->m_filepath);
			}
			else
			{
				diskFilepath = pair.first->m_filepath;
			}

			CResourceFile* file = newInstance<CResourceFile>(ResourceMemoryPool::getSingleton());
			rfile = file;

			FileOpenFlag openFlags = FileOpenFlag::kRead;
			if(pair.second->m_isSpecial)
			{
				openFlags |= FileOpenFlag::kSpecial;
			}

			ANKI_CHECK(file->m_file.open(diskFilepath, openFlags));
		}
	}

#if !ANKI_OS_ANDROID && ANKI_WITH_EDITOR
	// File not found? On Win/Linux try to find it outside the resource dirs
	if(!rfile)
	{
		CResourceFile* file = newInstance<CResourceFile>(ResourceMemoryPool::getSingleton());
		rfile = file;
		ANKI_CHECK(file->m_file.open(filepath, FileOpenFlag::kRead));
	}
#else
	if(!rfile)
	{
		ANKI_RESOURCE_LOGE("Couldn't find file: {}", filepath);
		return Error::kFileNotFound;
	}
#endif

	return Error::kNone;
}

ResourceString ResourceFilesystem::getDiskFilepath(CString filepath) const
{
	IntrusiveNoDelPtr<DataPaths> dataPaths = getLatestDataPaths();
	const std::pair<const FileInfo*, const DataPath*> pair = tryFindFile(*dataPaths, filepath);

	ResourceString out;
	Bool found = false;
	if(pair.first && !pair.second->m_isArchive && !pair.second->m_isSpecial)
	{
		out.format("{}/{}", pair.second->m_path, pair.first->m_filepath);
		found = true;
	}

#if !ANKI_OS_ANDROID && ANKI_WITH_EDITOR
	if(!found)
	{
		// Assume it's not file in a resource dir
		out = filepath;
		found = anki::fileExists(filepath);
	}
#endif

	ANKI_ASSERT(found);
	return out;
}

U64 ResourceFilesystem::getFileUpdateTime(CString filepath) const
{
	ANKI_TRACE_FUNCTION();

	const ResourceString fullFilepath = getDiskFilepath(filepath);

	const std::filesystem::path stdpath = fullFilepath.cstr();
	ANKI_ASSERT(std::filesystem::exists(stdpath));

	const auto timeOfUpdate = std::filesystem::last_write_time(stdpath);
	return std::chrono::time_point_cast<std::chrono::milliseconds>(timeOfUpdate).time_since_epoch().count();
}

Error ResourceFilesystem::refreshAllInternal(IntrusiveNoDelPtr<DataPaths>& dataPaths_)
{
	IntrusiveNoDelPtr<DataPaths> dataPaths(newInstance<DataPaths>(ResourceMemoryPool::getSingleton()));

	ResourceStringList paths;
	paths.splitString(g_cvarRsrcDataPaths, ':');

	// Workaround the fact that : is used in drives in Windows
#if ANKI_OS_WINDOWS
	ResourceStringList paths2;
	ResourceStringList::Iterator it = paths.getBegin();
	while(it != paths.getEnd())
	{
		const ResourceString& s = *it;
		ResourceStringList::Iterator it2 = it + 1;
		if(s.getLength() == 1 && ((s[0] >= 'a' && s[0] <= 'z') || (s[0] >= 'A' && s[0] <= 'Z')) && it2 != paths.getEnd())
		{
			paths2.pushBackFormat("{}:{}", s, *it2);
			++it;
		}
		else
		{
			paths2.pushBack(s);
		}

		++it;
	}

	paths.destroy();
	paths = std::move(paths2);
#endif

	if(paths.getSize() < 1)
	{
		ANKI_RESOURCE_LOGE("Config option \"{}\" is empty", g_cvarRsrcDataPaths.getName());
		return Error::kUserData;
	}

	ANKI_RESOURCE_LOGI("{} value: {}", g_cvarRsrcDataPaths.getName(), CString(g_cvarRsrcDataPaths));

	for(const auto& path : paths)
	{
		ResourceStringList includedStrings;
		ResourceStringList excludedStrings;
		ResourceString actualPath;
		ANKI_CHECK(tokenizePath(path, actualPath, includedStrings, excludedStrings));

		ANKI_CHECK(addNewPath(actualPath, includedStrings, excludedStrings, *dataPaths));
	}

#if ANKI_OS_ANDROID
	// Add the external storage
	ANKI_CHECK(addNewPath(g_androidApp->activity->externalDataPath, {}, {}, *dataPaths));

	// ...and then the apk assets
	ANKI_CHECK(addNewPath(".apk assets", {}, {}, *dataPaths));
#endif

	dataPaths_ = std::move(dataPaths);
	return Error::kNone;
}

Error ResourceFilesystem::refreshAll()
{
	IntrusiveNoDelPtr<DataPaths> newDataPaths;
	ANKI_CHECK(refreshAllInternal(newDataPaths));

	IntrusiveNoDelPtr<DataPaths> oldDataPaths;
	{
		LockGuard lock(m_lock);
		oldDataPaths = std::move(m_latestDataPaths);
		m_latestDataPaths = std::move(newDataPaths);
	}

	return Error::kNone;
}

ResourceString ResourceFilesystem::printTree() const
{
	ResourceStringList list;

	iterateAllDataPaths([&, this](CString path) {
		list.pushBack(path);
		iterateFilepathsInDataPath(path, [&](CString filepath) {
			list.pushBackFormat("\t{}", filepath);
			return FunctorContinue::kContinue;
		});

		return FunctorContinue::kContinue;
	});

	ResourceString out;
	list.join("\n", out);
	return out;
}

std::pair<const ResourceFilesystem::FileInfo*, const ResourceFilesystem::DataPath*> ResourceFilesystem::tryFindFile(const DataPaths& dataPaths,
																													CString filepath)
{
	ResourceStringList tokens;
	U32 shadowLevel = 0;
	if(filepath.find("*") != CString::kNpos)
	{
		// The format is shadowLevel*filepath
		tokens.splitString(filepath, '*');
		ANKI_ASSERT(tokens.getSize() == 2);

		[[maybe_unused]] const Error err = tokens.getFront().toNumber(shadowLevel);
		ANKI_ASSERT(!err);
		filepath = tokens.getBack();
	}

#if !ANKI_WITH_EDITOR
	if(shadowLevel > 0)
	{
		ANKI_RESOURCE_LOGW("Shadowed resources should only be used by the editor: {}*{}", shadowLevel, filepath);
	}
#endif

	const U64 hash = filepath.computeHash();

	for(const DataPath& p : dataPaths.m_dataPaths)
	{
		for(const FileInfo& fsfile : p.m_files)
		{
			if(hash == fsfile.m_filepathHash && shadowLevel == fsfile.m_shadowLevel)
			{
				ANKI_ASSERT(fsfile.m_filepath == filepath);
				return std::make_pair(&fsfile, &p);
			}
		}
	}

	return std::make_pair(nullptr, nullptr);
}

} // end namespace anki
