// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#pragma once

#include <AnKi/Resource/Common.h>
#include <AnKi/Util/String.h>
#include <AnKi/Util/StringList.h>
#include <AnKi/Util/File.h>
#include <AnKi/Util/Ptr.h>
#include <AnKi/Util/CVarSet.h>

namespace anki {

ANKI_CVAR(StringCVar, Rsrc, DataPaths, ".",
		  "The engine loads assets only in from these paths. Separate them with : (it's smart enough to identify drive letters in Windows). After a "
		  "path you can add an optional | and what follows it is a number of words to include or exclude paths. eg. "
		  "my_path|include_this,include_that,!exclude_this")

// Resource filesystem file. An interface that abstracts the resource file.
class ResourceFile
{
public:
	ResourceFile() = default;

	ResourceFile(const ResourceFile&) = delete; // Non-copyable

	virtual ~ResourceFile()
	{
	}

	ResourceFile& operator=(const ResourceFile&) = delete; // Non-copyable

	// Read data from the file
	virtual Error read(void* buff, PtrSize size) = 0;

	// Read all the contents of a text file. If the file is not rewined it will probably fail
	virtual Error readAllText(ResourceString& out) = 0;

	// Read 32bit unsigned integer. Set the endianness if the file's endianness is different from the machine's
	virtual Error readU32(U32& u) = 0;

	// Read 32bit float. Set the endianness if the file's endianness is different from the machine's
	virtual Error readF32(F32& f) = 0;

	// Set the position indicator to a new position
	// offset: Number of bytes to offset from origin
	// origin: Position used as reference for the offset
	virtual Error seek(PtrSize offset, FileSeekOrigin origin) = 0;

	// Get the size of the file.
	virtual PtrSize getSize() const = 0;

	void retain() const
	{
		m_refcount.fetchAdd(1);
	}

	I32 release() const
	{
		return m_refcount.fetchSub(1);
	}

private:
	mutable Atomic<I32> m_refcount = {0};
};

// Resource file smart pointer.
class ResourceFileDeleter
{
public:
	void operator()(ResourceFile* x)
	{
		deleteInstance(ResourceMemoryPool::getSingleton(), x);
	}
};

using ResourceFilePtr = IntrusivePtr<ResourceFile, ResourceFileDeleter>;

// Resource filesystem. It's a collection of file paths that are set by the DataPaths CVar.
// Paths can be archives or directories.
// Searching for a file to open, for example, starts from the last path in the DataPaths CVar. So for duplicate files the last path wins and shadows
// the rest. There is a way to access a shadowed file if you prepend "<shadowLevel>*" to the filepath. For example openFile("2*path/to/file.txt", ...)
// will access the "path/to/file.txt" that is shadowed by 2 newer data paths.
class ResourceFilesystem : public MakeSingleton<ResourceFilesystem>
{
	ANKI_NON_COPYABLE(ResourceFilesystem)

public:
	ResourceFilesystem() = default;

	~ResourceFilesystem();

	Error init();

	// Search the path list to find the file. Then open the file for reading. Can use shadowed filepaths: N*filepath
	Error openFile(CString filepath, ResourceFilePtr& file) const;

	// Return some sort of time a file was last updated. This time is opaque and it's increasing with every update. Only works for filesystem files.
	// Can use shadowed filepaths: N*filepath
	U64 getFileUpdateTime(CString filepath) const;

	// Take the filepath (which is relative) and return the full path of the file. Only works for filesystem files.
	// Can use shadowed filepaths: N*filepath
	ResourceString getDiskFilepath(CString filepath) const;

	// Refresh the whole tree.
	Error refreshAll();

	// Print the whole tree.
	ResourceString printTree() const;

	// Can use shadowed filepaths: N*filepath
	Bool fileExists(CString filepath) const
	{
		return tryFindFile(*getLatestDataPaths(), filepath).first != nullptr;
	}

	// Iterate all the filepaths from all paths provided.
	// func: FunctorContinue(CString filepath) or FunctorContinue(CString filepath, U32 shadowLevel)
	template<typename TFunc>
	FunctorContinue iterateAllFilepaths(TFunc func) const
	{
		IntrusiveNoDelPtr<DataPaths> dataPaths = getLatestDataPaths();
		FunctorContinue cont = FunctorContinue::kContinue;
		for(const DataPath& path : dataPaths->m_dataPaths)
		{
			for(const FileInfo& file : path.m_files)
			{
				if constexpr(std::is_invocable_v<TFunc&, CString, U32>)
				{
					cont = func(file.m_filepath.toCString(), file.m_shadowLevel);
				}
				else
				{
					cont = func(file.m_filepath.toCString());
				}

				if(cont == FunctorContinue::kStop)
				{
					return cont;
				}
			}
		}
		return cont;
	}

	// Iterate paths in the DataPaths CVar
	template<typename TFunc>
	FunctorContinue iterateAllDataPaths(TFunc func) const
	{
		IntrusiveNoDelPtr<DataPaths> dataPaths = getLatestDataPaths();
		FunctorContinue cont = FunctorContinue::kContinue;
		for(const DataPath& path : dataPaths->m_dataPaths)
		{
			cont = func(path.m_path);
			if(cont == FunctorContinue::kStop)
			{
				break;
			}
		}
		return cont;
	}

	// Iterate all filepaths in a specific data path
	// func: FunctorContinue(CString filepath) or FunctorContinue(CString filepath, U32 shadowLevel)
	template<typename TFunc>
	FunctorContinue iterateFilepathsInDataPath(ResourceString dataPath, TFunc func) const
	{
		IntrusiveNoDelPtr<DataPaths> dataPaths = getLatestDataPaths();

		const DataPath* pDataPath = nullptr;
		for(const DataPath& path : dataPaths->m_dataPaths)
		{
			if(path.m_path == dataPath)
			{
				pDataPath = &path;
				break;
			}
		}

		FunctorContinue cont = FunctorContinue::kContinue;
		if(pDataPath)
		{
			for(const FileInfo& file : pDataPath->m_files)
			{
				if constexpr(std::is_invocable_v<TFunc&, CString, U32>)
				{
					cont = func(file.m_filepath.toCString(), file.m_shadowLevel);
				}
				else
				{
					cont = func(file.m_filepath.toCString());
				}

				if(cont == FunctorContinue::kStop)
				{
					break;
				}
			}
		}
		else
		{
			ANKI_RESOURCE_LOGE("Data path not found: {}", dataPath);
		}

		return cont;
	}

private:
	class FileInfo
	{
		ANKI_NON_COPYABLE(FileInfo)

	public:
		ResourceString m_filepath;
		U64 m_filepathHash = 0;
		U32 m_shadowLevel = 0; // If many data paths have the same filepath this is 0 for the last added data path, 1 for the one before etc

		FileInfo() = default;

		FileInfo(FileInfo&& b)
		{
			*this = std::move(b);
		}

		FileInfo& operator=(FileInfo&& b)
		{
			m_filepath = std::move(b.m_filepath);
			m_filepathHash = b.m_filepathHash;
			b.m_filepathHash = 0;
			m_shadowLevel = b.m_shadowLevel;
			b.m_shadowLevel = 0;
			return *this;
		}
	};

	class DataPath
	{
		ANKI_NON_COPYABLE(DataPath)

	public:
		ResourceDynamicArray<FileInfo> m_files; // Files inside the directory.
		ResourceString m_path; // A directory or an archive.
		Bool m_isArchive = false;
		Bool m_isSpecial = false;

		DataPath() = default;

		DataPath(DataPath&& b)
		{
			*this = std::move(b);
		}

		DataPath& operator=(DataPath&& b)
		{
			m_files = std::move(b.m_files);
			m_path = std::move(b.m_path);
			m_isArchive = b.m_isArchive;
			m_isSpecial = b.m_isSpecial;
			return *this;
		}
	};

	// A snapshot of all the data paths. It's immutable after refreshAll() so threads can keep using it while another refreshAll() is running
	class DataPaths
	{
		ANKI_NON_COPYABLE(DataPaths)

	public:
		ResourceList<DataPath> m_dataPaths;

		mutable Atomic<I32> m_refcount = {0};

		DataPaths() = default;

		void retain() const
		{
			m_refcount.fetchAdd(1);
		}

		void release()
		{
			const I32 count = m_refcount.fetchSub(1);
			if(count == 1)
			{
				deleteInstance(ResourceMemoryPool::getSingleton(), this);
			}
		}
	};

	IntrusiveNoDelPtr<DataPaths> m_latestDataPaths;
	mutable SpinLock m_lock; // Protects m_latestDataPaths (the pointer, not the contents)

	IntrusiveNoDelPtr<DataPaths> getLatestDataPaths() const
	{
		LockGuard lock(m_lock);
		ANKI_ASSERT(m_latestDataPaths.tryGet());
		return m_latestDataPaths;
	}

	static Error refreshAllInternal(IntrusiveNoDelPtr<DataPaths>& dataPaths);

	// Add a filesystem path or an archive. The path is read-only.
	static Error addNewPath(CString path, const ResourceStringList& includeStrings, const ResourceStringList& excludedStrings, DataPaths& dataPaths);

	// The filepath can have a shadow level prefix (see openFile). Returns nullptrs if not found
	static std::pair<const FileInfo*, const DataPath*> tryFindFile(const DataPaths& dataPaths, CString filepath);

	static Error openFileInternal(const DataPaths& dataPaths, CString filepath, ResourceFile*& rfile);
};

} // end namespace anki
