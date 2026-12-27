// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#include <AnKi/Resource/MaterialResource.h>
#include <AnKi/Resource/ResourceManager.h>
#include <AnKi/Resource/ImageResource.h>
#include <AnKi/Util/Xml.h>

namespace anki {

inline constexpr Array<CString, U32(BuiltinMutatorId::kCount)> kBuiltinMutatorNames = {{"NONE", "ANKI_VELOCITY"}};

static Bool mutatorValueExists(const ShaderBinaryMutator& m, MutatorValue val)
{
	for(MutatorValue v : m.m_values)
	{
		if(v == val)
		{
			return true;
		}
	}

	return false;
}

MaterialVariable::MaterialVariable()
{
	m_Vec4 = Vec4(0.0f);
}

MaterialVariable::~MaterialVariable()
{
}

MaterialResource::~MaterialResource()
{
	ResourceMemoryPool::getSingleton().free(m_prefilledLocalConstants);
}

const MaterialVariable* MaterialResource::tryFindVariableInternal(CString name) const
{
	for(const MaterialVariable& v : m_vars)
	{
		if(v.m_name == name)
		{
			return &v;
		}
	}

	return nullptr;
}

Error MaterialResource::load(CString filepath, Bool async)
{
	ResourceXmlDocument doc;
	XmlElement el;
	ANKI_CHECK(openFileParseXml(filepath, doc));

	// <material>
	XmlElement rootEl;
	ANKI_CHECK(doc.getChildElement("material", rootEl));

	// <shaderPrograms>
	XmlElement shaderProgramEl;
	ANKI_CHECK(rootEl.getChildElement("shaderProgram", shaderProgramEl));
	ANKI_CHECK(parseShaderProgram(shaderProgramEl, async));

	// <inputs>
	BitSet<128> varsSet(false);
	ANKI_CHECK(rootEl.getChildElementOptional("inputs", el));
	if(el)
	{
		XmlElement inputEl;
		ANKI_CHECK(el.getChildElement("input", inputEl));
		do
		{
			ANKI_CHECK(parseInput(inputEl, async, varsSet));
			ANKI_CHECK(inputEl.getNextSiblingElement("input", inputEl));
		} while(inputEl);
	}

	if(varsSet.countSetBits() != m_vars.getSize())
	{
		ANKI_RESOURCE_LOGV("Material doesn't contain default value for {} input variables", U32(m_vars.getSize() - varsSet.countSetBits()));

		// Remove unreferenced variables
		ResourceDynamicArray<MaterialVariable> newVars;
		for(U32 i = 0; i < m_vars.getSize(); ++i)
		{
			if(varsSet.get(i))
			{
				newVars.emplaceBack(std::move(m_vars[i]));
			}
		}

		m_vars = std::move(newVars);
	}

	prefillLocalConstants();

	return Error::kNone;
}

Error MaterialResource::parseShaderProgram(XmlElement shaderProgramEl, Bool async)
{
	// name
	CString shaderName;
	ANKI_CHECK(shaderProgramEl.getAttributeText("name", shaderName));

	ResourceString filepath;
	filepath.format("ShaderBinaries/{}.ankiprogbin", shaderName);

	ANKI_CHECK(ResourceManager::getSingleton().loadResource(filepath, m_prog, async));

	// Find present techniques
	for(const ShaderBinaryTechnique& t : m_prog->getBinary().m_techniques)
	{
		if(t.m_name.getBegin() == CString("VBufferLegacy"))
		{
			m_techniquesMask |= RenderingTechniqueBit::kVBuffer;
			m_shaderTechniques[RenderingTechnique::kVBuffer] |= ShaderTechniqueBit::kLegacy;
		}
		else if(t.m_name.getBegin() == CString("VBufferMeshShaders"))
		{
			m_techniquesMask |= RenderingTechniqueBit::kVBuffer;
			m_shaderTechniques[RenderingTechnique::kVBuffer] |= ShaderTechniqueBit::kMeshShaders;
		}
		else if(t.m_name.getBegin() == CString("ShadowsLegacy"))
		{
			m_techniquesMask |= RenderingTechniqueBit::kDepth;
			m_shaderTechniques[RenderingTechnique::kDepth] |= ShaderTechniqueBit::kLegacy;
		}
		else if(t.m_name.getBegin() == CString("ShadowsMeshShaders"))
		{
			m_techniquesMask |= RenderingTechniqueBit::kDepth;
			m_shaderTechniques[RenderingTechnique::kDepth] |= ShaderTechniqueBit::kMeshShaders;
		}
		else if(t.m_name.getBegin() == CString("ForwardMeshShaders"))
		{
			m_techniquesMask |= RenderingTechniqueBit::kForward;
			m_shaderTechniques[RenderingTechnique::kForward] |= ShaderTechniqueBit::kMeshShaders;
		}
		else if(t.m_name.getBegin() == CString("ForwardLegacy"))
		{
			m_techniquesMask |= RenderingTechniqueBit::kForward;
			m_shaderTechniques[RenderingTechnique::kForward] |= ShaderTechniqueBit::kLegacy;
		}
		else if(t.m_name.getBegin() == CString("GBuffer"))
		{
			m_techniquesMask |= RenderingTechniqueBit::kGBuffer;
		}
		else if(t.m_name.getBegin() == CString("RtMaterialFetch"))
		{
			if(GrManager::getSingleton().getDeviceCapabilities().m_rayTracing)
			{
				m_techniquesMask |= RenderingTechniqueBit::kRtMaterialFetch;
			}
		}
		else
		{
			ANKI_RESOURCE_LOGE("Found unneeded technique in the shader: {}", t.m_name.getBegin());
			return Error::kUserData;
		}
	}

	if(!m_techniquesMask)
	{
		ANKI_RESOURCE_LOGE("Missing at least one technique");
		return Error::kUserData;
	}

	const RenderingTechniqueBit allOpaque = RenderingTechniqueBit::kVBuffer | RenderingTechniqueBit::kGBuffer | RenderingTechniqueBit::kDepth;
	if(!!(m_techniquesMask & allOpaque) && (m_techniquesMask & allOpaque) != allOpaque)
	{
		ANKI_RESOURCE_LOGE("VBuffer, GBuffer and Shadows need to be all present or none should be");
		return Error::kUserData;
	}

	if(!!(m_techniquesMask & allOpaque) && !!(m_techniquesMask & RenderingTechniqueBit::kForward))
	{
		ANKI_RESOURCE_LOGE("Materials can't be both opaque (VBuffer, GBuffer and Shadows) and forward");
		return Error::kUserData;
	}

	if(m_shaderTechniques[RenderingTechnique::kVBuffer] != m_shaderTechniques[RenderingTechnique::kDepth])
	{
		ANKI_RESOURCE_LOGE("VBuffer and Shadows should both have the same legacy and mesh shader techniques");
		return Error::kUserData;
	}

	for(RenderingTechnique t : EnumIterable<RenderingTechnique>())
	{
		if(!!(m_shaderTechniques[t] & ShaderTechniqueBit::kMeshShaders) && !(m_shaderTechniques[t] & ShaderTechniqueBit::kLegacy))
		{
			ANKI_RESOURCE_LOGE("Techniques with mesh shaders need a legacy fallback");
			return Error::kUserData;
		}
	}

	// <mutation>
	XmlElement mutatorsEl;
	ANKI_CHECK(shaderProgramEl.getChildElementOptional("mutation", mutatorsEl));
	if(mutatorsEl)
	{
		ANKI_CHECK(parseMutators(mutatorsEl));
	}

	// And find the builtin mutators
	ANKI_CHECK(findBuiltinMutators());

	if(!!(m_techniquesMask & RenderingTechniqueBit::kGBuffer) && !(m_presentBuildinMutatorMask & U32(1u << BuiltinMutatorId::kVelocity)))
	{
		ANKI_RESOURCE_LOGE("The GBuffer technique needs the {} mutator", kBuiltinMutatorNames[BuiltinMutatorId::kVelocity]);
		return Error::kUserData;
	}

	// Create the vars
	ANKI_CHECK(createVars());

	return Error::kNone;
}

Error MaterialResource::parseMutators(XmlElement mutatorsEl)
{
	XmlElement mutatorEl;
	ANKI_CHECK(mutatorsEl.getChildElement("mutator", mutatorEl));

	U32 mutatorCount = 0;
	ANKI_CHECK(mutatorEl.getSiblingElementsCount(mutatorCount));
	++mutatorCount;
	ANKI_ASSERT(mutatorCount > 0);
	m_partialMutation.resize(mutatorCount);
	mutatorCount = 0;

	do
	{
		PartialMutation& pmutation = m_partialMutation[mutatorCount];

		// name
		CString mutatorName;
		ANKI_CHECK(mutatorEl.getAttributeText("name", mutatorName));
		if(mutatorName.isEmpty())
		{
			ANKI_RESOURCE_LOGE("Mutator name is empty");
			return Error::kUserData;
		}

		for(BuiltinMutatorId id : EnumIterable<BuiltinMutatorId>())
		{
			if(id == BuiltinMutatorId::kNone)
			{
				continue;
			}

			if(mutatorName == kBuiltinMutatorNames[id])
			{
				ANKI_RESOURCE_LOGE("Materials shouldn't list builtin mutators: {}", mutatorName);
				return Error::kUserData;
			}
		}

		if(mutatorName.find("ANKI_") == 0)
		{
			ANKI_RESOURCE_LOGE("Mutators can't start with ANKI_: {}", mutatorName);
			return Error::kUserData;
		}

		// value
		ANKI_CHECK(mutatorEl.getAttributeNumber("value", pmutation.m_value));

		// Find mutator
		pmutation.m_mutator = m_prog->tryFindMutator(mutatorName);

		if(!pmutation.m_mutator)
		{
			ANKI_RESOURCE_LOGE("Mutator not found in program {}", mutatorName);
			return Error::kUserData;
		}

		if(!mutatorValueExists(*pmutation.m_mutator, pmutation.m_value))
		{
			ANKI_RESOURCE_LOGE("Value {} is not part of the mutator {}", pmutation.m_value, mutatorName);
			return Error::kUserData;
		}

		// Advance
		++mutatorCount;
		ANKI_CHECK(mutatorEl.getNextSiblingElement("mutator", mutatorEl));
	} while(mutatorEl);

	ANKI_ASSERT(mutatorCount == m_partialMutation.getSize());

	return Error::kNone;
}

Error MaterialResource::findBuiltinMutators()
{
	U builtinMutatorCount = 0;

	// VELOCITY
	CString velocityMutatorName = kBuiltinMutatorNames[BuiltinMutatorId::kVelocity];
	const ShaderBinaryMutator* velocityMutator = m_prog->tryFindMutator(velocityMutatorName);
	if(velocityMutator)
	{
		if(velocityMutator->m_values.getSize() != 2)
		{
			ANKI_RESOURCE_LOGE("Mutator {} should have 2 values in the program", velocityMutatorName);
			return Error::kUserData;
		}

		for(U32 i = 0; i < velocityMutator->m_values.getSize(); ++i)
		{
			if(velocityMutator->m_values[i] != MutatorValue(i))
			{
				ANKI_RESOURCE_LOGE("Values of the {} mutator in the program are not the expected", velocityMutatorName);
				return Error::kUserData;
			}
		}

		++builtinMutatorCount;
		m_presentBuildinMutatorMask |= U32(1 << BuiltinMutatorId::kVelocity);
	}

	if(m_partialMutation.getSize() + builtinMutatorCount != m_prog->getBinary().m_mutators.getSize())
	{
		ANKI_RESOURCE_LOGE("Some mutatators are unacounted for");
		return Error::kUserData;
	}

	return Error::kNone;
}

Error MaterialResource::createVars()
{
	const ShaderBinary& binary = m_prog->getBinary();

	// Find struct
	const ShaderBinaryStruct* localConstantsStruct = nullptr;
	for(const ShaderBinaryStruct& strct : binary.m_structs)
	{
		if(CString(strct.m_name.getBegin()) == "AnKiLocalConstants")
		{
			localConstantsStruct = &strct;
			break;
		}
	}

	// Create vars
	for(U32 i = 0; localConstantsStruct && i < localConstantsStruct->m_members.getSize(); ++i)
	{
		const ShaderBinaryStructMember& member = localConstantsStruct->m_members[i];
		const CString memberName = member.m_name.getBegin();

		MaterialVariable& var = *m_vars.emplaceBack();
		var.m_name = memberName;
		var.m_dataType = member.m_type;
		var.m_offsetInLocalConstants = member.m_offset;
		var.m_isTexture = member.m_isTexture;
	}

	m_localConstantsSize = (localConstantsStruct) ? localConstantsStruct->m_size : 0;

	return Error::kNone;
}

Error MaterialResource::parseInput(XmlElement inputEl, Bool async, BitSet<128>& varsSet)
{
	// Get var name
	CString varName;
	ANKI_CHECK(inputEl.getAttributeText("name", varName));

	// Try find var
	MaterialVariable* foundVar = tryFindVariable(varName);
	if(!foundVar)
	{
		ANKI_RESOURCE_LOGE("Input name is wrong, variable not found: {}", varName);
		return Error::kUserData;
	}

	// Set check
	const U32 idx = U32(foundVar - m_vars.getBegin());
	if(varsSet.get(idx))
	{
		ANKI_RESOURCE_LOGE("Input already has a value: {}", varName);
		return Error::kUserData;
	}
	varsSet.set(idx);

	// Set the value
	if(foundVar->m_dataType == ShaderVariableDataType::kU32 && foundVar->m_isTexture)
	{
		// Bindless texture

		CString value;
		ANKI_CHECK(inputEl.getAttributeText("value", value));

		ANKI_CHECK(ResourceManager::getSingleton().loadResource(value, foundVar->m_image, async));
		foundVar->m_U32 = foundVar->m_image->getImageDescriptorIndex();
	}
	else
	{
		Error err = Error::kNone; // Don't use ANKI_CHECK because the compiler can't instantiate the "if constexpr"
		switch(foundVar->m_dataType)
		{
#define ANKI_SVDT_MACRO(type, baseType, rowCount, columnCount, isIntagralType) \
	case ShaderVariableDataType::k##type: \
		if constexpr(rowCount * columnCount > 1) \
		{ \
			auto& var = foundVar->ANKI_CONCATENATE(m_, type); \
			err = inputEl.getAttributeNumbers("value", var); \
		} \
		else \
		{ \
			err = inputEl.getAttributeNumber("value", foundVar->ANKI_CONCATENATE(m_, type)); \
		} \
		break;
#include <AnKi/Gr/ShaderVariableDataType.def.h>
		default:
			ANKI_ASSERT(0);
			break;
		}

		ANKI_CHECK(err);
	}

	return Error::kNone;
}

void MaterialResource::prefillLocalConstants()
{
	if(m_localConstantsSize == 0)
	{
		return;
	}

	m_prefilledLocalConstants = ResourceMemoryPool::getSingleton().allocate(m_localConstantsSize, 1);
	memset(m_prefilledLocalConstants, 0, m_localConstantsSize);

	// Init the buffer with the shader default values. Members that have an input will be overwritten by the loop bellow.
	const ShaderBinaryStruct* localConstantsStruct = nullptr;
	for(const ShaderBinaryStruct& strct : m_prog->getBinary().m_structs)
	{
		if(CString(strct.m_name.getBegin()) == "AnKiLocalConstants")
		{
			localConstantsStruct = &strct;
			break;
		}
	}
	ANKI_ASSERT(localConstantsStruct && localConstantsStruct->m_size == m_localConstantsSize);

	for(const ShaderBinaryStructMember& member : localConstantsStruct->m_members)
	{
		const U32 memberSize = getShaderVariableDataTypeInfo(member.m_type).m_size;
		ANKI_ASSERT(member.m_offset + memberSize <= m_localConstantsSize);
		ANKI_ASSERT(memberSize <= member.m_defaultValues.getSize());
		memcpy(static_cast<U8*>(m_prefilledLocalConstants) + member.m_offset, member.m_defaultValues.getBegin(), memberSize);
	}

	// Override what is set by the material
	for(const MaterialVariable& var : m_vars)
	{
		switch(var.m_dataType)
		{
#define ANKI_SVDT_MACRO(type, baseType, rowCount, columnCount, isIntagralType) \
	case ShaderVariableDataType::k##type: \
		ANKI_ASSERT(var.m_offsetInLocalConstants + sizeof(type) <= m_localConstantsSize); \
		memcpy(static_cast<U8*>(m_prefilledLocalConstants) + var.m_offsetInLocalConstants, &var.m_##type, sizeof(type)); \
		break;
#include <AnKi/Gr/ShaderVariableDataType.def.h>
		default:
			ANKI_ASSERT(0);
			break;
		}
	}
}

const MaterialVariant& MaterialResource::getOrCreateVariant(const RenderingKey& key_) const
{
	RenderingKey key = key_;

	// Sanitize the key
	if(!(m_presentBuildinMutatorMask & U32(1u << BuiltinMutatorId::kVelocity)) && key.getVelocity())
	{
		// Particles set their own velocity
		key.setVelocity(false);
	}

	if(key.getRenderingTechnique() != RenderingTechnique::kGBuffer && key.getVelocity())
	{
		// Only GBuffer technique can write to velocity buffers
		key.setVelocity(false);
	}

	if(key.getRenderingTechnique() == RenderingTechnique::kGBuffer && key.getMeshletRendering())
	{
		// GBuffer is compute only. The VBuffer stores if it was written by mesh shaders
		key.setMeshletRendering(false);
	}

	ANKI_ASSERT(!(key.getMeshletRendering() && !GrManager::getSingleton().getDeviceCapabilities().m_meshShaders)
				&& "Can't be asking for meshlet rendering if mesh shaders are not supported");
	ANKI_ASSERT(!key.getMeshletRendering() || !!(m_shaderTechniques[key.getRenderingTechnique()] & ShaderTechniqueBit::kMeshShaders));

	ANKI_ASSERT(!key.getVelocity() || !!(m_presentBuildinMutatorMask & U32(1 << BuiltinMutatorId::kVelocity)));

	MaterialVariant& variant = m_variantMatrix[key.getRenderingTechnique()][key.getVelocity()][key.getMeshletRendering()];

	// Check if it's initialized
	{
		RLockGuard lock(m_variantMatrixMtx);
		if(variant.m_prog.isCreated()) [[likely]]
		{
			return variant;
		}
	}

	// Not initialized, init it
	WLockGuard lock(m_variantMatrixMtx);

	// Check again
	if(variant.m_prog.isCreated())
	{
		return variant;
	}

	ShaderProgramResourceVariantInitInfo initInfo(m_prog);

	for(const PartialMutation& m : m_partialMutation)
	{
		initInfo.addMutation(m.m_mutator->m_name.getBegin(), m.m_value);
	}

	if(!!(m_presentBuildinMutatorMask & U32(1 << BuiltinMutatorId::kVelocity)))
	{
		initInfo.addMutation(kBuiltinMutatorNames[BuiltinMutatorId::kVelocity], MutatorValue(key.getVelocity()));
	}

	switch(key.getRenderingTechnique())
	{
	case RenderingTechnique::kGBuffer:
		initInfo.requestTechniqueAndTypes(ShaderTypeBit::kCompute, "GBuffer");
		break;
	case RenderingTechnique::kVBuffer:
		if(key.getMeshletRendering())
		{
			initInfo.requestTechniqueAndTypes(ShaderTypeBit::kMesh | ShaderTypeBit::kPixel, "VBufferMeshShaders");
		}
		else
		{
			initInfo.requestTechniqueAndTypes(ShaderTypeBit::kVertex | ShaderTypeBit::kPixel, "VBufferLegacy");
		}
		break;
	case RenderingTechnique::kDepth:
		if(key.getMeshletRendering())
		{
			initInfo.requestTechniqueAndTypes(ShaderTypeBit::kMesh | ShaderTypeBit::kPixel, "ShadowsMeshShaders");
		}
		else
		{
			initInfo.requestTechniqueAndTypes(ShaderTypeBit::kVertex | ShaderTypeBit::kPixel, "ShadowsLegacy");
		}
		break;
	case RenderingTechnique::kForward:
		if(key.getMeshletRendering())
		{
			initInfo.requestTechniqueAndTypes(ShaderTypeBit::kMesh | ShaderTypeBit::kPixel, "ForwardMeshShaders");
		}
		else
		{
			initInfo.requestTechniqueAndTypes(ShaderTypeBit::kVertex | ShaderTypeBit::kPixel, "ForwardLegacy");
		}
		break;
	case RenderingTechnique::kRtMaterialFetch:
		initInfo.requestTechniqueAndTypes(ShaderTypeBit::kAllHit, "RtMaterialFetch");
		break;
	default:
		ANKI_ASSERT(0);
	}

	const ShaderProgramResourceVariant* progVariant = nullptr;
	m_prog->getOrCreateVariant(initInfo, progVariant);

	if(!progVariant)
	{
		ANKI_RESOURCE_LOGF("Fetched skipped mutation on program {}", getFilepath());
	}

	variant.m_prog.reset(&progVariant->getProgram());

	if(!!(RenderingTechniqueBit(1 << key.getRenderingTechnique()) & RenderingTechniqueBit::kAllRt))
	{
		variant.m_rtShaderGroupHandleIndex = progVariant->getShaderGroupHandleIndex();
	}

	return variant;
}

Bool MaterialResource::isLoaded() const
{
	// Check the atomic first
	U32 loaded = m_loaded.load();
	if(loaded) [[likely]]
	{
		return true;
	}

	// Do expensive check after
	loaded = 1;
	for(const MaterialVariable& var : m_vars)
	{
		if(var.m_image)
		{
			loaded = loaded && var.m_image->isLoaded();
		}
	}

	if(loaded)
	{
		m_loaded.store(1);
	}

	return loaded;
}

} // end namespace anki
