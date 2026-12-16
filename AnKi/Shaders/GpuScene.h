// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

// This file contains the GPU scene data types.
// These types have in-place initialization for some members. Members that are used in visibility testing. These default values aim to essentially
// make these objects not visible.

#pragma once

#include <AnKi/Shaders/MeshTypes.h>
#include <AnKi/Shaders/ParticleTypes.h>

ANKI_BEGIN_NAMESPACE

// Some far distance that will make objects not visible. Don't use kMaxF32 because this value will be used in math ops and it might overflow
constexpr F32 kSomeFarDistance = 100000.0f;

// Note: All offsets in bytes
struct GpuSceneRenderable
{
	U32 m_worldTransformsIndex; // First index points to the crnt transform and the 2nd to the previous.
	U32 m_constantsOffset;
	U32 m_meshLodsIndex; // Points to the array of GpuSceneMeshLod. kMaxLodCount are reserved for each renderable.
	U32 m_particleEmitterIndex2; // Index to the GpuSceneParticleEmitter2 array or kMaxU32 if it's not an emitter.
	U32 m_rtMaterialFetchShaderHandleIndex; // The index of the shader handle in the array of library's handles.
	U32 m_uuid; // A UUID specific for this renderable. Not related to the scene object
	U32 m_sceneNodeUuid;

	U32 m_diffuseColor : 24; // The average diffuse color of the renderable. It's RGBA with A in the low bits.
	U32 m_hasSkinning : 8;
};

// Almost similar to GpuSceneRenderable but with only what the material shaders need. Make it as small as possible
struct GpuScenePerDraw
{
	U32 m_worldTransformsIndex : 20;
	U32 m_particleEmitterIndex : 11;
	U32 m_isParticleEmitter : 1;
	U32 m_constantsOffset;
	U32 m_meshLodIndex; // Points to a single GpuSceneMeshLod in the mesh lods
};
static_assert(sizeof(GpuScenePerDraw) == sizeof(UVec3));

// Minimal data passed to the mesh shaders in the case of meshlet rendering.
struct GpuSceneMeshletInstance
{
	U32 m_worldTransformsIndex;
	U32 m_constantsOffset;
	U32 m_meshletGeometryDescriptorIndex; // Index in the UGB.
	U32 m_meshLodIndex; // Points to the GpuSceneMeshLod
};

// Used in visibility testing.
struct GpuSceneRenderableBoundingVolume
{
	Vec3 m_aabbMin ANKI_CPP_CODE(= Vec3(kSomeFarDistance));
	F32 m_sphereRadius ANKI_CPP_CODE(= 0.0f);

	Vec3 m_aabbMax ANKI_CPP_CODE(= Vec3(kSomeFarDistance));
	U32 m_renderableIndex : 20;
	U32 m_renderStateBucket : 11;
	U32 m_meshletRendering : 1; // The final thing that decides if meshlet rendering will be used in this renderable
};
static_assert(sizeof(GpuSceneRenderableBoundingVolume) == sizeof(Vec4) * 2);

inline GpuSceneRenderableBoundingVolume initGpuSceneRenderableBoundingVolume(Vec3 aabbMin, Vec3 aabbMax, U32 renderableIndex, U32 renderStateBucket,
																			 Bool meshletRendering)
{
	GpuSceneRenderableBoundingVolume gpuVolume;
	gpuVolume.m_aabbMin = aabbMin;
	gpuVolume.m_aabbMax = aabbMax;

	const Vec3 sphereCenter = (aabbMin + aabbMax) * 0.5f;
	const Vec3 aabbExtend = aabbMax - sphereCenter;
#if defined(__cplusplus)
	gpuVolume.m_sphereRadius = aabbExtend.length();
#else
	gpuVolume.m_sphereRadius = length(aabbExtend);
#endif

	ANKI_ASSERT(renderableIndex <= (1u << 20u) - 1u);
	gpuVolume.m_renderableIndex = renderableIndex;

	ANKI_ASSERT(renderStateBucket <= (1u << 11u) - 1u);
	gpuVolume.m_renderStateBucket = renderStateBucket;

	gpuVolume.m_meshletRendering = meshletRendering;

	return gpuVolume;
}

// Represents the geometry data of a single LOD of an indexed mesh.
struct GpuSceneMeshLod
{
	U32 m_firstPosition;
	U32 m_firstNormal;
	U32 m_firstUv;
	U32 m_firstPreviousPosition; // Only deformables have this and it's kMaxU32 for everyone else

	U32 m_indexCount;
	U32 m_firstIndex; // In sizeof(indexType)
	U32 m_lod;
	U32 m_padding1;

	Vec3 m_positionTranslation;
	F32 m_positionScale;

	U32 m_firstMeshletBoundingVolume; // In sizeof(MeshletBoundingVolume)
	U32 m_firstMeshletGeometryDescriptor; // In sizeof(MeshletGeometryDesc)
	U32 m_meshletCount; // Can be zero if the mesh doesn't support mesh shading (or mesh shading is off)
	U32 m_padding2;

	UVec2 m_blasAddress;
	U32 m_tlasInstanceMask; // Mask that goes to AccelerationStructureInstance::m_mask
	U32 m_padding3;
};
static_assert(sizeof(GpuSceneMeshLod) == sizeof(Vec4) * 5);

// Contains all the info required for skinning. Every mesh has kMaxLodCount number of GpuSceneSkin
struct GpuSceneSkin
{
	U32 m_boneTransformsOffset;
	U32 m_vertexCount;
	U32 m_padding1;
	U32 m_padding2;

	U32 m_firstBoneWeights;
	U32 m_firstBoneIndices;
	U32 m_firstPosition; // Vertex position in default pose
	U32 m_firstNormal; // Vertex normal in default pose

	U32 m_firstOutPosition;
	U32 m_firstOutNormal;
	U32 m_firstOutPrevPosition;
	U32 m_padding3;

	Vec3 m_positionTranslation;
	F32 m_positionScale;
};
static_assert(sizeof(GpuSceneSkin) == sizeof(Vec4) * 4);

// Contains common properties for all particle emitters. Primary use is for the simulation
struct GpuSceneParticleEmitter2
{
	U32 m_particleStateSteamOffsets[(U32)ParticleProperty::kCount]; // Points to arrays of particle properties. In the GPU scene
	U32 m_aliveParticleCount; // The number of the alive particles
	U32 m_aliveParticleIndicesOffset; // Points to arrays of indices of the alive particles. Used when rendering
	U32 m_particleCount; // The total number of particles

	F32 m_emissionPeriod; // How often the emitter emits new particles. In secs. Required
	F32 m_timeLeftForNextEmission;
	U32 m_particlesPerEmission;
	U32 m_particleEmitterPropertiesOffset; // Points to a AnKiParticleEmitterProperties struct that is located in the GPU scene

	Vec3 m_particleAabbMin;
	U32 m_reinitializeOnNextUpdate ANKI_CPP_CODE(= 1); // Re-init all particles on next update

	Vec3 m_particleAabbMax;
	U32 m_worldTransformsIndex;

	U32 m_uuid; // This is the UUID of the ParticleEmitterComponent
	U32 m_padding0;
	U32 m_padding1;
	U32 m_padding2;
};
static_assert(sizeof(GpuSceneParticleEmitter2) % sizeof(Vec4) == 0);

// A hash of all visible renderables. If it matches between vis tests then skip the drawcalls. Touched only by the GPU.
struct GpuSceneLightVisibleRenderablesHash
{
	U32 m_hash;
};

// Point or spot light.
struct GpuSceneLight
{
	U32 m_isPointLight : 1;
	U32 m_isSpotLight : 1;
	U32 m_shadow : 1;
	U32 m_cpuFeedback : 1; // If true the GPU visibility will inform the CPU about it
	U32 m_padding0 : 28;
	F32 m_influenceRadius ANKI_CPP_CODE(= 0.0f); // Radius
	F32 m_innerCosHalfAngle; // Only for spot light.
	F32 m_outerCosHalfAngle; // Only for spot light.

	Vec3 m_position ANKI_CPP_CODE(= Vec3(kSomeFarDistance)); // Position in world space.
	F32 m_sourceRadius ANKI_CPP_CODE(= 0.0f); // Physical size of the emitter

	Vec3 m_luminousIntensity ANKI_CPP_CODE(= Vec3(0.0f)); // In candela, spread over RGB. Feeds both the diffuse and the specular lobe
	U32 m_visibleRenderablesHashIndex; // Points to a GpuSceneLightVisibleRenderablesHash

	U32 m_componentArrayIndex; // Array index of the LightComponent in the CPU scene.
	U32 m_gpuSceneArrayIndex; // The index in the GPU scene array
	U32 m_sceneNodeUuid; // For object picking
	U32 m_componentUuid; // The UUID of the LightComponent

	Vec3 m_direction; // Only for spot light. Light direction.
	U32 m_padding1;

	// If it's a spot light the 4 first rows are the texture matrix. If it's point light it's the UV viewports in the shadow atlas
	Vec4 m_spotLightMatrixOrPointLightUvViewports[6u];
};
static_assert(sizeof(GpuSceneLight) % sizeof(Vec4) == 0);

// Representation of a reflection probe.
struct GpuSceneReflectionProbe
{
	Vec3 m_position; // Position of the probe in world space.
	U32 m_cubeTexture : 31; // Bindless index of the reflection texture
	U32 m_cpuFeedback : 1;

	Vec3 m_aabbMin ANKI_CPP_CODE(= Vec3(kSomeFarDistance));
	U32 m_componentUuid; // The UUID of the ReflectionProbeComponent

	Vec3 m_aabbMax ANKI_CPP_CODE(= Vec3(kSomeFarDistance));
	U32 m_componentArrayIndex; // Array in the CPU scene.

	U32 m_sceneNodeUuid; // For object picking
	U32 m_padding1;
	U32 m_padding2;
	U32 m_padding3;
};
static_assert(sizeof(GpuSceneReflectionProbe) % sizeof(Vec4) == 0);

// Global illumination probe
struct GpuSceneGlobalIlluminationProbe
{
	Vec3 m_aabbMin ANKI_CPP_CODE(= Vec3(kSomeFarDistance));
	U32 m_componentUuid; // The UUID of the GlobalIlluminationProbeComponent

	Vec3 m_aabbMax ANKI_CPP_CODE(= Vec3(kSomeFarDistance));
	U32 m_componentArrayIndex : 31; // Array in the CPU scene.
	U32 m_cpuFeedback : 1;

	U32 m_volumeTexture; // Bindless index of the irradiance volume texture.
	F32 m_halfTexelSizeU; // (1.0 / textureSize(texArr[textureIndex]).x) / 2.0
	F32 m_fadeDistance; // Used to calculate a factor that is zero when fragPos is close to AABB bounds and 1.0 at fadeDistance and less
	U32 m_sceneNodeUuid; // For object picking
};
constexpr U32 kSizeof_GpuSceneGlobalIlluminationProbe = 3u * sizeof(Vec4);
static_assert(sizeof(GpuSceneGlobalIlluminationProbe) == kSizeof_GpuSceneGlobalIlluminationProbe);

// Decal
struct GpuSceneDecal
{
	U32 m_diffuseTexture;
	U32 m_roughnessMetalnessTexture;
	F32 m_diffuseBlendFactor;
	F32 m_roughnessMetalnessFactor;

	Mat4 m_textureMatrix;

	Vec3 m_sphereCenter ANKI_CPP_CODE(= Vec3(kSomeFarDistance));
	F32 m_sphereRadius ANKI_CPP_CODE(= 0.0f);

	U32 m_sceneNodeUuid; // For object picking
	U32 m_padding1;
	U32 m_padding2;
	U32 m_padding3;
};
static_assert(sizeof(GpuSceneDecal) % sizeof(Vec4) == 0);

// Fog density volume
struct GpuSceneFogDensityVolume
{
	Vec3 m_aabbMinOrSphereCenter ANKI_CPP_CODE(= Vec3(kSomeFarDistance));
	U32 m_isBox ANKI_CPP_CODE(= 1);

	Vec3 m_aabbMaxOrSphereRadius ANKI_CPP_CODE(= Vec3(kSomeFarDistance));
	F32 m_density;

	U32 m_sceneNodeUuid; // For object picking
	U32 m_padding1;
	U32 m_padding2;
	U32 m_padding3;
};
static_assert(sizeof(GpuSceneFogDensityVolume) % sizeof(Vec4) == 0);

enum class GpuSceneNonRenderableObjectType : U32
{
	kLight,
	kDecal,
	kFogDensityVolume,
	kReflectionProbe,
	kGlobalIlluminationProbe,

	kCount,
	kFirst = 0
};
ANKI_ENUM_ALLOW_NUMERIC_OPERATIONS(GpuSceneNonRenderableObjectType)

#define ANKI_GPU_SCENE_NON_RENDERABLE_OBJECT_TYPE_LIGHT 0
#define ANKI_GPU_SCENE_NON_RENDERABLE_OBJECT_TYPE_DECAL 1
#define ANKI_GPU_SCENE_NON_RENDERABLE_OBJECT_TYPE_FOG_DENSITY_VOLUME 2
#define ANKI_GPU_SCENE_NON_RENDERABLE_OBJECT_TYPE_REFLECTION_PROBE 3
#define ANKI_GPU_SCENE_NON_RENDERABLE_OBJECT_TYPE_GLOBAL_ILLUMINATION_PROBE 4
#define ANKI_GPU_SCENE_NON_RENDERABLE_OBJECT_TYPE_COUNT 5

enum class GpuSceneNonRenderableObjectTypeBit : U32
{
	kNone = 0,

	kPLight = 1 << 0,
	kDecal = 1 << 1,
	kFogDensityVolume = 1 << 2,
	kReflectionProbe = 1 << 3,
	kGlobalIlluminationProbe = 1 << 4,
};
ANKI_ENUM_ALLOW_NUMERIC_OPERATIONS(GpuSceneNonRenderableObjectTypeBit)

// Non-renderable types that require GPU to CPU feedback
enum class GpuSceneNonRenderableObjectTypeWithFeedback : U32
{
	kLight,
	kReflectionProbe,
	kGlobalIlluminationProbe,

	kCount,
	kFirst = 0
};
ANKI_ENUM_ALLOW_NUMERIC_OPERATIONS(GpuSceneNonRenderableObjectTypeWithFeedback)

inline GpuSceneNonRenderableObjectTypeWithFeedback toGpuSceneNonRenderableObjectTypeWithFeedback(GpuSceneNonRenderableObjectType type)
{
	GpuSceneNonRenderableObjectTypeWithFeedback ret;
	switch(type)
	{
	case GpuSceneNonRenderableObjectType::kLight:
		ret = GpuSceneNonRenderableObjectTypeWithFeedback::kLight;
		break;
	case GpuSceneNonRenderableObjectType::kGlobalIlluminationProbe:
		ret = GpuSceneNonRenderableObjectTypeWithFeedback::kGlobalIlluminationProbe;
		break;
	case GpuSceneNonRenderableObjectType::kReflectionProbe:
		ret = GpuSceneNonRenderableObjectTypeWithFeedback::kReflectionProbe;
		break;
	default:
		ret = GpuSceneNonRenderableObjectTypeWithFeedback::kCount;
	}
	return ret;
}

ANKI_END_NAMESPACE
