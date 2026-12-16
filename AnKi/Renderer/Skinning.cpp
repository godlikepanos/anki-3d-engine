// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#include <AnKi/Renderer/Skinning.h>
#include <AnKi/Scene/SceneGraph.h>
#include <AnKi/Scene/Components/SkinComponent.h>
#include <AnKi/Scene/Components/MeshComponent.h>
#include <AnKi/Util/Tracer.h>

namespace anki {

Error Skinning::init()
{
	ANKI_CHECK(m_prog.load("ShaderBinaries/Skinning.ankiprogbin", {}, "Skinning"));
	return Error::kNone;
}

void Skinning::populateRenderGraph()
{
	if(SceneGraph::getSingleton().getComponentArray<SkinComponent>().getSize() == 0)
	{
		return;
	}

	RenderGraphBuilder& rgraph = getRenderingContext().m_renderGraphDescr;
	NonGraphicsRenderPass& pass = rgraph.newNonGraphicsRenderPass("Skinning");

	// Make the dependency UAV as a hack to block future dependencies to the skinning pass
	pass.newBufferDependency(getRenderer().getGpuSceneBufferHandle(), BufferUsageBit::kUavCompute);

	pass.setWork([this](RenderPassWorkContext& rgraphCtx) {
		ANKI_TRACE_SCOPED_EVENT(Skinning);

		const RenderingContext& ctx = getRenderingContext();
		CommandBuffer& cmdb = *rgraphCtx.m_commandBuffer;

		Bool resourcesAreBound = false;

		for(const SkinComponent& skinc : SceneGraph::getSingleton().getComponentArray<SkinComponent>())
		{
			const MeshComponent* meshc = skinc.getSceneNode().tryGetFirstComponentOfType<MeshComponent>();
			if(!meshc || !meshc->canDoGpuSkinning())
			{
				continue;
			}

			if(!resourcesAreBound)
			{
				// Bind once you know for sure that there will be a dispatch
				resourcesAreBound = true;

				cmdb.bindShaderProgram(m_prog.get());

				cmdb.bindSrv(0, 0, GpuSceneBuffer::getSingleton().getBufferView());
				cmdb.bindSrv(1, 0, GpuSceneArrays::Skin::getSingleton().getBufferView());

				const BufferView ugbView = UnifiedGeometryBuffer::getSingleton().getBufferView();
				cmdb.bindSrv(2, 0, ugbView, kMeshRelatedVertexStreamFormats[VertexStreamId::kPosition]);
				cmdb.bindSrv(3, 0, ugbView, kMeshRelatedVertexStreamFormats[VertexStreamId::kNormal]);
				cmdb.bindSrv(4, 0, ugbView, kMeshRelatedVertexStreamFormats[VertexStreamId::kBoneIds]);
				cmdb.bindSrv(5, 0, ugbView, kMeshRelatedVertexStreamFormats[VertexStreamId::kBoneWeights]);

				cmdb.bindUav(0, 0, ugbView, kMeshRelatedVertexStreamFormats[VertexStreamId::kPosition]);
				cmdb.bindUav(1, 0, ugbView, kMeshRelatedVertexStreamFormats[VertexStreamId::kPosition]);
				cmdb.bindUav(2, 0, ugbView, kMeshRelatedVertexStreamFormats[VertexStreamId::kNormal]);
			}

			// Determine the LOD. Needs to match the GPU visibility for main camera and shadows
			const Aabb worldAabb = skinc.getBoneBoundingVolumeLocalSpace().getTransformed(skinc.getSceneNode().getWorldTransform());
			const U32 dontCare = 1;
			const GpuSceneRenderableBoundingVolume bvolume =
				initGpuSceneRenderableBoundingVolume(worldAabb.getMin().xyz, worldAabb.getMax().xyz, dontCare, dontCare, false);
			const Vec3 sphereCenter = (bvolume.m_aabbMin + bvolume.m_aabbMax) * 0.5f;
			const F32 sphereRadius = bvolume.m_sphereRadius;

			const F32 distFromLodPoint = (sphereCenter - ctx.m_matrices.m_cameraTransform.getTranslationPart().xyz).length() - sphereRadius;
			U32 lod;
			if(distFromLodPoint < g_cvarRenderLod0MaxDistance)
			{
				lod = 0u;
			}
			else if(distFromLodPoint < g_cvarRenderLod1MaxDistance)
			{
				lod = 1u;
			}
			else
			{
				lod = 2u;
			}

			// Do the rest
			U32 vertCount;
			const U32 skinIdx = meshc->getGpuSkinIndex(lod, vertCount);
			const UVec4 consts(skinIdx);
			cmdb.setFastConstants(&consts, sizeof(consts));

			cmdb.dispatchCompute((vertCount + 63) / 64, 1, 1);
		}
	});
}

} // end namespace anki
