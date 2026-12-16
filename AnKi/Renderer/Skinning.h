// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#pragma once

#include <AnKi/Renderer/RendererObject.h>
#include <AnKi/Gr.h>

namespace anki {

// Does GPU skinning
class Skinning : public RendererObject
{
public:
	Skinning()
	{
	}

	Error init();

	void populateRenderGraph();

private:
	RendererShaderProgram m_prog;
};

} // namespace anki
