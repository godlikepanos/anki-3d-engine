// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#include <AnKi/Scene/Events/ScriptEvent.h>
#include <AnKi/Util/Filesystem.h>
#include <AnKi/Resource/ScriptResource.h>
#include <AnKi/Script/ScriptManager.h>
#include <AnKi/Scene/SceneGraph.h>
#include <AnKi/Resource/ResourceManager.h>

namespace anki {

ScriptEvent::ScriptEvent(Second startTime, Second duration, WeakArray<SceneNode*> nodes)
	: Event(startTime, duration, nodes)
{
}

ScriptEvent::~ScriptEvent()
{
}

void ScriptEvent::update(Second prevUpdateTime, Second crntTime)
{
	if(!m_initialized)
	{
		return;
	}

	m_vars.flushDirtyVarsToLua(*m_env);

	lua_State* lua = &m_env->getLuaState();

	// Push function name
	lua_getglobal(lua, "update");

	// Push args
	LuaBinder::pushVariableToTheStack(lua, static_cast<Event*>(this));
	lua_pushnumber(lua, prevUpdateTime);
	lua_pushnumber(lua, crntTime);

	// Do the call (3 arguments, no result)
	if(lua_pcall(lua, 3, 0, 0) != 0)
	{
		ANKI_SCENE_LOGE("Error running ScriptEvent's \"update\": {}", lua_tostring(lua, -1));
		return;
	}
}

void ScriptEvent::onKilled(Second prevUpdateTime, Second crntTime)
{
	if(!m_initialized)
	{
		return;
	}

	lua_State* lua = &m_env->getLuaState();

	// Push function name
	lua_getglobal(lua, "onKilled");

	// Push args
	LuaBinder::pushVariableToTheStack(lua, static_cast<Event*>(this));
	lua_pushnumber(lua, prevUpdateTime);
	lua_pushnumber(lua, crntTime);

	// Do the call (3 arguments, no result)
	if(lua_pcall(lua, 3, 0, 0) != 0)
	{
		ANKI_SCENE_LOGE("Error running ScriptEvent's \"onKilled\": {}", lua_tostring(lua, -1));
		return;
	}
}

ScriptEvent& ScriptEvent::setScriptResourceFilepath(CString filepath)
{
	if(!ANKI_EXPECT(!m_initialized))
	{
		return *this;
	}

	if(!ANKI_EXPECT(!ResourceManager::getSingleton().loadResource(filepath, m_scriptRsrc)))
	{
		return *this;
	}

	m_env.reset(nullptr);
	m_env = ScriptManager::getSingleton().newScriptEnvironment();

	if(!ANKI_EXPECT(!m_env->evalString(m_scriptRsrc->getSource())))
	{
		markForDeletion();
		return *this;
	}

	m_vars.rebuildVarsFromLua(*m_env);

	m_initialized = true;
	return *this;
}

ScriptEvent& ScriptEvent::setScriptText(CString text)
{
	if(!ANKI_EXPECT(!m_initialized))
	{
		return *this;
	}

	m_env.reset(nullptr);
	m_env = ScriptManager::getSingleton().newScriptEnvironment();

	if(!ANKI_EXPECT(!m_env->evalString(text)))
	{
		markForDeletion();
		return *this;
	}

	m_vars.rebuildVarsFromLua(*m_env);

	m_initialized = true;
	return *this;
}

} // end namespace anki
