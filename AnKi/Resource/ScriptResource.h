// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#pragma once

#include <AnKi/Resource/ResourceObject.h>

namespace anki {

// Script resource.
class ScriptResource : public ResourceObject
{
public:
	ScriptResource(CString filepath, U32 uuid)
		: ResourceObject(filepath, uuid, ResourceType::kScriptResource)
	{
	}

	~ScriptResource() = default;

	Error load(CString filepath, Bool async);

	CString getSource() const
	{
		return m_source.toCString();
	}

private:
	ResourceString m_source;
};

} // namespace anki
