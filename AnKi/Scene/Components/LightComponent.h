// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#pragma once

#include <AnKi/Scene/Components/SceneComponent.h>
#include <AnKi/Scene/GpuSceneArray.h>
#include <AnKi/Math.h>
#include <AnKi/Collision/Common.h>

namespace anki {

// Forward
class Frustum;

enum class LightComponentType : U8
{
	kPoint,
	kSpot,
	kDirectional, // Basically the sun.

	kCount,
	kFirst = 0
};

inline constexpr Array<const Char*, U32(LightComponentType::kCount)> kLightComponentTypeNames = {"Point", "Spot", "Directional"};

class CascadeFrustum
{
public:
	Mat4 m_projectionMatrix;
	Mat3x4 m_viewMatrix;
	Mat3x4 m_transform;
	Vec3 m_eye; // In world space
	Array<F32, U32(FrustumPlaneType::kCount)> m_planes; // In local space
};

// Light component. Contains all the info of lights.
class LightComponent : public SceneComponent
{
	ANKI_SCENE_COMPONENT(LightComponent)

public:
	static constexpr F32 kMinSourceRadius = 10.0_cm;
	static constexpr F32 kMaxSourceRadius = 10.0_m;
	static constexpr F32 kMaxInfluenceRadius = 100.0_m;
	static constexpr F32 kMaxInfluenceDistance = 100.0_m;

	LightComponent(const SceneComponentInitInfo& init);

	~LightComponent();

	// Distance past which a light's illuminance falls under the reference and it can be culled. Makes the energy the cull discards a declared number
	// Ω=A/r^2 => A=Ω*r^2
	// I=Φ/Ω
	// E(r)=Φ/Α => E=Φ/(Ω*r^2) => E=(Φ/Ω)/r^2 => E=I/r^2
	// Where Ω: solid angle, Φ: luminous power, A: area, I: luminous intensity, E: illuminance, r: distance/radius
	// To compute r we need a base so we define another E' which is low and acts as our epsilon. E=E' and solve for r which is r=r'*sqrt(I/I')
	// The defaults are a candle (~1cd) seen from 50cm, so E'=4lx
	static F32 computeLightInfluenceRadius(F32 luminousIntensity, F32 refLuminousIntensity = 1.0f, F32 refDistance = 50.0_cm)
	{
		ANKI_ASSERT(luminousIntensity >= 0.0f);
		ANKI_ASSERT(refLuminousIntensity > 0.0f);
		ANKI_ASSERT(refDistance > 0.0f);
		return refDistance * sqrt(luminousIntensity / refLuminousIntensity);
	}

	LightComponent& setLightComponentType(LightComponentType type);

	LightComponentType getLightComponentType() const
	{
		return m_type;
	}

	// Colour of the light. Only its chromaticity matters, the luminance gets normalized away on upload, so changing the hue doesn't change how bright
	// the light is. Use setLuminousPower() or setIlluminance() for that.
	const Vec3& getColor() const
	{
		return m_color;
	}

	LightComponent& setColor(Vec3 color)
	{
		color = (ANKI_EXPECT(color >= Vec3(0.0f))) ? color : color.max(Vec3(0.0f));
		if(m_color != color)
		{
			m_color = color;
			m_otherDirty = true;
		}
		return *this;
	}

	// Total light emitted by the bulb, in lumens. Point and spot lights only.
	F32 getLuminousPower() const
	{
		return ANKI_EXPECT(m_type == LightComponentType::kPoint || m_type == LightComponentType::kSpot) ? m_pointAndSpot.m_luminousPower : 0.0f;
	}

	LightComponent& setLuminousPower(F32 lumens)
	{
		lumens = (ANKI_EXPECT(lumens >= 0.0f)) ? lumens : 0.0f;
		if(ANKI_EXPECT(m_type == LightComponentType::kPoint || m_type == LightComponentType::kSpot) && m_pointAndSpot.m_luminousPower != lumens)
		{
			m_pointAndSpot.m_luminousPower = lumens;
			m_otherDirty = true;
		}
		return *this;
	}

	// Light arriving on a surface facing the light, in lux. Directional lights only, since they're the ones far enough away for it to be constant.
	F32 getIlluminance() const
	{
		return (ANKI_EXPECT(m_type == LightComponentType::kDirectional)) ? m_dir.m_illuminance : 0.0f;
	}

	LightComponent& setIlluminance(F32 lux)
	{
		lux = (ANKI_EXPECT(lux >= 0.0f)) ? lux : 0.0f;
		if(ANKI_EXPECT(m_type == LightComponentType::kDirectional) && m_dir.m_illuminance != lux)
		{
			m_dir.m_illuminance = lux;
			m_otherDirty = true;
		}
		return *this;
	}

	// Physical size of the emitter. Bounds the inverse-square falloff up close and is the sphere that the ray traced paths sample.
	F32 getSourceRadius() const
	{
		return (ANKI_EXPECT(m_type == LightComponentType::kPoint || m_type == LightComponentType::kSpot)) ? m_pointAndSpot.m_sourceRadius : 0.0f;
	}

	LightComponent& setSourceRadius(F32 radius)
	{
		radius = (ANKI_EXPECT(radius >= kMinSourceRadius && radius <= kMaxSourceRadius)) ? radius : clamp(radius, kMinSourceRadius, kMaxSourceRadius);
		if(ANKI_EXPECT(m_type == LightComponentType::kPoint || m_type == LightComponentType::kSpot) && m_pointAndSpot.m_sourceRadius != radius)
		{
			m_pointAndSpot.m_sourceRadius = radius;
			m_otherDirty = true;
		}
		return *this;
	}

	// How far the light reaches. Only feeds culling and the falloff window, it doesn't change how bright the light is.
	F32 getInfluenceRadius() const
	{
		return (ANKI_EXPECT(m_type == LightComponentType::kPoint)) ? m_pointAndSpot.m_influenceRadius : 0.0f;
	}

	LightComponent& setInfluenceRadius(F32 radius)
	{
		radius = (ANKI_EXPECT(radius >= kMinSourceRadius && radius <= kMaxInfluenceRadius)) ? radius
																							: clamp(radius, kMinSourceRadius, kMaxInfluenceRadius);
		if(ANKI_EXPECT(m_type == LightComponentType::kPoint) && m_pointAndSpot.m_influenceRadius != radius)
		{
			m_pointAndSpot.m_influenceRadius = radius;
			m_shapeDirty = true;
		}
		return *this;
	}

	// Recalculates the influence radius based on the light's luminous power. See computeLightInfluenceRadius()
	LightComponent& recomputeInfluenceRadius()
	{
		if(ANKI_EXPECT(m_type == LightComponentType::kPoint))
		{
			const F32 candela = getLuminousPower() / (4.0f * kPi);
			const F32 newRadius = clamp(computeLightInfluenceRadius(candela), kMinSourceRadius, kMaxInfluenceRadius);
			setInfluenceRadius(newRadius);
		}
		return *this;
	}

	// The spot light's equivalent of the influence radius: the length of the cone.
	F32 getInfluenceDistance() const
	{
		return (ANKI_EXPECT(m_type == LightComponentType::kSpot)) ? m_pointAndSpot.m_influenceRadius : 0.0f;
	}

	LightComponent& setInfluenceDistance(F32 distance)
	{
		distance = (ANKI_EXPECT(distance >= kMinSourceRadius && distance <= kMaxInfluenceDistance))
					   ? distance
					   : clamp(distance, kMinSourceRadius, kMaxInfluenceDistance);
		if(ANKI_EXPECT(m_type == LightComponentType::kSpot) && m_pointAndSpot.m_influenceRadius != distance)
		{
			m_pointAndSpot.m_influenceRadius = distance;
			m_shapeDirty = true;
		}
		return *this;
	}

	// Recalculates the influence distance based on the light's luminous power. See computeLightInfluenceRadius()
	LightComponent& recomputeInfluenceDistance()
	{
		if(ANKI_EXPECT(m_type == LightComponentType::kSpot))
		{
			const F32 candela = getLuminousPower() / kPi;
			const F32 newDist = clamp(computeLightInfluenceRadius(candela), kMinSourceRadius, kMaxInfluenceDistance);
			setInfluenceDistance(newDist);
		}
		return *this;
	}

	F32 getInnerAngle() const
	{
		return (ANKI_EXPECT(m_type == LightComponentType::kSpot)) ? m_spot.m_innerAngle : 0.0f;
	}

	LightComponent& setInnerAngle(F32 angle)
	{
		angle = (ANKI_EXPECT(angle >= 0.0f)) ? angle : 0.0f;
		if(ANKI_EXPECT(m_type == LightComponentType::kSpot) && m_spot.m_innerAngle != angle)
		{
			m_spot.m_innerAngle = angle;
			m_shapeDirty = true;
		}
		return *this;
	}

	F32 getOuterAngle() const
	{
		return (ANKI_EXPECT(m_type == LightComponentType::kSpot)) ? m_spot.m_outerAngle : 0.0f;
	}

	LightComponent& setOuterAngle(F32 angle)
	{
		angle = (ANKI_EXPECT(angle >= 0.0f)) ? angle : 0.0f;
		if(ANKI_EXPECT(m_type == LightComponentType::kSpot) && m_spot.m_outerAngle != angle)
		{
			m_spot.m_outerAngle = angle;
			m_shapeDirty = true;
		}
		return *this;
	}

	Bool getShadowEnabled() const
	{
		return m_shadow;
	}

	LightComponent& setShadowEnabled(Bool enabled)
	{
		if(enabled != m_shadow)
		{
			m_shadow = enabled;
			m_shapeDirty = m_otherDirty = true;
		}
		return *this;
	}

	Vec3 getDirection() const
	{
		return -m_worldTransform.getRotation().getZAxis().xyz;
	}

	Vec3 getWorldPosition() const
	{
		return m_worldTransform.getOrigin().xyz;
	}

	// Set the direction of the directional light by setting the date and hour.
	LightComponent& setDirectionFromTimeOfDay(I32 month, I32 day, F32 hour)
	{
		if(ANKI_EXPECT(m_type == LightComponentType::kDirectional))
		{
			ANKI_EXPECT(month >= 0 && month < 12);
			ANKI_EXPECT(day >= 0 && day < 31);
			ANKI_EXPECT(hour >= 0.0f && hour <= 24.0f);
			m_dir.m_month = clamp(month, 0, 11);
			m_dir.m_day = clamp(day, 0, 30);
			m_dir.m_hour = clamp(hour, 0.0f, 24.0f);
			m_shapeDirty = true;
		}
		return *this;
	}

	// Get the fields which might or might not have come from the direction of the light
	void getTimeOfDay(I32& month, I32& day, F32& hour) const
	{
		if(ANKI_EXPECT(m_type == LightComponentType::kDirectional))
		{
			month = m_dir.m_month;
			day = m_dir.m_day;
			hour = m_dir.m_hour;
		}
		else
		{
			month = day = 0;
			hour = 0.0f;
		}
	}

	ANKI_INTERNAL const Mat4& getSpotLightViewProjectionMatrix() const
	{
		ANKI_ASSERT(m_type == LightComponentType::kSpot);
		return m_spot.m_viewProjMat;
	}

	ANKI_INTERNAL const Mat3x4& getSpotLightViewMatrix() const
	{
		ANKI_ASSERT(m_type == LightComponentType::kSpot);
		return m_spot.m_viewMat;
	}

	// Calculate some matrices for each cascade. For dir lights.
	// cameraFrustum: Who is looking at the light.
	// cascadeDistances: The distances of the cascades.
	// cascadeFrustums: The output
	ANKI_INTERNAL void computeCascadeFrustums(const Frustum& cameraFrustum, ConstWeakArray<F32> cascadeDistances,
											  WeakArray<CascadeFrustum> cascadeFrustums) const;

	ANKI_INTERNAL void setShadowAtlasUvViewports(ConstWeakArray<Vec4> viewports);

	ANKI_INTERNAL const GpuSceneArrays::Light::Allocation& getGpuSceneLightAllocation() const
	{
		return m_gpuSceneLight;
	}

#if ANKI_WITH_EDITOR
	ANKI_INTERNAL SceneNode& getSceneNode() const
	{
		return *m_node;
	}
#endif

private:
	Vec3 m_color = Vec3(1.0f);
	Transform m_worldTransform = Transform::getIdentity();

	class Spot
	{
	public:
		Mat3x4 m_viewMat = Mat3x4::getIdentity();
		Mat4 m_viewProjMat = Mat4::getIdentity();
		F32 m_outerAngle = toRad(30.0f);
		F32 m_innerAngle = toRad(15.0f);
	};

	class PointAndSpot
	{
	public:
		F32 m_sourceRadius = kMinSourceRadius;
		F32 m_influenceRadius = 1.0f;
		F32 m_luminousPower = 1000.0f; // In Lumens. Roughly a 75W incandescent bulb.
	};

	class Dir
	{
	public:
		F32 m_illuminance = 100000.0f; // Lux. Clear sky at noon.
		I32 m_month = -1;
		I32 m_day = -1;
		F32 m_hour = -1.0;
	};

	Spot m_spot;
	PointAndSpot m_pointAndSpot;
	Dir m_dir;

	GpuSceneArrays::Light::Allocation m_gpuSceneLight;
	GpuSceneArrays::LightVisibleRenderablesHash::Allocation m_hash;

	Array<Vec4, 6> m_shadowAtlasUvViewports;

	LightComponentType m_type;

	U8 m_shadow : 1 = false;
	U8 m_shapeDirty : 1 = true;
	U8 m_otherDirty : 1 = true;
	U8 m_shadowAtlasUvViewportCount : 3 = 0;

#if ANKI_WITH_EDITOR
	SceneNode* m_node = nullptr;
#endif

	void update(SceneComponentUpdateInfo& info, Bool& updated) override;

	Error serialize(SceneSerializer& serializer) override;
};

} // end namespace anki
