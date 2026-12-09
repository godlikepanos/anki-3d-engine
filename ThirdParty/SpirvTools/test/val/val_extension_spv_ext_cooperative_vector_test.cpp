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

// Validation tests for SPV_EXT_cooperative_vector.

#include <sstream>
#include <string>

#include "gmock/gmock.h"
#include "test/val/val_fixtures.h"

namespace spvtools {
namespace val {
namespace {

using ::testing::HasSubstr;

using ValidateCooperativeVectorEXT = spvtest::ValidateBase<bool>;

std::string GenerateModule(const std::string& body,
                           const std::string& extra_types = "",
                           const std::string& extra_globals = "",
                           const std::string& extra_interfaces = "") {
  std::ostringstream ss;
  ss << R"(
OpCapability Shader
OpCapability LongVectorEXT
OpCapability Float16
OpCapability UntypedPointersKHR
OpCapability VulkanMemoryModel
OpCapability CooperativeVectorEXT
OpCapability CooperativeVectorTrainingEXT
OpExtension "SPV_EXT_long_vector"
OpExtension "SPV_KHR_untyped_pointers"
OpExtension "SPV_KHR_vulkan_memory_model"
OpExtension "SPV_EXT_cooperative_vector"
OpMemoryModel Logical Vulkan
)";
  ss << "OpEntryPoint GLCompute %main \"main\" %buffer %ubuffer %vector_buffer "
        "%private_buffer %private_mat %workgroup_buffer"
     << extra_interfaces;
  ss << R"(
OpExecutionMode %main LocalSize 1 1 1
OpDecorate %array ArrayStride 4
OpDecorate %block Block
OpMemberDecorate %block 0 Offset 0
OpDecorate %buffer DescriptorSet 0
OpDecorate %buffer Binding 0
OpDecorate %ubuffer DescriptorSet 0
OpDecorate %ubuffer Binding 1
OpDecorate %vector_array ArrayStride 16
OpDecorate %vector_block Block
OpMemberDecorate %vector_block 0 Offset 0
OpDecorate %vector_buffer DescriptorSet 0
OpDecorate %vector_buffer Binding 2
%void = OpTypeVoid
%fn = OpTypeFunction %void
%bool = OpTypeBool
%u32 = OpTypeInt 32 0
%s32 = OpTypeInt 32 1
%f32 = OpTypeFloat 32
%false = OpConstantFalse %bool
%true = OpConstantTrue %bool
%fzero = OpConstant %f32 0
%u0 = OpConstant %u32 0
%u1 = OpConstant %u32 1
%u2 = OpConstant %u32 2
%u3 = OpConstant %u32 3
%u4 = OpConstant %u32 4
%u8 = OpConstant %u32 8
%u11 = OpConstant %u32 11
%packed_s8 = OpConstant %u32 1000491000
%float_e4m3 = OpConstant %u32 1000491002
%undef_u32 = OpUndef %u32
%v4 = OpTypeVector %f32 4
%v_m = OpTypeVectorIdEXT %f32 %u4
%v_k = OpTypeVectorIdEXT %f32 %u8
%v_n = OpTypeVectorIdEXT %f32 %u3
%v_m_u32 = OpTypeVectorIdEXT %u32 %u4
%v_k_u32 = OpTypeVectorIdEXT %u32 %u8
%v_n_u32 = OpTypeVectorIdEXT %u32 %u3
%v_u32_1 = OpTypeVectorIdEXT %u32 %u1
%v_u32_2 = OpTypeVectorIdEXT %u32 %u2
%v_bool_m = OpTypeVectorIdEXT %bool %u4
%v_bool_k = OpTypeVectorIdEXT %bool %u8
%v_bool_1 = OpTypeVectorIdEXT %bool %u1
%mat_a = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %u8 %u0
%mat_a4 = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %u4 %u0
%mat_packed = OpTypeCooperativeVectorMatrixEXT %packed_s8 %u4 %u8 %u0
%mat_acc = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %u3 %u2
)";
  ss << extra_types;
  ss << R"(
%array = OpTypeRuntimeArray %f32
%block = OpTypeStruct %array
%ptr_block = OpTypePointer StorageBuffer %block
%ptr_f32 = OpTypePointer StorageBuffer %f32
%uptr = OpTypeUntypedPointerKHR StorageBuffer
%vector_array = OpTypeRuntimeArray %v_m
%vector_block = OpTypeStruct %vector_array
%ptr_vector_block = OpTypePointer StorageBuffer %vector_block
%ptr_v_m = OpTypePointer StorageBuffer %v_m
%ptr_private_f32 = OpTypePointer Private %f32
%ptr_private_mat = OpTypePointer Private %mat_a
%workgroup_array = OpTypeArray %f32 %u8
%ptr_workgroup_array = OpTypePointer Workgroup %workgroup_array
%ptr_workgroup_f32 = OpTypePointer Workgroup %f32
%buffer = OpVariable %ptr_block StorageBuffer
%ubuffer = OpUntypedVariableKHR %uptr StorageBuffer %block
%vector_buffer = OpVariable %ptr_vector_block StorageBuffer
%private_buffer = OpVariable %ptr_private_f32 Private
%private_mat = OpVariable %ptr_private_mat Private
%workgroup_buffer = OpVariable %ptr_workgroup_array Workgroup
)";
  ss << extra_globals;
  ss << R"(
%main = OpFunction %void None %fn
%entry = OpLabel
%ptr = OpAccessChain %ptr_f32 %buffer %u0 %u0
%up = OpUntypedAccessChainKHR %uptr %block %ubuffer %u0 %u0
%vector_ptr = OpAccessChain %ptr_v_m %vector_buffer %u0 %u0
%workgroup_ptr = OpAccessChain %ptr_workgroup_f32 %workgroup_buffer %u0
%stride = OpIAdd %u32 %u4 %u4
%dynamic_bool = OpLogicalNot %bool %true
%a = OpUndef %v_m
%b = OpUndef %v_n
%input = OpUndef %v_k
%bias = OpUndef %v_m
%bias_u32 = OpUndef %v_m_u32
%a_u32 = OpUndef %v_m_u32
%b_u32 = OpUndef %v_n_u32
%input_u32 = OpUndef %v_k_u32
%packed_input_1 = OpUndef %v_u32_1
%packed_input_2 = OpUndef %v_u32_2
%condition_vector = OpUndef %v_bool_m
%condition_vector_1 = OpUndef %v_bool_1
%standard_input = OpUndef %v4
)";
  ss << body;
  ss << R"(
OpReturn
OpFunctionEnd
)";
  return ss.str();
}

template <typename T>
void CompileAndValidate(spvtest::ValidateBase<T>* test,
                        const std::string& assembly,
                        spv_result_t expected_result,
                        const char* expected_diagnostic = nullptr,
                        spv_target_env env = SPV_ENV_UNIVERSAL_1_6) {
  test->CompileSuccessfully(assembly, env);
  EXPECT_EQ(expected_result, test->ValidateInstructions(env));
  if (expected_diagnostic) {
    EXPECT_THAT(test->getDiagnosticString(), HasSubstr(expected_diagnostic));
  }
}

TEST_F(ValidateCooperativeVectorEXT, ValidTypedAndUntypedInstructions) {
  const std::string body = R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %true %stride
%matrix_untyped = OpCooperativeVectorMatrixLoadEXT %mat_a %up %u2 %false %stride
%matrix_vector_pointer = OpCooperativeVectorMatrixLoadEXT %mat_a %vector_ptr %u2 %false %stride
%matrix_standard = OpCooperativeVectorMatrixLoadEXT %mat_a4 %ptr %u2 %false %stride
%copy = OpCopyObject %mat_a %matrix
%selected = OpSelect %mat_a %true %matrix %copy
%result = OpCooperativeVectorMatrixMulEXT %v_m %selected %input %u1
%standard_result = OpCooperativeVectorMatrixMulEXT %v4 %matrix_standard %standard_input %u1
%packed_result = OpCooperativeVectorMatrixMulEXT %v_m %matrix %packed_input_2 %packed_s8
%signed_result = OpCooperativeVectorMatrixMulEXT %v_m_u32 %matrix %input_u32 %u9 MatrixBSignedComponentsKHR|MatrixResultSignedComponentsKHR
%result2 = OpCooperativeVectorMatrixMulAddEXT %v_m %matrix %input %u1 %bias
%bias_f16 = OpUndef %v_m_f16
%result3 = OpCooperativeVectorMatrixMulAddEXT %v_m %matrix %input %u1 %bias_f16
%result4 = OpCooperativeVectorMatrixMulAddEXT %v_m %matrix %input %u1 %bias_u32 MatrixCSignedComponentsKHR
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a %b
OpCooperativeVectorMatrixAccumulateEXT %ptr %outer %u0 %stride
OpCooperativeVectorMatrixAccumulateEXT %up %outer %u3
OpCooperativeVectorMatrixAccumulateEXT %vector_ptr %outer %u3
OpCooperativeVectorMatrixAccumulateEXT %workgroup_ptr %outer %u3
)";
  // Component interpretation UnsignedInt32EXT.
  const std::string extra_types = R"(
%u9 = OpConstant %u32 9
%f16 = OpTypeFloat 16
%v_m_f16 = OpTypeVectorIdEXT %f16 %u4
)";
  CompileAndValidate(this, GenerateModule(body, extra_types), SPV_SUCCESS);
}

TEST_F(ValidateCooperativeVectorEXT, DoesNotRequireVulkanMemoryModel) {
  const std::string assembly = R"(
OpCapability Shader
OpCapability Linkage
OpCapability LongVectorEXT
OpCapability CooperativeVectorEXT
OpExtension "SPV_EXT_long_vector"
OpExtension "SPV_EXT_cooperative_vector"
OpMemoryModel Logical GLSL450
%void = OpTypeVoid
)";
  CompileAndValidate(this, assembly, SPV_SUCCESS);
}

TEST_F(ValidateCooperativeVectorEXT, TrainingCapabilityImpliesBaseCapability) {
  const std::string assembly = R"(
OpCapability Shader
OpCapability Linkage
OpCapability LongVectorEXT
OpCapability CooperativeVectorTrainingEXT
OpExtension "SPV_EXT_long_vector"
OpExtension "SPV_EXT_cooperative_vector"
OpMemoryModel Logical GLSL450
%u32 = OpTypeInt 32 0
%zero = OpConstant %u32 0
%one = OpConstant %u32 1
%two = OpConstant %u32 2
%type_a = OpTypeCooperativeVectorMatrixEXT %one %one %one %zero
%type = OpTypeCooperativeVectorMatrixEXT %one %one %one %two
)";
  CompileAndValidate(this, assembly, SPV_SUCCESS);
}

TEST_F(ValidateCooperativeVectorEXT,
       AccumulatorTypeRequiresTrainingCapability) {
  const std::string assembly = R"(
OpCapability Shader
OpCapability Linkage
OpCapability LongVectorEXT
OpCapability VulkanMemoryModel
OpCapability CooperativeVectorEXT
OpExtension "SPV_EXT_long_vector"
OpExtension "SPV_KHR_vulkan_memory_model"
OpExtension "SPV_EXT_cooperative_vector"
OpMemoryModel Logical Vulkan
%u32 = OpTypeInt 32 0
%one = OpConstant %u32 1
%two = OpConstant %u32 2
%type = OpTypeCooperativeVectorMatrixEXT %one %one %one %two
)";
  CompileAndValidate(this, assembly, SPV_ERROR_INVALID_CAPABILITY,
                     "requires the CooperativeVectorTrainingEXT capability");
}

TEST_F(ValidateCooperativeVectorEXT, FunctionParametersAndReturnsAllowed) {
  const std::string extra_types = "%matrix_fn = OpTypeFunction %mat_a %mat_a\n";
  const std::string extra_functions = R"(
%identity = OpFunction %mat_a None %matrix_fn
%parameter = OpFunctionParameter %mat_a
%identity_label = OpLabel
OpReturnValue %parameter
OpFunctionEnd
)";
  const std::string body = R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%returned = OpFunctionCall %mat_a %identity %matrix
%result = OpCooperativeVectorMatrixMulEXT %v_m %returned %input %u1
)";
  CompileAndValidate(this, GenerateModule(body, extra_types, extra_functions),
                     SPV_SUCCESS);
}

TEST_F(ValidateCooperativeVectorEXT, PhiAllowed) {
  const std::string body = R"(
OpSelectionMerge %merge None
OpBranchConditional %true %then %else
%then = OpLabel
%then_matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
OpBranch %merge
%else = OpLabel
%else_matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %up %u2 %false %stride
OpBranch %merge
%merge = OpLabel
%matrix = OpPhi %mat_a %then_matrix %then %else_matrix %else
%result = OpCooperativeVectorMatrixMulEXT %v_m %matrix %input %u1
)";
  CompileAndValidate(this, GenerateModule(body), SPV_SUCCESS);
}

TEST_F(ValidateCooperativeVectorEXT,
       SpecConstantInputInterpretationDoesNotAssumeNonPacked) {
  const std::string extra_types =
      "%spec_interpretation = OpSpecConstant %u32 1000491000\n";
  const std::string body = R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%result = OpCooperativeVectorMatrixMulEXT %v_m %matrix %packed_input_2 %spec_interpretation
)";
  CompileAndValidate(this, GenerateModule(body, extra_types), SPV_SUCCESS);
}

TEST_F(ValidateCooperativeVectorEXT, SpecializationConstantDimensions) {
  const std::string extra_types = R"(
%spec_m = OpSpecConstant %u32 4
%spec_k = OpSpecConstant %u32 8
%spec_mat = OpTypeCooperativeVectorMatrixEXT %u1 %spec_m %spec_k %u0
%spec_result_type = OpTypeVectorIdEXT %f32 %spec_m
%spec_input_type = OpTypeVectorIdEXT %f32 %spec_k
)";
  const std::string body = R"(
%spec_input = OpUndef %spec_input_type
%spec_matrix = OpCooperativeVectorMatrixLoadEXT %spec_mat %ptr %u2 %false %stride
%spec_result = OpCooperativeVectorMatrixMulEXT %spec_result_type %spec_matrix %spec_input %u1
)";
  CompileAndValidate(this, GenerateModule(body, extra_types), SPV_SUCCESS);
}

TEST_F(ValidateCooperativeVectorEXT, PhysicalStorageBufferPointer) {
  const std::string assembly = R"(
OpCapability Shader
OpCapability LongVectorEXT
OpCapability Int64
OpCapability VulkanMemoryModel
OpCapability PhysicalStorageBufferAddresses
OpCapability CooperativeVectorEXT
OpExtension "SPV_EXT_long_vector"
OpExtension "SPV_KHR_vulkan_memory_model"
OpExtension "SPV_KHR_physical_storage_buffer"
OpExtension "SPV_EXT_cooperative_vector"
OpMemoryModel PhysicalStorageBuffer64 Vulkan
OpEntryPoint GLCompute %main "main"
OpExecutionMode %main LocalSize 1 1 1
OpDecorate %array ArrayStride 4
%void = OpTypeVoid
%fn = OpTypeFunction %void
%bool = OpTypeBool
%u32 = OpTypeInt 32 0
%u64 = OpTypeInt 64 0
%f32 = OpTypeFloat 32
%false = OpConstantFalse %bool
%u0 = OpConstant %u32 0
%u1 = OpConstant %u32 1
%u2 = OpConstant %u32 2
%u4 = OpConstant %u32 4
%address = OpConstant %u64 0
%v4 = OpTypeVector %f32 4
%matrix_type = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %u4 %u0
%array = OpTypeArray %f32 %u4
%array_pointer = OpTypePointer PhysicalStorageBuffer %array
%element_pointer = OpTypePointer PhysicalStorageBuffer %f32
%main = OpFunction %void None %fn
%entry = OpLabel
%base = OpConvertUToPtr %array_pointer %address
%pointer = OpAccessChain %element_pointer %base %u0
%matrix = OpCooperativeVectorMatrixLoadEXT %matrix_type %pointer %u2 %false %u4
%input = OpUndef %v4
%result = OpCooperativeVectorMatrixMulEXT %v4 %matrix %input %u1
OpReturn
OpFunctionEnd
)";
  CompileAndValidate(this, assembly, SPV_SUCCESS);
}

TEST_F(ValidateCooperativeVectorEXT, CrossWorkgroupPointer) {
  const std::string extra_types = R"(
%cross_array = OpTypeArray %f32 %u8
%cross_array_pointer = OpTypePointer CrossWorkgroup %cross_array
%cross_element_pointer = OpTypePointer CrossWorkgroup %f32
)";
  const std::string extra_globals =
      "%cross_buffer = OpVariable %cross_array_pointer CrossWorkgroup\n";
  const std::string body = R"(
%cross_pointer = OpAccessChain %cross_element_pointer %cross_buffer %u0
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %cross_pointer %u2 %false %stride
%result = OpCooperativeVectorMatrixMulEXT %v_m %matrix %input %u1
)";
  CompileAndValidate(
      this, GenerateModule(body, extra_types, extra_globals, " %cross_buffer"),
      SPV_SUCCESS);
}

TEST_F(ValidateCooperativeVectorEXT, UndefinedAndContainedValuesAllowed) {
  const std::string extra_types =
      "%matrix_struct_value = OpTypeStruct %mat_a\n";
  const std::string body = R"(
%undefined_matrix = OpUndef %mat_a
%container = OpCompositeConstruct %matrix_struct_value %undefined_matrix
%extracted_matrix = OpCompositeExtract %mat_a %container 0
%result = OpCooperativeVectorMatrixMulEXT %v_m %extracted_matrix %input %u1
)";
  CompileAndValidate(this, GenerateModule(body, extra_types), SPV_SUCCESS);
}

TEST_F(ValidateCooperativeVectorEXT,
       VulkanFloat8MatrixLoadRequiresOptimalLayout) {
  const std::string extra_types =
      "%mat_fp8 = OpTypeCooperativeVectorMatrixEXT %float_e4m3 %u4 %u8 "
      "%u0\n";
  const std::string body = R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_fp8 %ptr %u0 %false %u4
)";
  CompileAndValidate(this, GenerateModule(body, extra_types),
                     SPV_ERROR_INVALID_ID, "requires InferencingOptimalEXT",
                     SPV_ENV_VULKAN_1_4);
}

TEST_F(ValidateCooperativeVectorEXT, VulkanOuterProductInputsMustBeFloat16) {
  const std::string body =
      "%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a %b\n";
  CompileAndValidate(this, GenerateModule(body), SPV_ERROR_INVALID_ID,
                     "must have 16-bit floating-point component types",
                     SPV_ENV_VULKAN_1_4);
}

TEST_F(ValidateCooperativeVectorEXT,
       VulkanAccumulatorTypeMustBeFloat16OrFloat32) {
  const std::string extra_types = R"(
%u5 = OpConstant %u32 5
%mat_acc_s32 = OpTypeCooperativeVectorMatrixEXT %u5 %u4 %u3 %u2
)";
  CompileAndValidate(this, GenerateModule("", extra_types),
                     SPV_ERROR_INVALID_ID, "must be Float16EXT or Float32EXT",
                     SPV_ENV_VULKAN_1_4);
}

TEST_F(ValidateCooperativeVectorEXT,
       VulkanMatrixAccumulateRequiresTrainingOptimalLayout) {
  const std::string extra_types = R"(
%f16 = OpTypeFloat 16
%v_m_f16 = OpTypeVectorIdEXT %f16 %u4
%v_n_f16 = OpTypeVectorIdEXT %f16 %u3
)";
  const std::string body = R"(
%a_f16 = OpUndef %v_m_f16
%b_f16 = OpUndef %v_n_f16
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a_f16 %b_f16
OpCooperativeVectorMatrixAccumulateEXT %ptr %outer %u0 %u4
)";
  CompileAndValidate(
      this, GenerateModule(body, extra_types), SPV_ERROR_INVALID_ID,
      "Memory Layout must be TrainingOptimalEXT", SPV_ENV_VULKAN_1_4);
}

TEST_F(ValidateCooperativeVectorEXT,
       VulkanMatrixAccumulateStorageClassRestriction) {
  const std::string extra_types = R"(
%f16 = OpTypeFloat 16
%v_m_f16 = OpTypeVectorIdEXT %f16 %u4
%v_n_f16 = OpTypeVectorIdEXT %f16 %u3
)";
  const std::string body = R"(
%a_f16 = OpUndef %v_m_f16
%b_f16 = OpUndef %v_n_f16
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a_f16 %b_f16
OpCooperativeVectorMatrixAccumulateEXT %workgroup_ptr %outer %u3
)";
  CompileAndValidate(
      this, GenerateModule(body, extra_types), SPV_ERROR_INVALID_ID,
      "Pointer storage class must be StorageBuffer", SPV_ENV_VULKAN_1_4);
}

TEST_F(ValidateCooperativeVectorEXT, VulkanTrainingInstructionsValid) {
  const std::string extra_types = R"(
%f16 = OpTypeFloat 16
%v_m_f16 = OpTypeVectorIdEXT %f16 %u4
%v_n_f16 = OpTypeVectorIdEXT %f16 %u3
)";
  const std::string body = R"(
%a_f16 = OpUndef %v_m_f16
%b_f16 = OpUndef %v_n_f16
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a_f16 %b_f16
OpCooperativeVectorMatrixAccumulateEXT %ptr %outer %u3
)";
  CompileAndValidate(this, GenerateModule(body, extra_types), SPV_SUCCESS,
                     nullptr, SPV_ENV_VULKAN_1_4);
}

struct ValidationCase {
  const char* name;
  const char* body;
  const char* extra_types;
  const char* diagnostic;
};

using ValidateCooperativeVectorEXTCase = spvtest::ValidateBase<ValidationCase>;

TEST_P(ValidateCooperativeVectorEXTCase, Invalid) {
  const auto& c = GetParam();
  CompileAndValidate(this, GenerateModule(c.body, c.extra_types),
                     SPV_ERROR_INVALID_ID, c.diagnostic);
}

INSTANTIATE_TEST_SUITE_P(
    Type, ValidateCooperativeVectorEXTCase,
    ::testing::Values(
        ValidationCase{
            "ComponentTypeNotConstant", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %undef_u32 %u4 %u8 %u0\n",
            "Component Type"},
        ValidationCase{
            "ComponentTypeWrongType", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %fzero %u4 %u8 %u0\n",
            "Component Type"},
        ValidationCase{
            "ComponentTypeInvalid", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %u11 %u4 %u8 %u0\n",
            "does not correspond"},
        ValidationCase{
            "RowsZero", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %u1 %u0 %u8 %u0\n",
            "Rows"},
        ValidationCase{
            "RowsNotConstant", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %u1 %undef_u32 %u8 %u0\n",
            "Rows"},
        ValidationCase{
            "RowsWrongType", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %u1 %fzero %u8 %u0\n",
            "Rows"},
        ValidationCase{
            "ColumnsZero", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %u0 %u0\n",
            "Columns"},
        ValidationCase{
            "ColumnsWrongType", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %fzero %u0\n",
            "Columns"},
        ValidationCase{
            "ColumnsNotConstant", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %undef_u32 %u0\n",
            "Columns"},
        ValidationCase{
            "UseNotConstant", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %u8 %undef_u32\n",
            "Use"},
        ValidationCase{
            "UseWrongType", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %u8 %fzero\n",
            "Use"},
        ValidationCase{
            "UseInvalid", "",
            "%bad = OpTypeCooperativeVectorMatrixEXT %u1 %u4 %u8 %u1\n",
            "must be MatrixAKHR or MatrixAccumulatorKHR"}));

INSTANTIATE_TEST_SUITE_P(
    MatrixLoad, ValidateCooperativeVectorEXTCase,
    ::testing::Values(
        ValidationCase{"ResultType",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %v_m %ptr %u2 "
                       "%false %stride\n",
                       "", "Result Type"},
        ValidationCase{"ResultUse", R"(
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a %b
%bad = OpCooperativeVectorMatrixLoadEXT %mat_acc %ptr %u2 %false %stride
)",
                       "", "must have Use MatrixAKHR"},
        ValidationCase{"PointerType",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a %u0 %u2 "
                       "%false %stride\n",
                       "", "is not a logical pointer"},
        ValidationCase{"PointerPointee",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a %buffer "
                       "%u2 %false %stride\n",
                       "", "must point to a scalar or vector type"},
        ValidationCase{"PointerStorage",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a "
                       "%private_buffer %u2 %false %stride\n",
                       "", "storage class must be"},
        ValidationCase{"WorkgroupPointerStorage",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a "
                       "%workgroup_ptr %u2 %false %stride\n",
                       "", "storage class must be"},
        ValidationCase{"LayoutNotConstant",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr "
                       "%undef_u32 %false %stride\n",
                       "", "Memory Layout"},
        ValidationCase{"LayoutInvalid",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr "
                       "%u4 %false %stride\n",
                       "", "must be RowMajorEXT"},
        ValidationCase{"LayoutWrongType",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr "
                       "%fzero %false %stride\n",
                       "", "Memory Layout"},
        ValidationCase{"TransposeType",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr "
                       "%u2 %u0 %stride\n",
                       "", "Transpose"},
        ValidationCase{"TransposeNotConstant",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr "
                       "%u2 %dynamic_bool %stride\n",
                       "", "Transpose"},
        ValidationCase{"TransposeRowMajor",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr "
                       "%u0 %true %stride\n",
                       "", "Transpose must be false"},
        ValidationCase{"StrideType",
                       "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr "
                       "%u2 %false %true\n",
                       "", "Matrix Stride"}));

INSTANTIATE_TEST_SUITE_P(
    MatrixMul, ValidateCooperativeVectorEXTCase,
    ::testing::Values(
        ValidationCase{"ResultType", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %f32 %matrix %input %u1
)",
                       "", "Result type"},
        ValidationCase{"ResultComponent", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %v_bool_m %matrix %input %u1
)",
                       "", "Result component type"},
        ValidationCase{"ResultDimension", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %v_n %matrix %input %u1
)",
                       "", "Result component count"},
        ValidationCase{
            "MatrixType",
            "%bad = OpCooperativeVectorMatrixMulEXT %v_m %a %input %u1\n", "",
            "Matrix"},
        ValidationCase{"MatrixUse", R"(
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a %b
%bad = OpCooperativeVectorMatrixMulEXT %v_m %outer %input %u1
)",
                       "", "must have Use MatrixAKHR"},
        ValidationCase{"InputType", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %v_m %matrix %fzero %u1
)",
                       "", "Input type"},
        ValidationCase{"InputComponent", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bool_input = OpUndef %v_bool_k
%bad = OpCooperativeVectorMatrixMulEXT %v_m %matrix %bool_input %u1
)",
                       "", "Input component type"},
        ValidationCase{"InputDimension", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %v_m %matrix %a %u1
)",
                       "", "Input component count"},
        ValidationCase{"InterpretationNotConstant", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %v_m %matrix %input %undef_u32
)",
                       "", "Input Interpretation"},
        ValidationCase{"InterpretationInvalid", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %v_m %matrix %input %u11
)",
                       "", "does not correspond"},
        ValidationCase{"PackedInputType", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %v_m %matrix %input %packed_s8
)",
                       "", "32-bit unsigned integer component type"},
        ValidationCase{"PackedInputSize", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %v_m %matrix %packed_input_1 %packed_s8
)",
                       "", "not enough to hold"},
        ValidationCase{"OperandsInvalidBit", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %v_m %matrix %input %u1 MatrixCSignedComponentsKHR
)",
                       "", "may contain only"},
        ValidationCase{"InputSignednessOnFloat", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %v_m %matrix %input %u1 MatrixBSignedComponentsKHR
)",
                       "", "requires Input to have an integer"},
        ValidationCase{"ResultSignednessOnFloat", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulEXT %v_m %matrix %input %u1 MatrixResultSignedComponentsKHR
)",
                       "", "requires Result Type to have an integer"}));

INSTANTIATE_TEST_SUITE_P(
    MatrixMulAdd, ValidateCooperativeVectorEXTCase,
    ::testing::Values(ValidationCase{"BiasType", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulAddEXT %v_m %matrix %input %u1 %fzero
)",
                                     "", "Bias type"},
                      ValidationCase{"BiasComponent", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulAddEXT %v_m %matrix %input %u1 %condition_vector
)",
                                     "", "Bias component type"},
                      ValidationCase{"BiasDimension", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulAddEXT %v_m %matrix %input %u1 %b
)",
                                     "", "Bias component count"},
                      ValidationCase{"BiasSignednessOnFloat", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulAddEXT %v_m %matrix %input %u1 %bias MatrixCSignedComponentsKHR
)",
                                     "", "requires Bias to have an integer"},
                      ValidationCase{"OperandsInvalidBit", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpCooperativeVectorMatrixMulAddEXT %v_m %matrix %input %u1 %bias MatrixASignedComponentsKHR
)",
                                     "", "may contain only"}));

INSTANTIATE_TEST_SUITE_P(
    OuterProduct, ValidateCooperativeVectorEXTCase,
    ::testing::Values(
        ValidationCase{"ResultType",
                       "%bad = OpCooperativeVectorOuterProductEXT %v_m %a %b\n",
                       "", "Result Type"},
        ValidationCase{
            "ResultUse",
            "%bad = OpCooperativeVectorOuterProductEXT %mat_a %a %b\n", "",
            "must have Use MatrixAccumulatorKHR"},
        ValidationCase{
            "AType",
            "%bad = OpCooperativeVectorOuterProductEXT %mat_acc %fzero %b\n",
            "", "A type"},
        ValidationCase{
            "ComponentTypes",
            "%bad = OpCooperativeVectorOuterProductEXT %mat_acc %a %b_u32\n",
            "", "same numerical component type"},
        ValidationCase{
            "ADimension",
            "%bad = OpCooperativeVectorOuterProductEXT %mat_acc %input %b\n",
            "", "A component count"},
        ValidationCase{
            "BDimension",
            "%bad = OpCooperativeVectorOuterProductEXT %mat_acc %a %input\n",
            "", "B component count"}));

INSTANTIATE_TEST_SUITE_P(
    MatrixAccumulate, ValidateCooperativeVectorEXTCase,
    ::testing::Values(
        ValidationCase{"PointerPointee", R"(
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a %b
OpCooperativeVectorMatrixAccumulateEXT %buffer %outer %u3
)",
                       "", "must point to a scalar or vector type"},
        ValidationCase{"PointerStorage", R"(
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a %b
OpCooperativeVectorMatrixAccumulateEXT %private_buffer %outer %u3
)",
                       "", "storage class must be"},
        ValidationCase{
            "AccumulatorType",
            "%bad = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false "
            "%stride\nOpCooperativeVectorMatrixAccumulateEXT %ptr %a %u3\n",
            "", "Accumulator"},
        ValidationCase{"AccumulatorUse", R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
OpCooperativeVectorMatrixAccumulateEXT %ptr %matrix %u3
)",
                       "", "must have Use MatrixAccumulatorKHR"},
        ValidationCase{"LayoutInvalid", R"(
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a %b
OpCooperativeVectorMatrixAccumulateEXT %ptr %outer %u11
)",
                       "", "must be RowMajorEXT"},
        ValidationCase{"LayoutNotConstant", R"(
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a %b
OpCooperativeVectorMatrixAccumulateEXT %ptr %outer %undef_u32
)",
                       "", "Memory Layout"},
        ValidationCase{"StrideRequired", R"(
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a %b
OpCooperativeVectorMatrixAccumulateEXT %ptr %outer %u0
)",
                       "", "Matrix Stride must be present"},
        ValidationCase{"StrideType", R"(
%outer = OpCooperativeVectorOuterProductEXT %mat_acc %a %b
OpCooperativeVectorMatrixAccumulateEXT %ptr %outer %u0 %true
)",
                       "", "Matrix Stride"}));

TEST_F(ValidateCooperativeVectorEXT, SelectConditionMustBeScalar) {
  const std::string body = R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
%bad = OpSelect %mat_a %condition_vector_1 %matrix %matrix
)";
  CompileAndValidate(this, GenerateModule(body), SPV_ERROR_INVALID_DATA,
                     "condition");
}

TEST_F(ValidateCooperativeVectorEXT, AllocationPrivateAllowed) {
  const std::string body = R"(
%matrix = OpCooperativeVectorMatrixLoadEXT %mat_a %ptr %u2 %false %stride
OpStore %private_mat %matrix
%stored_matrix = OpLoad %mat_a %private_mat
%result = OpCooperativeVectorMatrixMulEXT %v_m %stored_matrix %input %u1
)";
  CompileAndValidate(this, GenerateModule(body), SPV_SUCCESS);
}

TEST_F(ValidateCooperativeVectorEXT, AllocationStorageBufferRejected) {
  const std::string extra_types =
      "%ptr_storage_mat = OpTypePointer StorageBuffer %mat_a\n";
  const std::string extra_globals =
      "%storage_mat = OpVariable %ptr_storage_mat StorageBuffer\n";
  CompileAndValidate(this, GenerateModule("", extra_types, extra_globals),
                     SPV_ERROR_INVALID_ID,
                     "can only be allocated in Function or Private");
}

TEST_F(ValidateCooperativeVectorEXT,
       AllocationOfContainingTypeStorageBufferRejected) {
  const std::string extra_types = R"(
%matrix_struct = OpTypeStruct %mat_a
%ptr_storage_matrix_struct = OpTypePointer StorageBuffer %matrix_struct
)";
  const std::string extra_globals =
      "%storage_matrix_struct = OpVariable %ptr_storage_matrix_struct "
      "StorageBuffer\n";
  CompileAndValidate(this, GenerateModule("", extra_types, extra_globals),
                     SPV_ERROR_INVALID_ID,
                     "can only be allocated in Function or Private");
}

TEST_F(ValidateCooperativeVectorEXT,
       AllocationWithUntypedPointerStorageBufferRejected) {
  const std::string extra_globals =
      "%untyped_storage_mat = OpUntypedVariableKHR %uptr StorageBuffer "
      "%mat_a\n";
  CompileAndValidate(this, GenerateModule("", "", extra_globals),
                     SPV_ERROR_INVALID_ID,
                     "can only be allocated in Function or Private");
}

}  // namespace
}  // namespace val
}  // namespace spvtools
