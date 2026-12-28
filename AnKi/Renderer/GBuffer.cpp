// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#include <AnKi/Renderer/GBuffer.h>
#include <AnKi/Renderer/Renderer.h>
#include <AnKi/Renderer/VrsSriGeneration.h>
#include <AnKi/Renderer/Utils/Drawer.h>
#include <AnKi/Renderer/Utils/HzbGenerator.h>
#include <AnKi/Renderer/ImageStreaming.h>
#include <AnKi/Renderer/DepthDownscale.h>
#include <AnKi/Renderer/VolumetricLightingAccumulation.h>
#include <AnKi/Renderer/ClusterBinning.h>
#include <AnKi/Renderer/ShadowMapping.h>
#include <AnKi/GpuMemory/UnifiedGeometryBuffer.h>
#include <AnKi/GpuMemory/RebarTransientMemoryPool.h>
#include <AnKi/GpuMemory/GpuSceneBuffer.h>
#include <AnKi/Resource/StreamingImageResourceManager.h>
#include <AnKi/Util/Logger.h>
#include <AnKi/Util/Tracer.h>
#include <AnKi/Util/CVarSet.h>
#include <AnKi/Core/App.h>
#include <AnKi/Scene/RenderStateBucket.h>
#include <AnKi/GpuMemory/GpuVisibleTransientMemoryPool.h>

namespace anki {

GBuffer::~GBuffer()
{
}

Error GBuffer::init()
{
	// RTs
	static constexpr Array<const char*, 2> depthRtNames = {{"GBuffer depth #0", "GBuffer depth #1"}};
	for(U32 i = 0; i < 2; ++i)
	{
		const TextureUsageBit usage = TextureUsageBit::kAllSrv | TextureUsageBit::kAllRtvDsv;
		TextureInitInfo texinit =
			getRenderer().create2DRenderTargetInitInfo(getRenderer().getInternalResolution().x, getRenderer().getInternalResolution().y,
													   getRenderer().getDepthNoStencilFormat(), usage, depthRtNames[i]);

		m_depthRts[i] = getRenderer().createAndClearRenderTarget(texinit, TextureUsageBit::kSrvPixel);
	}

	static constexpr Array<const char*, kGBufferColorRenderTargetCount> rtNames = {{"GBuffer rt0", "GBuffer rt1", "GBuffer rt2", "GBuffer rt3"}};
	for(U i = 0; i < kGBufferColorRenderTargetCount; ++i)
	{
		m_colorRtDescrs[i] = getRenderer().create2DRenderTargetDescription(
			getRenderer().getInternalResolution().x, getRenderer().getInternalResolution().y, kGBufferColorRenderTargetFormats[i], rtNames[i]);
		m_colorRtDescrs[i].bake();
	}

	m_vbufferRtDesc = getRenderer().create2DRenderTargetDescription(getRenderer().getInternalResolution().x, getRenderer().getInternalResolution().y,
																	Format::kR32G32_Uint, "VBuffer");
	m_vbufferRtDesc.bake();

	{
		const TextureUsageBit usage = TextureUsageBit::kSrvCompute | TextureUsageBit::kUavCompute | TextureUsageBit::kSrvGeometry;

		TextureInitInfo texinit = getRenderer().create2DRenderTargetInitInfo(previousPowerOfTwo(getRenderer().getInternalResolution().x),
																			 previousPowerOfTwo(getRenderer().getInternalResolution().y),
																			 Format::kR32_Sfloat, usage, "GBuffer HZB");
		texinit.m_mipmapCount = computeMaxMipmapCount2d(texinit.m_width, texinit.m_height);
		ClearValue clear;
		clear.m_colorf = {1.0f, 1.0f, 1.0f, 1.0f};
		m_hzbRt = getRenderer().createAndClearRenderTarget(texinit, TextureUsageBit::kSrvCompute, clear);
	}

	ANKI_CHECK(m_initProg.load("ShaderBinaries/GBufferPrepare.ankiprogbin", {}, "Init"));
	ANKI_CHECK(m_countProg.load("ShaderBinaries/GBufferPrepare.ankiprogbin", {}, "Count"));
	ANKI_CHECK(m_prefixSumProg.load("ShaderBinaries/GBufferPrepare.ankiprogbin", {}, "PrefixSum"));
	ANKI_CHECK(m_writePixelsProg.load("ShaderBinaries/GBufferPrepare.ankiprogbin", {}, "WritePixels"));

	return Error::kNone;
}

void GBuffer::importRenderTargets()
{
	RenderGraphBuilder& rgraph = getRenderingContext().m_renderGraphDescr;

	const Bool firstImport = !m_runCtx.m_crntFrameDepthRt.isValid();

	m_runCtx.m_crntFrameDepthRt = rgraph.importRenderTarget(m_depthRts[getRenderer().getFrameCount() & 1].get(), true, TextureUsageBit::kNone);
	m_runCtx.m_prevFrameDepthRt =
		rgraph.importRenderTarget(m_depthRts[(getRenderer().getFrameCount() + 1) & 1].get(), firstImport, TextureUsageBit::kSrvPixel);
	m_runCtx.m_hzbRt = rgraph.importRenderTarget(m_hzbRt.get(), firstImport, TextureUsageBit::kSrvCompute);
}

void GBuffer::populateRenderGraph()
{
	ANKI_TRACE_SCOPED_EVENT(GBuffer);

	RenderGraphBuilder& rgraph = getRenderingContext().m_renderGraphDescr;

	// Visibility
	GpuVisibilityOutput& visOut = m_runCtx.m_visOut;
	FrustumGpuVisibilityInput visIn;
	{
		const CommonMatrices& matrices = getRenderingContext().m_matrices;
		const Array<F32, kMaxLodCount - 1> lodDistances = {g_cvarRenderLod0MaxDistance, g_cvarRenderLod1MaxDistance};

		visIn.m_passesName = "GBuffer";
		visIn.m_technique = RenderingTechnique::kVBuffer;
		visIn.m_viewProjectionMatrix = matrices.m_viewProjection;
		visIn.m_lodReferencePoint = matrices.m_cameraTransform.getTranslationPart().xyz;
		visIn.m_pointOfTest = visIn.m_lodReferencePoint;
		visIn.m_lodDistances = lodDistances;
		visIn.m_rgraph = &rgraph;
		visIn.m_hzbRt = &m_runCtx.m_hzbRt;
		visIn.m_gatherAabbIndices = isEditorEnabled();
		visIn.m_viewportSize = getRenderer().getInternalResolution();
		visIn.m_twoPhaseOcclusionCulling = GrManager::getSingleton().getDeviceCapabilities().m_meshShaders;
		visIn.m_isOrthographicProjection = false;
		visIn.m_dirAwayFromPointOfTest = -getRenderingContext().m_matrices.m_cameraTransform.getZAxis().xyz;

		getRenderer().getGpuVisibility().populateRenderGraph(visIn, visOut);
	}

	// Create RTs
	Array<RenderTargetHandle, kMaxColorRenderTargets> gbufferRts;
	for(U i = 0; i < kGBufferColorRenderTargetCount; ++i)
	{
		m_runCtx.m_colorRts[i] = rgraph.newRenderTarget(m_colorRtDescrs[i]);
		gbufferRts[i] = m_runCtx.m_colorRts[i];
	}
	RenderTargetHandle vbufferRt = rgraph.newRenderTarget(m_vbufferRtDesc);

	// Create the VBuffer pass
	auto genVBuffer = [&](Bool firstPass) {
		GraphicsRenderPass& pass = rgraph.newGraphicsRenderPass((firstPass) ? "VBuffer" : "VBuffer 2nd phase");

		const TextureUsageBit rtUsage = (firstPass) ? TextureUsageBit::kRtvDsvWrite : (TextureUsageBit::kRtvDsvRead | TextureUsageBit::kRtvDsvWrite);
		pass.newTextureDependency(vbufferRt, rtUsage);
		pass.newTextureDependency(m_runCtx.m_crntFrameDepthRt, rtUsage);

		pass.newBufferDependency(getRenderer().getGpuSceneBufferHandle(), BufferUsageBit::kSrvGeometry | BufferUsageBit::kSrvPixel);

		// Only add one depedency to the GPU visibility. No need to track all buffers
		if(visOut.containsDrawcalls())
		{
			pass.newBufferDependency(visOut.m_dependency, BufferUsageBit::kIndirectDraw | BufferUsageBit::kSrvGeometry);
		}
		else
		{
			// Weird, make a check
			ANKI_ASSERT(GpuSceneArrays::RenderableBoundingVolumeVBuffer::getSingleton().getElementCount() == 0);
		}

#define ANKI_FORWARD_SHADING 0
#define ANKI_DEPENDENCIES 1
#define ANKI_RASTER_PATH 1
#include <AnKi/Shaders/MaterialBindings.def.h>

		const RenderTargetLoadOperation loadOp = (firstPass) ? RenderTargetLoadOperation::kClear : RenderTargetLoadOperation::kLoad;
		GraphicsRenderPassTargetDesc colorRti;
		colorRti.m_handle = vbufferRt;
		colorRti.m_loadOperation = loadOp;
		colorRti.m_clearValue.m_coloru = {kMaxU32, kMaxU32, kMaxU32, kMaxU32};
		GraphicsRenderPassTargetDesc depthRti(m_runCtx.m_crntFrameDepthRt);
		depthRti.m_loadOperation = loadOp;
		depthRti.m_clearValue.m_depthStencil.m_depth = 1.0f;
		depthRti.m_subresource.m_depthStencilAspect = DepthStencilAspectBit::kDepth;
		pass.setRenderpassInfo(WeakArray<GraphicsRenderPassTargetDesc>(&colorRti, 1), &depthRti);

		pass.setWork([visOut, this](RenderPassWorkContext& rgraphCtx) {
			ANKI_TRACE_SCOPED_EVENT(VBuffer);

			if(!visOut.containsDrawcalls()) [[unlikely]]
			{
				return;
			}

			CommandBuffer& cmdb = *rgraphCtx.m_commandBuffer;
			RenderingContext& ctx = getRenderingContext();

			// Set some state, leave the rest to default
			cmdb.setViewport(0, 0, getRenderer().getInternalResolution().x, getRenderer().getInternalResolution().y);

			RenderableDrawerArguments args;
			args.m_viewMatrix = ctx.m_matrices.m_view;
			args.m_cameraTransform = ctx.m_matrices.m_cameraTransform;
			args.m_viewProjectionMatrix = ctx.m_matrices.m_viewProjectionJitter;
			args.m_previousViewProjectionMatrix = ctx.m_matrices.m_jitter * ctx.m_prevMatrices.m_viewProjection;
			args.m_renderingTechinuqe = RenderingTechnique::kVBuffer;
			args.m_viewport = UVec4(0, 0, getRenderer().getInternalResolution());
			args.m_textureBias = getRenderer().getMainViewTextureBias();
			args.m_textureAnisotropy = g_cvarRenderTextureAnisotropy;
			args.fill(visOut);

			cmdb.setDepthCompareOperation(CompareOperation::kLessEqual);

			if(m_wireframe) [[unlikely]]
			{
				cmdb.setFillMode(FillMode::kWireframe);
				cmdb.setLineWidth(2.0f);
			}

			getRenderer().getRenderableDrawer().drawMdi(args, rgraphCtx);

			if(m_wireframe) [[unlikely]]
			{
				// Restore the default
				cmdb.setFillMode(FillMode::kSolid);
				cmdb.setLineWidth(1.0f);
			}
		});
	};

	genVBuffer(true);

	// HZB generation for the 3rd stage or next frame
	getRenderer().getHzbGenerator().populateRenderGraph(m_runCtx.m_crntFrameDepthRt, getRenderer().getInternalResolution(), m_runCtx.m_hzbRt,
														UVec2(m_hzbRt->getWidth(), m_hzbRt->getHeight()), rgraph);

	// 2nd phase
	if(visIn.m_twoPhaseOcclusionCulling)
	{
		// Visibility (again)
		getRenderer().getGpuVisibility().populateRenderGraphStage3(visIn, visOut);

		// VBuffer again
		genVBuffer(false);

		// HZB generation for the next frame
		getRenderer().getHzbGenerator().populateRenderGraph(m_runCtx.m_crntFrameDepthRt, getRenderer().getInternalResolution(), m_runCtx.m_hzbRt,
															UVec2(m_hzbRt->getWidth(), m_hzbRt->getHeight()), rgraph);
	}

	// Prepare GBuffer: Init
	// At least one bucket even if there are none so the passes still run and WritePixels clears the GBuffer
	const U32 bucketCount = max(1u, RenderStateBucketContainer::getSingleton().getBucketCount(RenderingTechnique::kGBuffer));
	BufferView bucketPixelCountsBuff = GpuVisibleTransientMemoryPool::getSingleton().allocateStructuredBuffer<U32>(bucketCount);
	BufferHandle bucketPixelCountsHandle = rgraph.importBuffer(bucketPixelCountsBuff, BufferUsageBit::kNone);
	{
		NonGraphicsRenderPass& pass = rgraph.newNonGraphicsRenderPass("GBuffer prepare: Init");
		pass.newBufferDependency(bucketPixelCountsHandle, BufferUsageBit::kUavCompute);

		pass.setWork([this, bucketPixelCountsBuff, bucketCount](RenderPassWorkContext& rgraphCtx) {
			ANKI_TRACE_SCOPED_EVENT(GBufferPrepareInit);
			CommandBuffer& cmdb = *rgraphCtx.m_commandBuffer;

			cmdb.bindShaderProgram(m_initProg.get());
			cmdb.bindUav(0, 0, bucketPixelCountsBuff);
			cmdb.dispatchCompute((bucketCount + 63) / 64, 1, 1);
		});
	}

	// Prepare GBuffer: Count
	{
		NonGraphicsRenderPass& pass = rgraph.newNonGraphicsRenderPass("GBuffer prepare: Count");
		pass.newTextureDependency(vbufferRt, TextureUsageBit::kSrvCompute);
		pass.newBufferDependency(getRenderer().getGpuSceneBufferHandle(), BufferUsageBit::kSrvCompute);
		pass.newBufferDependency(bucketPixelCountsHandle, BufferUsageBit::kUavCompute);

		pass.setWork([this, vbufferRt, bucketPixelCountsBuff](RenderPassWorkContext& rgraphCtx) {
			ANKI_TRACE_SCOPED_EVENT(GBufferPrepareCount);
			CommandBuffer& cmdb = *rgraphCtx.m_commandBuffer;

			cmdb.bindShaderProgram(m_countProg.get());
			rgraphCtx.bindSrv(0, 0, vbufferRt);
			cmdb.bindSrv(1, 0, GpuSceneArrays::Renderable::getSingleton().getBufferView());
			cmdb.bindUav(0, 0, bucketPixelCountsBuff);

			dispatchPPCompute(cmdb, 16, 16, getRenderer().getInternalResolution().x, getRenderer().getInternalResolution().y);
		});
	}

	// Prepare GBuffer: PrefixSum
	BufferView bucketPixelOffsetsBuff = GpuVisibleTransientMemoryPool::getSingleton().allocateStructuredBuffer<U32>(bucketCount);
	BufferHandle bucketPixelOffsetsHandle = rgraph.importBuffer(bucketPixelOffsetsBuff, BufferUsageBit::kNone);
	BufferView dispatchArgsBuff = GpuVisibleTransientMemoryPool::getSingleton().allocateStructuredBuffer<DispatchIndirectArgs>(bucketCount);
	BufferHandle dispatchArgsHandle = rgraph.importBuffer(dispatchArgsBuff, BufferUsageBit::kNone);
	{
		NonGraphicsRenderPass& pass = rgraph.newNonGraphicsRenderPass("GBuffer prepare: PrefixSum");
		pass.newBufferDependency(bucketPixelCountsHandle, BufferUsageBit::kUavCompute);
		pass.newBufferDependency(bucketPixelOffsetsHandle, BufferUsageBit::kUavCompute);
		pass.newBufferDependency(dispatchArgsHandle, BufferUsageBit::kUavCompute);

		pass.setWork([this, bucketPixelCountsBuff, bucketPixelOffsetsBuff, dispatchArgsBuff](RenderPassWorkContext& rgraphCtx) {
			ANKI_TRACE_SCOPED_EVENT(GBufferPreparePrefixSum);
			CommandBuffer& cmdb = *rgraphCtx.m_commandBuffer;

			cmdb.bindShaderProgram(m_prefixSumProg.get());
			cmdb.bindUav(0, 0, bucketPixelCountsBuff);
			cmdb.bindUav(1, 0, bucketPixelOffsetsBuff);
			cmdb.bindUav(2, 0, dispatchArgsBuff);

			cmdb.dispatchCompute(1, 1, 1);
		});
	}

	// Prepare GBuffer: WritePixels
	BufferView pixelsBuff = GpuVisibleTransientMemoryPool::getSingleton().allocateStructuredBuffer<U32>(getRenderer().getInternalResolution().x
																										* getRenderer().getInternalResolution().y);
	BufferHandle pixelsHandle = rgraph.importBuffer(pixelsBuff, BufferUsageBit::kNone);
	{
		NonGraphicsRenderPass& pass = rgraph.newNonGraphicsRenderPass("GBuffer prepare: WritePixels");
		pass.newBufferDependency(bucketPixelOffsetsHandle, BufferUsageBit::kSrvCompute);
		pass.newTextureDependency(vbufferRt, TextureUsageBit::kSrvCompute);
		pass.newBufferDependency(getRenderer().getGpuSceneBufferHandle(), BufferUsageBit::kSrvCompute);
		pass.newBufferDependency(bucketPixelCountsHandle, BufferUsageBit::kUavCompute);
		pass.newBufferDependency(pixelsHandle, BufferUsageBit::kUavCompute);
		for(U32 i = 0; i < kGBufferColorRenderTargetCount; ++i)
		{
			pass.newTextureDependency(m_runCtx.m_colorRts[i], TextureUsageBit::kUavCompute);
		}

		pass.setWork([this, vbufferRt, bucketPixelOffsetsBuff, bucketPixelCountsBuff, pixelsBuff](RenderPassWorkContext& rgraphCtx) {
			ANKI_TRACE_SCOPED_EVENT(GBufferPrepareWritePixels);
			CommandBuffer& cmdb = *rgraphCtx.m_commandBuffer;

			cmdb.bindShaderProgram(m_writePixelsProg.get());
			cmdb.bindSrv(0, 0, bucketPixelOffsetsBuff);
			rgraphCtx.bindSrv(1, 0, vbufferRt);
			cmdb.bindSrv(2, 0, GpuSceneArrays::Renderable::getSingleton().getBufferView());
			cmdb.bindUav(0, 0, bucketPixelCountsBuff);
			cmdb.bindUav(1, 0, pixelsBuff);
			for(U32 i = 0; i < kGBufferColorRenderTargetCount; ++i)
			{
				rgraphCtx.bindUav(2 + i, 0, m_runCtx.m_colorRts[i]);
			}

			dispatchPPCompute(cmdb, 16, 16, getRenderer().getInternalResolution().x, getRenderer().getInternalResolution().y);
		});
	}

	// Now run the GBuffer compute dispatches
	{
		NonGraphicsRenderPass& pass = rgraph.newNonGraphicsRenderPass("GBuffer");

		for(U32 i = 0; i < kGBufferColorRenderTargetCount; ++i)
		{
			pass.newTextureDependency(m_runCtx.m_colorRts[i], TextureUsageBit::kUavCompute);
		}

		pass.newTextureDependency(vbufferRt, TextureUsageBit::kSrvCompute);
		pass.newBufferDependency(bucketPixelOffsetsHandle, BufferUsageBit::kSrvCompute);
		pass.newBufferDependency(bucketPixelCountsHandle, BufferUsageBit::kSrvCompute);
		pass.newBufferDependency(pixelsHandle, BufferUsageBit::kSrvCompute);
		pass.newBufferDependency(dispatchArgsHandle, BufferUsageBit::kIndirectCompute);
		pass.newBufferDependency(getRenderer().getGpuSceneBufferHandle(), BufferUsageBit::kSrvCompute);
		pass.newBufferDependency(getImageStreaming().getFeedbackBufferHandle(), BufferUsageBit::kUavCompute);

		pass.setWork(
			[this, vbufferRt, bucketPixelOffsetsBuff, bucketPixelCountsBuff, pixelsBuff, dispatchArgsBuff](RenderPassWorkContext& rgraphCtx) {
				ANKI_TRACE_SCOPED_EVENT(GBuffer);
				CommandBuffer& cmdb = *rgraphCtx.m_commandBuffer;
				RenderingContext& ctx = getRenderingContext();

				MaterialBindings bindings;
				bindings.m_misc.m_gbufferCompute = true;
				bindings.m_gbuffer.m_bucketPixelOffsets = bucketPixelOffsetsBuff;
				bindings.m_gbuffer.m_bucketPixelCounts = bucketPixelCountsBuff;
				bindings.m_gbuffer.m_pixels = pixelsBuff;
				bindings.m_gbuffer.m_vbufferRt = vbufferRt;
				for(U32 i = 0; i < kGBufferColorRenderTargetCount; ++i)
				{
					bindings.m_gbuffer.m_gbufferRts[i] = m_runCtx.m_colorRts[i];
				}

				// Same matrices as the VBuffer pass
				{
					MaterialGlobalConstants* globalConstants;
					bindings.m_misc.m_materialGlobalConstants = RebarTransientMemoryPool::getSingleton().allocateConstantBuffer(globalConstants);

					globalConstants->m_viewProjectionMatrix = ctx.m_matrices.m_viewProjectionJitter;
					globalConstants->m_previousViewProjectionMatrix = ctx.m_matrices.m_jitter * ctx.m_prevMatrices.m_viewProjection;
					static_assert(sizeof(globalConstants->m_viewTransform) == sizeof(ctx.m_matrices.m_view));
					memcpy(&globalConstants->m_viewTransform, &ctx.m_matrices.m_view, sizeof(ctx.m_matrices.m_view));
					static_assert(sizeof(globalConstants->m_cameraTransform) == sizeof(ctx.m_matrices.m_cameraTransform));
					memcpy(&globalConstants->m_cameraTransform, &ctx.m_matrices.m_cameraTransform, sizeof(ctx.m_matrices.m_cameraTransform));
					globalConstants->m_viewport = Vec4(UVec4(0, 0, getRenderer().getInternalResolution()));
					globalConstants->m_textureBias = getRenderer().getMainViewTextureBias();
					globalConstants->m_textureAnisotropy = F32(g_cvarRenderTextureAnisotropy);
				}

#define ANKI_RASTER_PATH 1
#include <AnKi/Shaders/MaterialBindings.def.h>

				RenderStateBucketContainer::getSingleton().iterateBucketsPerformanceOrder(
					RenderingTechnique::kGBuffer, [&](const RenderStateInfo& state, U32 bucketIdx, U32 userCount, [[maybe_unused]] U32 meshletCount) {
						if(userCount == 0)
						{
							return;
						}

						cmdb.pushDebugMarker(state.m_program->getName(), Vec3(0.0f, 1.0f, 0.0f));

						cmdb.bindShaderProgram(state.m_program.get());

						const UVec4 consts(bucketIdx);
						cmdb.setFastConstants(&consts, sizeof(consts));

						cmdb.dispatchComputeIndirect(BufferView(dispatchArgsBuff)
														 .incrementOffset(sizeof(DispatchIndirectArgs) * bucketIdx)
														 .setRange(sizeof(DispatchIndirectArgs)));

						cmdb.popDebugMarker();
					});
			});
	}
}

void GBuffer::getDebugRenderTarget(CString rtName, Array<RenderTargetHandle, U32(DebugRenderTargetRegister::kCount)>& handles,
								   DebugRenderTargetDrawStyle& drawStyle) const
{
	if(rtName == "GBufferAlbedo")
	{
		handles[0] = m_runCtx.m_colorRts[0];
	}
	else if(rtName == "GBufferNormals")
	{
		handles[0] = m_runCtx.m_colorRts[2];
		drawStyle = DebugRenderTargetDrawStyle::kGBufferNormal;
	}
	else if(rtName == "GBufferVelocity")
	{
		handles[0] = m_runCtx.m_colorRts[3];
	}
	else if(rtName == "GBufferRoughness")
	{
		handles[0] = m_runCtx.m_colorRts[1];
		drawStyle = DebugRenderTargetDrawStyle::kGBufferRoughness;
	}
	else if(rtName == "GBufferMetallic")
	{
		handles[0] = m_runCtx.m_colorRts[0];
		drawStyle = DebugRenderTargetDrawStyle::kGBufferMetallic;
	}
	else if(rtName == "GBufferSubsurface")
	{
		handles[0] = m_runCtx.m_colorRts[0];
		drawStyle = DebugRenderTargetDrawStyle::kGBufferSubsurface;
	}
	else if(rtName == "GBufferEmission")
	{
		handles[0] = m_runCtx.m_colorRts[1];
		handles[1] = m_runCtx.m_colorRts[2];
		drawStyle = DebugRenderTargetDrawStyle::kGBufferEmission;
	}
}

} // end namespace anki
