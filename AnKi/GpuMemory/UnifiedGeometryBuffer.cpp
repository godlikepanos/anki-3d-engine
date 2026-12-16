// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#include <AnKi/GpuMemory/UnifiedGeometryBuffer.h>
#include <AnKi/Gr/GrManager.h>
#include <AnKi/Core/StatsSet.h>

namespace anki {

ANKI_SVAR(GpuMem, UnifiedGeomBufferAllocatedSize, StatCategory::kGpuMem, "UGB allocated", StatFlag::kBytes | StatFlag::kMainThreadUpdates)
ANKI_SVAR(GpuMem, UnifiedGeomBufferTotal, StatCategory::kGpuMem, "UGB total", StatFlag::kBytes | StatFlag::kMainThreadUpdates)
ANKI_SVAR(GpuMem, UnifiedGeomBufferFragmentation, StatCategory::kGpuMem, "UGB fragmentation", StatFlag::kFloat | StatFlag::kMainThreadUpdates)

void UnifiedGeometryBuffer::init()
{
	const PtrSize poolSize = g_cvarGpuMemUnifiedGeometryBufferSize;

	const Array classes = {1_KB, 8_KB, 32_KB, 128_KB, 512_KB, 4_MB, 8_MB, 16_MB, poolSize};

	BufferUsageBit buffUsage =
		BufferUsageBit::kVertexOrIndex | BufferUsageBit::kCopyDestination | BufferUsageBit::kAllSrv | BufferUsageBit::kUavCompute;

	if(GrManager::getSingleton().getDeviceCapabilities().m_rayTracing)
	{
		buffUsage |= BufferUsageBit::kAccelerationStructureBuild | BufferUsageBit::kAccelerationStructure;
	}

	m_pool.init(buffUsage, classes, poolSize, "UnifiedGeometry");

	// Allocate something dummy to force creating the GPU buffer
	UnifiedGeometryBufferAllocation alloc = allocate(16, 4);
	deferredFree(alloc);
}

void UnifiedGeometryBuffer::updateStats() const
{
	F32 externalFragmentation;
	PtrSize userAllocatedSize, totalSize;
	m_pool.getStats(externalFragmentation, userAllocatedSize, totalSize);

	g_svarGpuMemUnifiedGeomBufferAllocatedSize.set(userAllocatedSize);
	g_svarGpuMemUnifiedGeomBufferTotal.set(totalSize);
	g_svarGpuMemUnifiedGeomBufferFragmentation.set(externalFragmentation);
}

} // end namespace anki
