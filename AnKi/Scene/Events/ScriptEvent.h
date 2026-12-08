// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#pragma once

#include <AnKi/Scene/Events/Event.h>
#include <AnKi/Resource/Forward.h>
#include <AnKi/Script/ScriptEnvironment.h>
#include <AnKi/Scene/ScriptUtils.h>

namespace anki {

// A generic event that uses scripts. The script should contain something like this:
// function update(event, prevTime, crntTime)
// 	-- Do something
// end
//
// function onKilled(event, prevTime, crntTime)
// 	-- Do something
// end
class ScriptEvent final : public Event
{
	ANKI_REGISTER_EVENT_CLASS(ScriptEvent)

public:
	ScriptEvent(Second startTime, Second duration, WeakArray<SceneNode*> nodes);

	~ScriptEvent();

	void update(Second prevUpdateTime, Second crntTime) override;

	void onKilled(Second prevUpdateTime, Second crntTime) override;

	ScriptEvent& setScriptResourceFilepath(CString filepath);

	ScriptEvent& setScriptText(CString text);

private:
	ScriptResourcePtr m_scriptRsrc;

	ScriptEnvironmentPtr m_env;

	ScriptVariables m_vars;

	Bool m_initialized = false;
};

} // end namespace anki
