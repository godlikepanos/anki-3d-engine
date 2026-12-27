// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#pragma once

#include <AnKi/Gr.h>
#include <AnKi/Util/Ptr.h>
#include <AnKi/Util/CVarSet.h>
#include <AnKi/Shaders/MiscRendererTypes.h>
#include <AnKi/Shaders/ClusteredShadingTypes.h>
#include <AnKi/Scene/GpuSceneArray.h>
#include <AnKi/GpuMemory/SegregatedListsGpuMemoryPool.h>

namespace anki {

// Forward
#define ANKI_RENDERER_OBJECT_DEF(name, name2, initCondition) class name;
#include <AnKi/Renderer/RendererObject.def.h>

class Renderer;
class RendererObject;
class RenderQueue;

#define ANKI_R_LOGI(...) ANKI_LOG("REND", kNormal, __VA_ARGS__)
#define ANKI_R_LOGE(...) ANKI_LOG("REND", kError, __VA_ARGS__)
#define ANKI_R_LOGW(...) ANKI_LOG("REND", kWarning, __VA_ARGS__)
#define ANKI_R_LOGF(...) ANKI_LOG("REND", kFatal, __VA_ARGS__)
#define ANKI_R_LOGV(...) ANKI_LOG("REND", kVerbose, __VA_ARGS__)

class RendererMemoryPool : public HeapMemoryPool, public MakeSingleton<RendererMemoryPool>
{
	template<typename>
	friend class MakeSingleton;

private:
	RendererMemoryPool(AllocAlignedCallback allocCb, void* allocCbUserData)
		: HeapMemoryPool(allocCb, allocCbUserData, "RendererMemPool")
	{
	}

	~RendererMemoryPool() = default;
};

ANKI_DEFINE_SUBMODULE_UTIL_CONTAINERS(Renderer, RendererMemoryPool)

// Don't create second level command buffers if they contain more drawcalls than this constant.
constexpr U32 kMinDrawcallsPerSecondaryCommandBuffer = 16;

// Bloom size is rendererSize/kBloomFraction.
constexpr U32 kBloomFraction = 4;

// Computes the 'a' and 'b' numbers for linearizeDepthOptimal (see shaders)
inline void computeLinearizeDepthOptimal(F32 near, F32 far, F32& a, F32& b)
{
	a = (near - far) / near;
	b = far / near;
}

constexpr U32 kGBufferColorRenderTargetCount = 4;

// Downsample and blur down to a texture with size kDownscaleBurDownTo
constexpr U32 kDownscaleBurDownTo = 32;

inline constexpr Array<Format, kGBufferColorRenderTargetCount> kGBufferColorRenderTargetFormats = {
	{Format::kR8G8B8A8_Unorm, Format::kR8G8B8A8_Unorm, Format::kA2B10G10R10_Unorm_Pack32, Format::kR16G16_Snorm}};

// Rendering context.
class RenderingContext
{
public:
	RenderGraphBuilder m_renderGraphDescr;

	CommonMatrices m_matrices;
	CommonMatrices m_prevMatrices;

	// The render target that the Renderer will populate.
	RenderTargetHandle m_swapchainRenderTarget;

	Array<Mat4, kMaxShadowCascades> m_dirLightTextureMatrices;
	Array<F32, kMaxShadowCascades> m_dirLightFarPlanes = {};
	Array<F32, kMaxShadowCascades> m_dirLightPcfTexelRadius = {};

	BufferView m_globalRenderingConstantsBuffer;

	Second m_dt = 0.0;

	RenderingContext(StackMemoryPool* pool)
		: m_renderGraphDescr(pool)
	{
	}

	RenderingContext(const RenderingContext&) = delete;

	RenderingContext& operator=(const RenderingContext&) = delete;
};

// Wrapper on top of Renderer's persistent textures
class RendererTexture
{
public:
	TexturePtr m_texture;
	SegregatedListsGpuMemoryPoolAllocation m_allocation;

	RendererTexture() = default;

	RendererTexture(const RendererTexture&) = delete;

	RendererTexture(RendererTexture&& b)
	{
		*this = std::move(b);
	}

	~RendererTexture()
	{
		m_texture.reset(nullptr);
		m_allocation.deferredFree();
	}

	RendererTexture& operator=(RendererTexture&& b)
	{
		m_texture = std::move(b.m_texture);
		m_allocation = std::move(b.m_allocation);
		return *this;
	}

	Texture& operator*() const
	{
		return *m_texture;
	}

	Texture* operator->() const
	{
		return m_texture.get();
	}

	Texture* get() const
	{
		return m_texture.get();
	}
};

class SubMutation
{
public:
	CString m_mutatorName;
	MutatorValue m_value;
};

// Wrapper on top of GR shader programs. Main use is hot reload.
class RendererShaderProgram
{
public:
	ANKI_NON_COPYABLE(RendererShaderProgram)
	ANKI_NON_MOVABLE(RendererShaderProgram)

	RendererShaderProgram() = default;

	ShaderProgram& operator*() const
	{
		const_cast<RendererShaderProgram*>(this)->refresh();
		return *m_grProgram;
	}

	ShaderProgram* operator->() const
	{
		const_cast<RendererShaderProgram*>(this)->refresh();
		return m_grProgram.get();
	}

	ShaderProgram* get() const
	{
		const_cast<RendererShaderProgram*>(this)->refresh();
		return m_grProgram.get();
	}

	Error load(CString filepath, ConstWeakArray<SubMutation> mutators = {}, CString technique = "", ShaderTypeBit shaderTypes = ShaderTypeBit::kNone)
	{
		return loadInternal(filepath, mutators, technique, shaderTypes, nullptr, nullptr);
	}

	Error load(CString filepath, std::initializer_list<SubMutation> mutators, CString technique = "",
			   ShaderTypeBit shaderTypes = ShaderTypeBit::kNone)
	{
		return load(filepath, ConstWeakArray<SubMutation>(mutators.begin(), U32(mutators.size())), technique, shaderTypes);
	}

protected:
	Error loadInternal(CString filepath, ConstWeakArray<SubMutation> mutators, CString technique, ShaderTypeBit shaderTypes,
					   U32* shaderGroupHandleIndex, BufferView* shaderGroupHandlesBuff);

private:
	ShaderProgramPtr m_grProgram;

#if ANKI_WITH_EDITOR
	class SubMutationInternal
	{
	public:
		RendererString m_mutatorName;
		MutatorValue m_value;
	};

	ShaderProgramResourcePtr m_resource;
	RendererDynamicArray<SubMutationInternal> m_mutation;
	ShaderTypeBit m_shaderTypeMask = ShaderTypeBit::kNone;
	RendererString m_technique;
	SpinLock m_lock;

	// It's thread-safe
	void refresh();
#else
	void refresh()
	{
	}
#endif
};

// Same as RendererShaderProgram but contains some extra stuff related to ray tracing.
class RendererRtShaderProgram : public RendererShaderProgram
{
public:
	U32 getShaderGroupHandleIndex() const
	{
		ANKI_ASSERT(m_shaderGroupHandleIndex != kMaxU32);
		return m_shaderGroupHandleIndex;
	}

	BufferView getShaderGroupHandlesBuffer() const
	{
		return m_shaderGroupHandlesBuff;
	}

	Error load(CString filepath, ConstWeakArray<SubMutation> mutators = {}, CString technique = "", ShaderTypeBit shaderTypes = ShaderTypeBit::kNone)
	{
		ANKI_ASSERT(!!(shaderTypes & ShaderTypeBit::kAllRayTracing));
		return loadInternal(filepath, mutators, technique, shaderTypes, &m_shaderGroupHandleIndex, &m_shaderGroupHandlesBuff);
	}

	Error load(CString filepath, std::initializer_list<SubMutation> mutators, CString technique = "",
			   ShaderTypeBit shaderTypes = ShaderTypeBit::kNone)
	{
		return load(filepath, ConstWeakArray<SubMutation>(mutators.begin(), U32(mutators.size())), technique, shaderTypes);
	}

private:
	BufferView m_shaderGroupHandlesBuff;
	U32 m_shaderGroupHandleIndex = kMaxU32;
};

// Choose the detail of a shadow cascade. 0 means high detail and >0 is progressively lower.
inline U32 chooseDirectionalLightShadowCascadeDetail(U32 cascade)
{
	return (cascade <= 1) ? 0 : 1;
}

// Per-pass bindings consumed by MaterialBindings.def.h. Fill the members that apply to the pass and leave the rest invalid
class MaterialBindings
{
public:
	class
	{
	public:
		BufferView m_firstMeshletBuffer;
		BufferView m_meshletInstancesBuffer;
	} m_mesh;

	class
	{
	public:
		BufferView m_perDrawBuffer;
		BufferView m_firstPerDrawBuffer;
	} m_legacy;

	class
	{
	public:
		BufferView m_materialGlobalConstants;
		Bool m_forwardShading = false;
		Bool m_gbufferCompute = false;
	} m_misc;

	class
	{
	public:
		BufferView m_bucketPixelOffsets;
		BufferView m_bucketPixelCounts;
		BufferView m_pixels;
		RenderTargetHandle m_vbufferRt;
		Array<RenderTargetHandle, kGBufferColorRenderTargetCount> m_gbufferRts;
	} m_gbuffer;
};

} // end namespace anki
