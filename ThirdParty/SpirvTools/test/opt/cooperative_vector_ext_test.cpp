// Copyright (c) 2026 The Khronos Group Inc.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// Optimizer regression tests for SPV_EXT_cooperative_vector.

#include <string>
#include <vector>

#include "gmock/gmock.h"
#include "source/opt/build_module.h"
#include "source/opt/instruction.h"
#include "source/opt/ir_context.h"
#include "spirv-tools/libspirv.hpp"
#include "spirv-tools/optimizer.hpp"

namespace spvtools {
namespace opt {
namespace {

using ::testing::HasSubstr;
using ::testing::Not;

const char* kCooperativeVectorModule = R"(
OpCapability Shader
OpCapability LongVectorEXT
OpCapability UntypedPointersKHR
OpCapability VulkanMemoryModel
OpCapability CooperativeVectorEXT
OpCapability CooperativeVectorTrainingEXT
OpExtension "SPV_EXT_long_vector"
OpExtension "SPV_KHR_untyped_pointers"
OpExtension "SPV_KHR_vulkan_memory_model"
OpExtension "SPV_EXT_cooperative_vector"
OpMemoryModel Logical Vulkan
OpEntryPoint GLCompute %main "main" %buffer %vector_buffer %long_vector_buffer %ubuffer
OpExecutionMode %main LocalSize 1 1 1
OpName %u4 "four"
OpName %u16 "vector_bytes"
OpName %s4 "signed_four"
OpName %stride "stride"
OpName %signed_stride "signed_stride"
OpDecorate %array ArrayStride 4
OpDecorate %vector_array ArrayStride 16
OpDecorate %long_vector_array ArrayStride 16
OpDecorate %block Block
OpMemberDecorate %block 0 Offset 0
OpDecorate %vector_block Block
OpMemberDecorate %vector_block 0 Offset 0
OpDecorate %long_vector_block Block
OpMemberDecorate %long_vector_block 0 Offset 0
%void = OpTypeVoid
%fn = OpTypeFunction %void
%bool = OpTypeBool
%u32 = OpTypeInt 32 0
%s32 = OpTypeInt 32 1
%f32 = OpTypeFloat 32
%false = OpConstantFalse %bool
%true = OpConstantTrue %bool
%u0 = OpConstant %u32 0
%u1 = OpConstant %u32 1
%u2 = OpConstant %u32 2
%u3 = OpConstant %u32 3
%u4 = OpConstant %u32 4
%u8 = OpConstant %u32 8
%u16 = OpConstant %u32 16
%s4 = OpConstant %s32 4
%v4 = OpTypeVector %f32 4
%v_m = OpTypeVectorIdEXT %f32 %u4
%v_k = OpTypeVectorIdEXT %f32 %u8
%v_n = OpTypeVectorIdEXT %f32 %u3
%mat_a = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %u8 %u0
%mat_acc = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %u3 %u2
%array = OpTypeRuntimeArray %f32
%vector_array = OpTypeRuntimeArray %v4
%long_vector_array = OpTypeRuntimeArray %v_m
%block = OpTypeStruct %array
%vector_block = OpTypeStruct %vector_array
%long_vector_block = OpTypeStruct %long_vector_array
%ptr_block = OpTypePointer StorageBuffer %block
%ptr_vector_block = OpTypePointer StorageBuffer %vector_block
%ptr_long_vector_block = OpTypePointer StorageBuffer %long_vector_block
%ptr_f32 = OpTypePointer StorageBuffer %f32
%ptr_v4 = OpTypePointer StorageBuffer %v4
%ptr_long_vector = OpTypePointer StorageBuffer %v_m
%ptr_function_mat = OpTypePointer Function %mat_a
%uptr = OpTypeUntypedPointerKHR StorageBuffer
%buffer = OpVariable %ptr_block StorageBuffer
%vector_buffer = OpVariable %ptr_vector_block StorageBuffer
%long_vector_buffer = OpVariable %ptr_long_vector_block StorageBuffer
%ubuffer = OpUntypedVariableKHR %uptr StorageBuffer %block
%main = OpFunction %void None %fn
%entry = OpLabel
%function_mat = OpVariable %ptr_function_mat Function
%ptr = OpAccessChain %ptr_f32 %buffer %u0 %u0
%vector_ptr = OpAccessChain %ptr_v4 %vector_buffer %u0 %u0
%long_vector_ptr = OpAccessChain %ptr_long_vector %long_vector_buffer %u0 %u0
%up = OpUntypedAccessChainKHR %uptr %block %ubuffer %u0 %u0
%stride = OpIAdd %u32 %u4 %u4
%signed_stride = OpIAdd %s32 %s4 %s4
%b = OpUndef %v_n
%input = OpUndef %v_k
%bias = OpUndef %v_m
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %true %stride
%vector_matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %vector_ptr %u2 %true %stride
%long_vector_matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %long_vector_ptr %u2 %true %stride
%signed_long_vector_matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %long_vector_ptr %u2 %true %signed_stride
OpStore %function_mat %matrix
%stored_matrix = OpLoad %mat_a %function_mat
%matrix_copy = OpCopyObject %mat_a %stored_matrix
%matrix_select = OpSelect %mat_a %true %matrix %matrix_copy
%result = OpCooperativeVectorMatrixMulEXT %v_m %matrix_select %input %u1
%result2 = OpCooperativeVectorMatrixMulAddEXT %v_m %vector_matrix %input %u1 %bias
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %result %b
%outer2 = OpCooperativeVectorOuterProductEXT %mat_acc %result2 %b
OpCooperativeVectorMatrixAccumulateEXT %ptr %outer %u0 %stride
OpCooperativeVectorMatrixAccumulateEXT %up %outer2 %u3
OpReturn
OpFunctionEnd
)";

std::vector<uint32_t> AssembleAndValidate() {
  SpirvTools tools(SPV_ENV_UNIVERSAL_1_6);
  std::vector<uint32_t> binary;
  EXPECT_TRUE(tools.Assemble(kCooperativeVectorModule, &binary));
  EXPECT_TRUE(tools.Validate(binary.data(), binary.size()));
  return binary;
}

TEST(CooperativeVectorEXTOpt, PerformancePassesPreserveValidModule) {
  const auto binary = AssembleAndValidate();
  Optimizer optimizer(SPV_ENV_UNIVERSAL_1_6);
  optimizer.RegisterPerformancePasses();

  std::vector<uint32_t> optimized;
  ASSERT_TRUE(optimizer.Run(binary.data(), binary.size(), &optimized));

  SpirvTools tools(SPV_ENV_UNIVERSAL_1_6);
  ASSERT_TRUE(tools.Validate(optimized.data(), optimized.size()));
  std::string disassembly;
  ASSERT_TRUE(
      tools.Disassemble(optimized.data(), optimized.size(), &disassembly));
  EXPECT_THAT(disassembly, HasSubstr("OpTypeCooperativeVectorMatrixEXT"));
  EXPECT_THAT(disassembly, HasSubstr("OpCooperativeVectorMatrixLoadEXT"));
  EXPECT_THAT(disassembly, HasSubstr("OpCooperativeVectorMatrixMulEXT"));
  EXPECT_THAT(disassembly, HasSubstr("OpCooperativeVectorMatrixMulAddEXT"));
  EXPECT_THAT(disassembly, HasSubstr("OpCooperativeVectorOuterProductEXT"));
  EXPECT_THAT(disassembly, HasSubstr("OpCooperativeVectorMatrixAccumulateEXT"));
}

TEST(CooperativeVectorEXTOpt, ConvertToUntypedPreservesExtensionSemantics) {
  const auto binary = AssembleAndValidate();
  Optimizer optimizer(SPV_ENV_UNIVERSAL_1_6);
  optimizer.RegisterPass(CreateConvertToUntypedPass());

  std::vector<uint32_t> optimized;
  ASSERT_TRUE(optimizer.Run(binary.data(), binary.size(), &optimized));

  SpirvTools tools(SPV_ENV_UNIVERSAL_1_6);
  ASSERT_TRUE(tools.Validate(optimized.data(), optimized.size()));
  std::string disassembly;
  ASSERT_TRUE(tools.Disassemble(optimized.data(), optimized.size(),
                                &disassembly,
                                SPV_BINARY_TO_TEXT_OPTION_FRIENDLY_NAMES));
  EXPECT_THAT(disassembly, HasSubstr("OpTypeUntypedPointerKHR StorageBuffer"));
  EXPECT_THAT(disassembly, Not(HasSubstr("OpTypePointer StorageBuffer")));
  EXPECT_THAT(disassembly, HasSubstr("OpIMul %uint %stride %four"));
  EXPECT_THAT(disassembly, HasSubstr("OpIMul %uint %stride %vector_bytes"));
  EXPECT_THAT(disassembly, HasSubstr("OpIMul %uint %four %four"));
  EXPECT_THAT(disassembly, HasSubstr("OpIMul %int %four %four"));
  EXPECT_THAT(disassembly, HasSubstr("OpIMul %int %signed_stride"));
  EXPECT_THAT(disassembly, HasSubstr("OpCooperativeVectorMatrixMulAddEXT"));
}

TEST(CooperativeVectorEXTOpt, CodeMotionSafetyReflectsMemoryAccesses) {
  IRContext context(SPV_ENV_UNIVERSAL_1_6, nullptr);
  EXPECT_FALSE(Instruction(&context, spv::Op::OpCooperativeVectorMatrixLoadEXT)
                   .IsOpcodeCodeMotionSafe());
  EXPECT_TRUE(Instruction(&context, spv::Op::OpCooperativeVectorMatrixMulAddEXT)
                  .IsOpcodeCodeMotionSafe());
  EXPECT_TRUE(Instruction(&context, spv::Op::OpCooperativeVectorMatrixMulEXT)
                  .IsOpcodeCodeMotionSafe());
  EXPECT_TRUE(Instruction(&context, spv::Op::OpCooperativeVectorOuterProductEXT)
                  .IsOpcodeCodeMotionSafe());
}

TEST(CooperativeVectorEXTOpt, OperandOnlyOperationsAreCombinators) {
  auto context =
      BuildModule(SPV_ENV_UNIVERSAL_1_6, nullptr, kCooperativeVectorModule);
  ASSERT_NE(context, nullptr);

  bool saw_load = false;
  bool saw_mul = false;
  bool saw_mul_add = false;
  bool saw_outer_product = false;
  context->module()->ForEachInst([&](Instruction* inst) {
    switch (inst->opcode()) {
      case spv::Op::OpCooperativeVectorMatrixLoadEXT:
        saw_load = true;
        EXPECT_FALSE(context->IsCombinatorInstruction(inst));
        break;
      case spv::Op::OpCooperativeVectorMatrixMulEXT:
        saw_mul = true;
        EXPECT_TRUE(context->IsCombinatorInstruction(inst));
        break;
      case spv::Op::OpCooperativeVectorMatrixMulAddEXT:
        saw_mul_add = true;
        EXPECT_TRUE(context->IsCombinatorInstruction(inst));
        break;
      case spv::Op::OpCooperativeVectorOuterProductEXT:
        saw_outer_product = true;
        EXPECT_TRUE(context->IsCombinatorInstruction(inst));
        break;
      default:
        break;
    }
  });
  EXPECT_TRUE(saw_load);
  EXPECT_TRUE(saw_mul);
  EXPECT_TRUE(saw_mul_add);
  EXPECT_TRUE(saw_outer_product);
}

}  // namespace
}  // namespace opt
}  // namespace spvtools
