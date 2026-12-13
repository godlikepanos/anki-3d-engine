// Copyright (C) 2009-present, Panagiotis Christopoulos Charitos and contributors.
// All rights reserved.
// Code licensed under the BSD License.
// http://www.anki3d.org/LICENSE

#include <Tests/Framework/Framework.h>
#include <Tests/Gr/GrCommon.h>
#include <AnKi/Gr.h>

ANKI_TEST(Gr, TexelBuffers)
{
	commonInit();

	{
		constexpr Format kFormat = Format::kR8G8B8A8_Unorm;

		const Array<U8Vec4, 4> texels = {U8Vec4(1, 2, 3, 255), U8Vec4(11, 22, 33, 254), U8Vec4(21, 42, 63, 253), U8Vec4(31, 62, 93, 252)};

		BufferPtr readBuff = createBuffer(BufferUsageBit::kSrvCompute, ConstWeakArray(texels), "In");
		BufferPtr writeBuff = createBuffer(BufferUsageBit::kUavCompute, U8Vec4(U8(0)), texels.getSize(), "Out");

		constexpr const char* kSrc = R"(
Buffer<float4> g_in : register(t0);
RWBuffer<float4> g_out : register(u0);

[numthreads(4, 1, 1)]
void main(uint svDispatchThreadId : SV_DISPATCHTHREADID)
{
	g_out[svDispatchThreadId] = g_in[svDispatchThreadId];
}
)";
		ShaderPtr compShader = createShader(kSrc, ShaderType::kCompute);

		ShaderProgramInitInfo progInit("Program");
		progInit.m_computeShader = compShader.get();
		ShaderProgramPtr prog = GrManager::getSingleton().newShaderProgram(progInit);

		CommandBufferInitInfo cmdbInit;
		cmdbInit.m_flags |= CommandBufferFlag::kSmallBatch;

		CommandBufferPtr cmdb = GrManager::getSingleton().newCommandBuffer(cmdbInit);

		// Record
		cmdb->bindShaderProgram(prog.get());
		cmdb->bindSrv(0, 0, BufferView(readBuff.get()), kFormat);
		cmdb->bindUav(0, 0, BufferView(writeBuff.get()), kFormat);
		cmdb->dispatchCompute(1, 1, 1);
		cmdb->endRecording();

		FencePtr signalFence;
		GrManager::getSingleton().submit(cmdb.get(), {}, &signalFence);

		signalFence->clientWait(kMaxSecond);

		// Check results
		DynamicArray<U8Vec4> outTexels;
		readBuffer(writeBuff, outTexels);
		for(U32 i = 0; i < texels.getSize(); ++i)
		{
			ANKI_TEST_EXPECT_EQ(outTexels[i], texels[i]);
		}
	}

	commonDestroy();
}
