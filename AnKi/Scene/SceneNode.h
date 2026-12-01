// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#pragma once

#include <AnKi/Scene/Components/SceneComponent.h>
#include <AnKi/Util/Hierarchy.h>
#include <AnKi/Util/Enum.h>
#include <AnKi/Util/DynamicBitSet.h>

namespace anki {

class Scene;

// Opaque data passed to the constructor
class SceneNodeInitInfo
{
	friend class SceneNode;
	friend class SceneGraph;

private:
	CString m_name;
	U32 m_nodeUuid = 0;
	U32 m_sceneUuid = 0;
	U32 m_sceneIndex = kMaxU32;
};

class SceneNodeRegistryRecord : public GlobalRegistryRecord
{
public:
	using GetClassSizeCallback = U32 (*)();
	using ConstructCallback = void (*)(void*, const SceneNodeInitInfo&);

	GetClassSizeCallback m_getClassSizeCallback = nullptr;
	ConstructCallback m_constructCallback = nullptr;

	SceneNodeRegistryRecord(const Char* className, GetClassSizeCallback getClassSizeCallback, ConstructCallback constructCallback)
		: GlobalRegistryRecord(className, GlobalRegistryRecordType::kSceneNode)
		, m_getClassSizeCallback(getClassSizeCallback)
		, m_constructCallback(constructCallback)
	{
	}
};

// It's required on all SceneNode derived classes. It registers some global info required by serialization
#define ANKI_REGISTER_SCENE_NODE_CLASS(className) \
	static U32 getClassSizeCallback() \
	{ \
		return U32(sizeof(className)); \
	} \
	static void constructCallback(void* memory, const SceneNodeInitInfo& inf) \
	{ \
		::new(memory) className(inf); \
	} \
	inline static SceneNodeRegistryRecord m_registryRecord{ANKI_STRINGIZE(className), getClassSizeCallback, constructCallback}; \
	const SceneNodeRegistryRecord* getSceneNodeRegistryRecord() const override \
	{ \
		static_assert(std::is_final_v<className>, "ANKI_REGISTER_SCENE_NODE_CLASS only in final classes"); \
		return &m_registryRecord; \
	}

// Used in SceneNode::update()
class SceneNodeUpdateInfo
{
public:
	const Second m_previousTime;
	const Second m_currentTime;
	const Second m_dt;
	const Bool m_paused;

	SceneNodeUpdateInfo(Second prevTime, Second crntTime, Bool paused)
		: m_previousTime(prevTime)
		, m_currentTime(crntTime)
		, m_dt(crntTime - prevTime)
		, m_paused(paused)
	{
	}
};

enum class ReparentFlag : U32
{
	kNone,
	kKeepWorldTransform = 1 << 0 // When changing parent or removing one try to adjust the local transform to keep the world intact
};
ANKI_ENUM_ALLOW_NUMERIC_OPERATIONS(ReparentFlag);

// Base class of the scene
class SceneNode : private IntrusiveHierarchy<SceneNode>
{
	friend class SceneComponent;
	friend class SceneGraph;

	template<typename>
	friend class IntrusiveHierarchy;

public:
	using Base = IntrusiveHierarchy<SceneNode>;

	SceneNode(const SceneNodeInitInfo& inf);

	virtual ~SceneNode();

	// ===========================================================================
	// Misc                                                                      =
	// ===========================================================================

	// Return the name. It may be empty for nodes that we don't want to track.
	CString getName() const
	{
		return (!m_name.isEmpty()) ? m_name.toCString() : "Unnamed";
	}

	// Operation is partially deferred. Scene node won't be searchable until the next frame.
	void setName(CString name);

	U32 getUuid() const
	{
		ANKI_ASSERT(m_sceneUuid && m_nodeUuid);
		return (m_sceneUuid << kSceneNodeUuidBits) | m_nodeUuid;
	}

	ANKI_INTERNAL U32 getNodeUuid() const
	{
		ANKI_ASSERT(m_nodeUuid > 0);
		return m_nodeUuid;
	}

	ANKI_INTERNAL U32 getSceneUuid() const
	{
		ANKI_ASSERT(m_sceneUuid > 0);
		return m_sceneUuid;
	}

	Scene& getScene()
	{
		const SceneNode* constThis = this;
		return const_cast<Scene&>(constThis->getScene());
	}

	const Scene& getScene() const;

	Bool isMarkedForDeletion() const
	{
		return m_markedForDeletion;
	}

	// Mark this and the children nodes for deletion
	void markForDeletion();

	// Enable serialization for this node, its components and its children
	void setSerialization(Bool enable)
	{
		m_serialize = enable;
	}

	Bool getSerialization() const
	{
		return m_serialize;
	}

	// Some nodes may need to be updated even on pause
	void setUpdateOnPause(Bool update)
	{
		m_updateOnPause = update;
	}

	Bool getUpdateOnPause() const
	{
		return m_updateOnPause;
	}

	Timestamp getComponentMaxTimestamp() const
	{
		return m_maxComponentTimestamp;
	}

	void setComponentMaxTimestamp(Timestamp maxComponentTimestamp)
	{
		ANKI_ASSERT(maxComponentTimestamp > 0);
		m_maxComponentTimestamp = maxComponentTimestamp;
	}

	virtual const SceneNodeRegistryRecord* getSceneNodeRegistryRecord() const
	{
		return nullptr;
	}

	// ===========================================================================
	// Callbacks                                                                 =
	// ===========================================================================

	// This is called by the scenegraph every frame after all component updates. By default it does nothing.
	virtual void update([[maybe_unused]] SceneNodeUpdateInfo& info)
	{
	}

	// It's called when a node enters a trigger. This callback will be called for the trigger as well as the entering node. So the "otherNode" is
	// the trigger or the entering node. This is executed in a thread-safe environment where it's safe to write to "this" as well as "otherNode"
	virtual void onTriggerEnter([[maybe_unused]] SceneNode* otherNode)
	{
	}

	// See onTriggerEnter
	virtual void onTriggerExit([[maybe_unused]] SceneNode* otherNode)
	{
	}

	// It's called when an animation starts.
	virtual void onAnimationStarted([[maybe_unused]] U32 trackIndex, [[maybe_unused]] U32 animId)
	{
	}

	// It's called when an animation ends.
	virtual void onAnimationEnded([[maybe_unused]] U32 trackIndex, [[maybe_unused]] U32 animId)
	{
	}

	// Extra serialization for the derived classes
	virtual Error serialize([[maybe_unused]] SceneSerializer& serializer)
	{
		return Error::kNone;
	}

	// ===========================================================================
	// Hierarchy manipulation                                                    =
	// ===========================================================================

	// Changes in the hierarchy are deferred and won't be visible until the next frame

	U32 getChildrenCount() const
	{
		return m_children.getSize();
	}

	WeakArray<SceneNode*> getChildren()
	{
		return WeakArray(m_children);
	}

	ConstWeakArray<SceneNode*> getChildren() const
	{
		return ConstWeakArray(m_children);
	}

	template<typename TFunc>
	FunctorContinue visitAllChildren(TFunc func)
	{
		FunctorContinue cont = FunctorContinue::kContinue;
		for(SceneNode* child : m_children)
		{
			cont = visitAllChildrenRecursive(child, func);
			if(cont == FunctorContinue::kStop)
			{
				break;
			}
		}
		return cont;
	}

	void setParent(SceneNode* parent, ReparentFlag flags = ReparentFlag::kNone);

	SceneNode* getParent() const
	{
		return m_parent;
	}

	// ===========================================================================
	// Component manipulation                                                    =
	// ===========================================================================

	// Iterate all components.
	template<typename TFunct>
	void iterateComponents(TFunct func) const
	{
		for(U32 i = 0; i < m_components.getSize(); ++i)
		{
			if(func(*m_components[i]) == FunctorContinue::kStop)
			{
				break;
			}
		}
	}

	// Iterate all components.
	template<typename TFunct>
	void iterateComponents(TFunct func)
	{
		for(U32 i = 0; i < m_components.getSize(); ++i)
		{
			if(func(*m_components[i]) == FunctorContinue::kStop)
			{
				break;
			}
		}
	}

	// Iterate all components of a specific type
	template<typename TComponent, typename TFunct>
	void iterateComponentsOfType(TFunct func) const
	{
		if(hasComponent<TComponent>())
		{
			for(U32 i = 0; i < m_components.getSize(); ++i)
			{
				if(m_components[i]->getType() == TComponent::kClassType)
				{
					if(func(static_cast<const TComponent&>(*m_components[i])) == FunctorContinue::kStop)
					{
						break;
					}
				}
			}
		}
	}

	// Iterate all components of a specific type
	template<typename TComponent, typename TFunct>
	void iterateComponentsOfType(TFunct func)
	{
		if(hasComponent<TComponent>())
		{
			for(U32 i = 0; i < m_components.getSize(); ++i)
			{
				if(m_components[i]->getType() == TComponent::kClassType)
				{
					if(func(static_cast<TComponent&>(*m_components[i])) == FunctorContinue::kStop)
					{
						break;
					}
				}
			}
		}
	}

	// Try getting a pointer to the first component of the requested type
	template<typename TComponent>
	const TComponent* tryGetFirstComponentOfType() const
	{
		if(hasComponent<TComponent>())
		{
			for(U32 i = 0; i < m_components.getSize(); ++i)
			{
				if(m_components[i]->getType() == TComponent::kClassType)
				{
					return static_cast<const TComponent*>(m_components[i]);
				}
			}
		}
		return nullptr;
	}

	// Try getting a pointer to the first component of the requested type
	template<typename TComponent>
	TComponent* tryGetFirstComponentOfType()
	{
		const TComponent* c = static_cast<const SceneNode*>(this)->tryGetFirstComponentOfType<TComponent>();
		return const_cast<TComponent*>(c);
	}

	// Get a pointer to the first component of the requested type
	template<typename TComponent>
	const TComponent& getFirstComponentOfType() const
	{
		const TComponent* out = tryGetFirstComponentOfType<TComponent>();
		ANKI_ASSERT(out != nullptr);
		return *out;
	}

	// Get a pointer to the first component of the requested type
	template<typename TComponent>
	TComponent& getFirstComponentOfType()
	{
		const TComponent& c = static_cast<const SceneNode*>(this)->getFirstComponentOfType<TComponent>();
		return const_cast<TComponent&>(c);
	}

	// Try getting a pointer to the nth component of the requested type.
	template<typename TComponent>
	const TComponent* tryGetNthComponentOfType(U32 nth) const
	{
		if(hasComponent<TComponent>())
		{
			I32 inth = I32(nth);
			for(U32 i = 0; i < m_components.getSize(); ++i)
			{
				if(m_components[i]->getType() == TComponent::kClassType && inth-- == 0)
				{
					return static_cast<const TComponent*>(m_components[i]);
				}
			}
		}
		return nullptr;
	}

	// Try getting a pointer to the nth component of the requested type.
	template<typename TComponent>
	TComponent* tryGetNthComponentOfType(U32 nth)
	{
		const TComponent* c = static_cast<const SceneNode*>(this)->tryGetNthComponentOfType<TComponent>(nth);
		return const_cast<TComponent*>(c);
	}

	template<typename TComponent>
	const TComponent& getNthComponentOfType(U32 nth) const
	{
		const TComponent* out = tryGetNthComponentOfType<TComponent>(nth);
		ANKI_ASSERT(out);
		return *out;
	}

	template<typename TComponent>
	TComponent& getNthComponentOfType(U32 nth)
	{
		TComponent* out = tryGetNthComponentOfType<TComponent>(nth);
		ANKI_ASSERT(out);
		return *out;
	}

	// Get the nth component.
	template<typename TComponent>
	TComponent& getComponentAt(U32 idx)
	{
		ANKI_ASSERT(m_components[idx]->getType() == TComponent::kClassType);
		SceneComponent* c = m_components[idx];
		return *static_cast<TComponent*>(c);
	}

	// Get the nth component.
	template<typename TComponent>
	const TComponent& getComponentAt(U32 idx) const
	{
		ANKI_ASSERT(m_components[idx]->getType() == TComponent::kClassType);
		const SceneComponent* c = m_components[idx];
		return *static_cast<const TComponent*>(c);
	}

	U32 getComponentCount() const
	{
		return m_components.getSize();
	}

	template<typename TComponent>
	U32 countComponentsOfType() const
	{
		U32 count = 0;
		iterateComponentsOfType<TComponent>([&]([[maybe_unused]] const TComponent& c) {
			++count;
		});
		return count;
	}

	// Create and append a component to the components container. The SceneNode has the ownership.
	template<typename TComponent>
	TComponent* newComponent();

	template<typename TComponent>
	void deleteComponent(TComponent* comp);

	template<typename TComponent>
	Bool hasComponent() const
	{
		return !!((1u << SceneComponentTypeMask(TComponent::kClassType)) & m_componentTypeMask);
	}

	SceneComponentTypeMask getSceneComponentMask() const
	{
		return m_componentTypeMask;
	}

	// ===========================================================================
	// Transform manipulation                                                    =
	// ===========================================================================

	// Ignore parent nodes's transform.
	void setIgnoreParentTransform(Bool ignore)
	{
		m_ignoreParentNodeTransform = ignore;
	}

	Bool getIgnoreParentTransform() const
	{
		return m_ignoreParentNodeTransform;
	}

	const Transform& getLocalTransform() const
	{
		return m_ltrf;
	}

	void setLocalTransform(const Transform& transform)
	{
		m_ltrf = transform;
		m_localTransformDirty = true;
	}

	void setLocalOrigin(const Vec3& origin)
	{
		m_ltrf.setOrigin(origin);
		m_localTransformDirty = true;
	}

	Vec3 getLocalOrigin() const
	{
		return m_ltrf.getOrigin().xyz;
	}

	void setLocalRotation(const Mat3& rotation)
	{
		m_ltrf.setRotation(rotation);
		m_localTransformDirty = true;
	}

	Mat3 getLocalRotation() const
	{
		return m_ltrf.getRotation().getRotationPart();
	}

	void setLocalScale(const Vec3& scale)
	{
		m_ltrf.setScale(scale);
		m_localTransformDirty = true;
	}

	Vec3 getLocalScale() const
	{
		return m_ltrf.getScale().xyz;
	}

	const Transform& getWorldTransform() const
	{
		return m_wtrf;
	}

	const Transform& getPreviousWorldTransform() const
	{
		return m_prevWTrf;
	}

	Vec3 getWorldScale() const
	{
		return m_wtrf.getScale().xyz;
	}

	void rotateLocalX(F32 angleRad)
	{
		Mat3x4 r = m_ltrf.getRotation();
		r.rotateXAxis(angleRad);
		m_ltrf.setRotation(r);
		m_localTransformDirty = true;
	}

	void rotateLocalY(F32 angleRad)
	{
		Mat3x4 r = m_ltrf.getRotation();
		r.rotateYAxis(angleRad);
		m_ltrf.setRotation(r);
		m_localTransformDirty = true;
	}

	void rotateLocalZ(F32 angleRad)
	{
		Mat3x4 r = m_ltrf.getRotation();
		r.rotateZAxis(angleRad);
		m_ltrf.setRotation(r);
		m_localTransformDirty = true;
	}

	void moveLocalX(F32 distance)
	{
		Vec3 x_axis = m_ltrf.getRotation().getColumn(0);
		m_ltrf.setOrigin(m_ltrf.getOrigin() + Vec4(x_axis, 0.0f) * distance);
		m_localTransformDirty = true;
	}

	void moveLocalY(F32 distance)
	{
		Vec3 y_axis = m_ltrf.getRotation().getColumn(1);
		m_ltrf.setOrigin(m_ltrf.getOrigin() + Vec4(y_axis, 0.0) * distance);
		m_localTransformDirty = true;
	}

	void moveLocalZ(F32 distance)
	{
		Vec3 z_axis = m_ltrf.getRotation().getColumn(2);
		m_ltrf.setOrigin(m_ltrf.getOrigin() + Vec4(z_axis, 0.0) * distance);
		m_localTransformDirty = true;
	}

	void scale(F32 s)
	{
		m_ltrf.setScale(m_ltrf.getScale() * s);
		m_localTransformDirty = true;
	}

	void lookAtPoint(const Vec4& point)
	{
		m_ltrf = m_ltrf.lookAt(point, Vec4::yAxis());
		m_localTransformDirty = true;
	}

	Bool movedThisFrame() const
	{
		return m_transformUpdatedThisFrame;
	}

	// Returns true if the transform got updated
	ANKI_INTERNAL Bool updateTransform();

	ANKI_INTERNAL Bool isLocalTransformDirty() const
	{
		return m_localTransformDirty;
	}

private:
	class SerializeCommonArgs
	{
	public:
		class
		{
		public:
			// The component arrays are global to the SceneGraph so this marks which of their elements belong to a node that is being serialized
			Array<SceneDynamicBitSet<U32>, U32(SceneComponentType::kCount)> m_serializableComponentMask;

			Array<U32, U32(SceneComponentType::kCount)> m_componentsToBeSerializedCount = {};
		} m_write;

		class
		{
		public:
			SceneHashMap<U32, SceneNode*> m_nodeUuidToNode;
			SceneHashMap<U32, SceneNode*> m_componentUuidToNode;
		} m_read;
	};

	SceneString m_name; // A unique name.

	U32 m_nodeArrayIndex = kMaxU32; // Index in Scene::m_nodes
	U32 m_updatableNodesArrayIndex = kMaxU32; // Index in SceneGraph::m_updatableNodes

	U32 m_nodeUuid : kSceneNodeUuidBits = 0; // Persists serialization. Can have many scene nodes sharing the same UUID but be in different scenes
	U32 m_sceneUuid : kSceneUuidBits = 0;

	U8 m_sceneIndex = kMaxU8; // Index in SceneGraph::m_scenes

	// Flags
	Bool m_markedForDeletion : 1 = false;
	Bool m_localTransformDirty : 1 = true;
	Bool m_ignoreParentNodeTransform : 1 = false;
	Bool m_transformUpdatedThisFrame : 1 = true;
	Bool m_serialize : 1 = true;
	Bool m_updateOnPause : 1 = false;

	SceneNode* m_parent = nullptr;
	SceneDynamicArray<SceneNode*> m_children;

	SceneComponentTypeMask m_componentTypeMask = SceneComponentTypeMask::kNone;

	GrDynamicArray<SceneComponent*> m_components;

	Timestamp m_maxComponentTimestamp = 0;

	Transform m_ltrf = Transform::getIdentity(); // The transformation in local space
	Transform m_wtrf = Transform::getIdentity(); // The transformation in world space (local combined with parent's transformation)
	Transform m_prevWTrf = Transform::getIdentity(); // Keep the previous transformation for checking if it moved

	void addComponent(SceneComponent* newc);

	Error serializeCommon(SceneSerializer& serializer, SerializeCommonArgs& args);

	// For the IntrusiveHierarchy interface
	SceneDynamicArray<SceneNode*>& getHierarchyChildren()
	{
		return m_children;
	}

	const SceneDynamicArray<SceneNode*>& getHierarchyChildren() const
	{
		return m_children;
	}

	SceneNode* getHierarchyParent() const
	{
		return m_parent;
	}

	SceneNode*& getHierarchyParent()
	{
		return m_parent;
	}

	template<typename TFunc>
	FunctorContinue visitAllChildrenRecursive(SceneNode* node, TFunc func)
	{
		FunctorContinue cont = func(*node);

		if(cont == FunctorContinue::kContinue)
		{
			for(SceneNode* child : node->m_children)
			{
				cont = visitAllChildrenRecursive(child, func);
				if(cont == FunctorContinue::kStop)
				{
					break;
				}
			}
		}

		return cont;
	}
};

} // end namespace anki
