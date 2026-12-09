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

// Validates correctness of cooperative vector instructions.

#include <cstdint>

#include "source/opcode.h"
#include "source/spirv_target_env.h"
#include "source/val/instruction.h"
#include "source/val/validate.h"
#include "source/val/validation_state.h"

namespace spvtools {
namespace val {
namespace {

struct CooperativeVectorMatrixTypeInfoEXT {
  const Instruction* type = nullptr;
  uint32_t component_type_id = 0;
  uint32_t rows_id = 0;
  uint32_t columns_id = 0;
  uint32_t use_id = 0;
};

bool GetCooperativeVectorMatrixTypeInfoEXT(
    ValidationState_t& _, uint32_t type_id,
    CooperativeVectorMatrixTypeInfoEXT* info) {
  const auto* type = _.FindDef(type_id);
  if (!type || type->opcode() != spv::Op::OpTypeCooperativeVectorMatrixEXT) {
    return false;
  }
  info->type = type;
  info->component_type_id = type->GetOperandAs<uint32_t>(1);
  info->rows_id = type->GetOperandAs<uint32_t>(2);
  info->columns_id = type->GetOperandAs<uint32_t>(3);
  info->use_id = type->GetOperandAs<uint32_t>(4);
  return true;
}

bool IsValidCooperativeVectorComponentTypeEXT(uint64_t value) {
  return value <= static_cast<uint64_t>(spv::ComponentType::UnsignedInt64EXT) ||
         (value >=
              static_cast<uint64_t>(spv::ComponentType::SignedInt8PackedEXT) &&
          value <= static_cast<uint64_t>(spv::ComponentType::FloatE5M2EXT));
}

bool IsPackedCooperativeVectorComponentTypeEXT(uint64_t value) {
  return value ==
             static_cast<uint64_t>(spv::ComponentType::SignedInt8PackedEXT) ||
         value ==
             static_cast<uint64_t>(spv::ComponentType::UnsignedInt8PackedEXT);
}

spv_result_t ValidateCooperativeVectorConstantInt32EXT(ValidationState_t& _,
                                                       const Instruction* inst,
                                                       const char* opcode_name,
                                                       const char* operand_name,
                                                       uint32_t id) {
  const auto* value = _.FindDef(id);
  if (!value || !_.IsIntScalarType(value->type_id(), 32) ||
      !spvOpcodeIsConstant(value->opcode())) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " " << operand_name << " <id> " << _.getIdName(id)
           << " is not a 32-bit integer constant instruction.";
  }
  return SPV_SUCCESS;
}

spv_result_t ValidateCooperativeVectorComponentTypeEXT(
    ValidationState_t& _, const Instruction* inst, const char* opcode_name,
    const char* operand_name, uint32_t id, bool allow_packed, uint64_t* value,
    bool* value_known) {
  if (auto error = ValidateCooperativeVectorConstantInt32EXT(
          _, inst, opcode_name, operand_name, id)) {
    return error;
  }

  *value_known = _.EvalConstantValUint64(id, value);
  if (*value_known &&
      (!IsValidCooperativeVectorComponentTypeEXT(*value) ||
       (!allow_packed && IsPackedCooperativeVectorComponentTypeEXT(*value)))) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " " << operand_name << " <id> " << _.getIdName(id)
           << (allow_packed
                   ? " does not correspond to a Cooperative Vector Matrix "
                     "Component Type."
                   : " does not correspond to a non-packed Cooperative "
                     "Vector Matrix Component Type.");
  }
  return SPV_SUCCESS;
}

spv_result_t ValidateCooperativeVectorMatrixLayoutEXT(
    ValidationState_t& _, const Instruction* inst, const char* opcode_name,
    uint32_t id, uint64_t* value, bool* value_known) {
  if (auto error = ValidateCooperativeVectorConstantInt32EXT(
          _, inst, opcode_name, "Memory Layout", id)) {
    return error;
  }

  *value_known = _.EvalConstantValUint64(id, value);
  if (*value_known &&
      *value > static_cast<uint64_t>(
                   spv::CooperativeVectorMatrixLayout::TrainingOptimalEXT)) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " Memory Layout <id> " << _.getIdName(id)
           << " must be RowMajorEXT, ColumnMajorEXT, "
              "InferencingOptimalEXT, or TrainingOptimalEXT.";
  }
  return SPV_SUCCESS;
}

spv_result_t ValidateCooperativeVectorMatrixUseEXT(
    ValidationState_t& _, const Instruction* inst, const char* opcode_name,
    const char* operand_name, const CooperativeVectorMatrixTypeInfoEXT& info,
    spv::CooperativeMatrixUse expected_use) {
  uint64_t use = 0;
  if (_.EvalConstantValUint64(info.use_id, &use) &&
      use != static_cast<uint64_t>(expected_use)) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " " << operand_name << " type <id> "
           << _.getIdName(info.type->id()) << " must have Use "
           << (expected_use == spv::CooperativeMatrixUse::MatrixAKHR
                   ? "MatrixAKHR."
                   : "MatrixAccumulatorKHR.");
  }
  return SPV_SUCCESS;
}

bool GetCooperativeVectorComponentCountEXT(ValidationState_t& _,
                                           const Instruction* vector_type,
                                           uint64_t* count) {
  if (vector_type->opcode() == spv::Op::OpTypeVector) {
    *count = vector_type->GetOperandAs<uint32_t>(2);
    return true;
  }
  if (vector_type->opcode() == spv::Op::OpTypeVectorIdEXT) {
    return _.EvalConstantValUint64(vector_type->GetOperandAs<uint32_t>(2),
                                   count);
  }
  return false;
}

spv_result_t ValidateCooperativeVectorNumericalVectorEXT(
    ValidationState_t& _, const Instruction* inst, const char* opcode_name,
    const char* operand_name, uint32_t type_id, const Instruction** type,
    uint32_t* component_type_id) {
  *type = _.FindDef(type_id);
  if (!*type || !_.IsVectorType(type_id)) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " " << operand_name << " type <id> "
           << _.getIdName(type_id) << " is not a vector type.";
  }

  *component_type_id = (*type)->GetOperandAs<uint32_t>(1);
  if (!_.IsIntScalarType(*component_type_id) &&
      !_.IsFloatScalarType(*component_type_id)) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " " << operand_name << " component type <id> "
           << _.getIdName(*component_type_id) << " is not a numerical type.";
  }
  return SPV_SUCCESS;
}

spv_result_t ValidateCooperativeVectorDimensionEXT(
    ValidationState_t& _, const Instruction* inst, const char* opcode_name,
    const char* vector_name, const Instruction* vector_type,
    const char* matrix_dimension_name, uint32_t matrix_dimension_id) {
  uint64_t vector_count = 0;
  uint64_t matrix_dimension = 0;
  if (GetCooperativeVectorComponentCountEXT(_, vector_type, &vector_count) &&
      _.EvalConstantValUint64(matrix_dimension_id, &matrix_dimension) &&
      vector_count != matrix_dimension) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " " << vector_name << " component count "
           << vector_count << " does not match " << matrix_dimension_name << " "
           << matrix_dimension << ".";
  }
  return SPV_SUCCESS;
}

spv_result_t ValidateCooperativeVectorMatrixLoadEXT(ValidationState_t& _,
                                                    const Instruction* inst) {
  const char* opcode_name = "OpCooperativeVectorMatrixLoadEXT";
  CooperativeVectorMatrixTypeInfoEXT result_info;
  if (!GetCooperativeVectorMatrixTypeInfoEXT(_, inst->type_id(),
                                             &result_info)) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " Result Type <id> "
           << _.getIdName(inst->type_id())
           << " is not OpTypeCooperativeVectorMatrixEXT.";
  }
  if (auto error = ValidateCooperativeVectorMatrixUseEXT(
          _, inst, opcode_name, "Result", result_info,
          spv::CooperativeMatrixUse::MatrixAKHR)) {
    return error;
  }

  const uint32_t layout_id = inst->GetOperandAs<uint32_t>(3);
  uint64_t layout = 0;
  bool layout_known = false;
  if (auto error = ValidateCooperativeVectorMatrixLayoutEXT(
          _, inst, opcode_name, layout_id, &layout, &layout_known)) {
    return error;
  }

  const uint32_t transpose_id = inst->GetOperandAs<uint32_t>(4);
  const auto* transpose = _.FindDef(transpose_id);
  if (!transpose || !_.IsBoolScalarType(transpose->type_id()) ||
      !spvOpcodeIsConstant(transpose->opcode())) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " Transpose <id> " << _.getIdName(transpose_id)
           << " is not a scalar Boolean constant instruction.";
  }
  if (layout_known &&
      (layout == static_cast<uint64_t>(
                     spv::CooperativeVectorMatrixLayout::RowMajorEXT) ||
       layout == static_cast<uint64_t>(
                     spv::CooperativeVectorMatrixLayout::ColumnMajorEXT)) &&
      transpose->opcode() == spv::Op::OpConstantTrue) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name
           << " Transpose must be false for RowMajorEXT or ColumnMajorEXT.";
  }

  if (spvIsVulkanEnv(_.context()->target_env) && layout_known) {
    uint64_t component_type = 0;
    if (_.EvalConstantValUint64(result_info.component_type_id,
                                &component_type) &&
        (component_type ==
             static_cast<uint64_t>(spv::ComponentType::FloatE4M3EXT) ||
         component_type ==
             static_cast<uint64_t>(spv::ComponentType::FloatE5M2EXT)) &&
        layout !=
            static_cast<uint64_t>(
                spv::CooperativeVectorMatrixLayout::InferencingOptimalEXT) &&
        layout != static_cast<uint64_t>(
                      spv::CooperativeVectorMatrixLayout::TrainingOptimalEXT)) {
      return _.diag(SPV_ERROR_INVALID_ID, inst)
             << opcode_name
             << " with FloatE4M3EXT or FloatE5M2EXT Component Type requires "
                "InferencingOptimalEXT or TrainingOptimalEXT Memory Layout "
                "in the Vulkan environment.";
    }
  }

  return SPV_SUCCESS;
}

spv_result_t ValidateCooperativeVectorMatrixMulEXT(ValidationState_t& _,
                                                   const Instruction* inst) {
  const bool has_bias =
      inst->opcode() == spv::Op::OpCooperativeVectorMatrixMulAddEXT;
  const char* opcode_name = has_bias ? "OpCooperativeVectorMatrixMulAddEXT"
                                     : "OpCooperativeVectorMatrixMulEXT";

  const Instruction* result_type = nullptr;
  uint32_t result_component_type_id = 0;
  if (auto error = ValidateCooperativeVectorNumericalVectorEXT(
          _, inst, opcode_name, "Result", inst->type_id(), &result_type,
          &result_component_type_id)) {
    return error;
  }

  const uint32_t matrix_id = inst->GetOperandAs<uint32_t>(2);
  const auto* matrix = _.FindDef(matrix_id);
  CooperativeVectorMatrixTypeInfoEXT matrix_info;
  if (!matrix || !GetCooperativeVectorMatrixTypeInfoEXT(_, matrix->type_id(),
                                                        &matrix_info)) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " Matrix <id> " << _.getIdName(matrix_id)
           << " does not have type OpTypeCooperativeVectorMatrixEXT.";
  }
  if (auto error = ValidateCooperativeVectorMatrixUseEXT(
          _, inst, opcode_name, "Matrix", matrix_info,
          spv::CooperativeMatrixUse::MatrixAKHR)) {
    return error;
  }
  if (auto error = ValidateCooperativeVectorDimensionEXT(
          _, inst, opcode_name, "Result", result_type, "matrix Rows",
          matrix_info.rows_id)) {
    return error;
  }

  const uint32_t input_id = inst->GetOperandAs<uint32_t>(3);
  const auto* input = _.FindDef(input_id);
  const Instruction* input_type = nullptr;
  uint32_t input_component_type_id = 0;
  if (!input) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " Input <id> " << _.getIdName(input_id)
           << " is not an object.";
  }
  if (auto error = ValidateCooperativeVectorNumericalVectorEXT(
          _, inst, opcode_name, "Input", input->type_id(), &input_type,
          &input_component_type_id)) {
    return error;
  }

  const uint32_t input_interpretation_id = inst->GetOperandAs<uint32_t>(4);
  uint64_t input_interpretation = 0;
  bool input_interpretation_known = false;
  if (auto error = ValidateCooperativeVectorComponentTypeEXT(
          _, inst, opcode_name, "Input Interpretation", input_interpretation_id,
          true, &input_interpretation, &input_interpretation_known)) {
    return error;
  }

  if (input_interpretation_known &&
      IsPackedCooperativeVectorComponentTypeEXT(input_interpretation)) {
    if (!_.IsUnsignedIntScalarType(input_component_type_id) ||
        _.GetBitWidth(input_component_type_id) != 32) {
      return _.diag(SPV_ERROR_INVALID_ID, inst)
             << opcode_name
             << " Input must have a 32-bit unsigned integer component type "
                "for a packed Input Interpretation.";
    }
    uint64_t input_count = 0;
    uint64_t columns = 0;
    if (GetCooperativeVectorComponentCountEXT(_, input_type, &input_count) &&
        _.EvalConstantValUint64(matrix_info.columns_id, &columns) &&
        input_count < (columns + 3) / 4) {
      return _.diag(SPV_ERROR_INVALID_ID, inst)
             << opcode_name << " Input has " << input_count
             << " components, which is not enough to hold " << columns
             << " packed 8-bit values.";
    }
  } else if (input_interpretation_known) {
    if (auto error = ValidateCooperativeVectorDimensionEXT(
            _, inst, opcode_name, "Input", input_type, "matrix Columns",
            matrix_info.columns_id)) {
      return error;
    }
  }

  uint32_t bias_component_type_id = 0;
  uint32_t operands_index = 5;
  if (has_bias) {
    const uint32_t bias_id = inst->GetOperandAs<uint32_t>(5);
    const auto* bias = _.FindDef(bias_id);
    const Instruction* bias_type = nullptr;
    if (!bias) {
      return _.diag(SPV_ERROR_INVALID_ID, inst)
             << opcode_name << " Bias <id> " << _.getIdName(bias_id)
             << " is not an object.";
    }
    if (auto error = ValidateCooperativeVectorNumericalVectorEXT(
            _, inst, opcode_name, "Bias", bias->type_id(), &bias_type,
            &bias_component_type_id)) {
      return error;
    }
    if (auto error = ValidateCooperativeVectorDimensionEXT(
            _, inst, opcode_name, "Bias", bias_type, "matrix Rows",
            matrix_info.rows_id)) {
      return error;
    }
    operands_index = 6;
  }

  if (inst->operands().size() > operands_index) {
    const uint32_t operands = inst->GetOperandAs<uint32_t>(operands_index);
    uint32_t allowed_operands =
        static_cast<uint32_t>(
            spv::CooperativeMatrixOperandsMask::MatrixBSignedComponentsKHR) |
        static_cast<uint32_t>(spv::CooperativeMatrixOperandsMask::
                                  MatrixResultSignedComponentsKHR);
    if (has_bias) {
      allowed_operands |= static_cast<uint32_t>(
          spv::CooperativeMatrixOperandsMask::MatrixCSignedComponentsKHR);
    }
    if ((operands & ~allowed_operands) != 0) {
      const char* allowed_operands_text =
          has_bias ? "MatrixBSignedComponentsKHR, MatrixCSignedComponentsKHR, "
                     "and MatrixResultSignedComponentsKHR."
                   : "MatrixBSignedComponentsKHR and "
                     "MatrixResultSignedComponentsKHR.";
      return _.diag(SPV_ERROR_INVALID_ID, inst)
             << opcode_name << " Cooperative Matrix Operands may contain only "
             << allowed_operands_text;
    }
    if ((operands &
         static_cast<uint32_t>(
             spv::CooperativeMatrixOperandsMask::MatrixBSignedComponentsKHR)) !=
            0 &&
        !_.IsIntScalarType(input_component_type_id)) {
      return _.diag(SPV_ERROR_INVALID_ID, inst)
             << opcode_name
             << " MatrixBSignedComponentsKHR requires Input to have an "
                "integer component type.";
    }
    if ((operands &
         static_cast<uint32_t>(
             spv::CooperativeMatrixOperandsMask::MatrixCSignedComponentsKHR)) !=
            0 &&
        !_.IsIntScalarType(bias_component_type_id)) {
      return _.diag(SPV_ERROR_INVALID_ID, inst)
             << opcode_name
             << " MatrixCSignedComponentsKHR requires Bias to have an integer "
                "component type.";
    }
    if ((operands &
         static_cast<uint32_t>(spv::CooperativeMatrixOperandsMask::
                                   MatrixResultSignedComponentsKHR)) != 0 &&
        !_.IsIntScalarType(result_component_type_id)) {
      return _.diag(SPV_ERROR_INVALID_ID, inst)
             << opcode_name
             << " MatrixResultSignedComponentsKHR requires Result Type to "
                "have an integer component type.";
    }
  }

  return SPV_SUCCESS;
}

spv_result_t ValidateCooperativeVectorOuterProductEXT(ValidationState_t& _,
                                                      const Instruction* inst) {
  const char* opcode_name = "OpCooperativeVectorOuterProductEXT";
  CooperativeVectorMatrixTypeInfoEXT result_info;
  if (!GetCooperativeVectorMatrixTypeInfoEXT(_, inst->type_id(),
                                             &result_info)) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " Result Type <id> "
           << _.getIdName(inst->type_id())
           << " is not OpTypeCooperativeVectorMatrixEXT.";
  }
  if (auto error = ValidateCooperativeVectorMatrixUseEXT(
          _, inst, opcode_name, "Result", result_info,
          spv::CooperativeMatrixUse::MatrixAccumulatorKHR)) {
    return error;
  }

  const uint32_t a_id = inst->GetOperandAs<uint32_t>(2);
  const uint32_t b_id = inst->GetOperandAs<uint32_t>(3);
  const auto* a = _.FindDef(a_id);
  const auto* b = _.FindDef(b_id);
  if (!a || !b) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " A and B must be objects.";
  }

  const Instruction* a_type = nullptr;
  const Instruction* b_type = nullptr;
  uint32_t a_component_type_id = 0;
  uint32_t b_component_type_id = 0;
  if (auto error = ValidateCooperativeVectorNumericalVectorEXT(
          _, inst, opcode_name, "A", a->type_id(), &a_type,
          &a_component_type_id)) {
    return error;
  }
  if (auto error = ValidateCooperativeVectorNumericalVectorEXT(
          _, inst, opcode_name, "B", b->type_id(), &b_type,
          &b_component_type_id)) {
    return error;
  }
  if (a_component_type_id != b_component_type_id) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name
           << " A and B must have the same numerical component type.";
  }
  if (auto error = ValidateCooperativeVectorDimensionEXT(
          _, inst, opcode_name, "A", a_type, "result Rows",
          result_info.rows_id)) {
    return error;
  }
  if (auto error = ValidateCooperativeVectorDimensionEXT(
          _, inst, opcode_name, "B", b_type, "result Columns",
          result_info.columns_id)) {
    return error;
  }

  if (spvIsVulkanEnv(_.context()->target_env)) {
    if (!_.IsFloatScalarType(a_component_type_id, 16)) {
      return _.diag(SPV_ERROR_INVALID_ID, inst)
             << opcode_name
             << " A and B must have 16-bit floating-point component types "
                "in the Vulkan environment.";
    }
  }

  return SPV_SUCCESS;
}

spv_result_t ValidateCooperativeVectorMatrixAccumulateEXT(
    ValidationState_t& _, const Instruction* inst) {
  const char* opcode_name = "OpCooperativeVectorMatrixAccumulateEXT";
  const uint32_t accumulator_id = inst->GetOperandAs<uint32_t>(1);
  const auto* accumulator = _.FindDef(accumulator_id);
  CooperativeVectorMatrixTypeInfoEXT accumulator_info;
  if (!accumulator || !GetCooperativeVectorMatrixTypeInfoEXT(
                          _, accumulator->type_id(), &accumulator_info)) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name << " Accumulator <id> " << _.getIdName(accumulator_id)
           << " does not have type OpTypeCooperativeVectorMatrixEXT.";
  }
  if (auto error = ValidateCooperativeVectorMatrixUseEXT(
          _, inst, opcode_name, "Accumulator", accumulator_info,
          spv::CooperativeMatrixUse::MatrixAccumulatorKHR)) {
    return error;
  }

  const uint32_t layout_id = inst->GetOperandAs<uint32_t>(2);
  uint64_t layout = 0;
  bool layout_known = false;
  if (auto error = ValidateCooperativeVectorMatrixLayoutEXT(
          _, inst, opcode_name, layout_id, &layout, &layout_known)) {
    return error;
  }

  if (spvIsVulkanEnv(_.context()->target_env) && layout_known &&
      layout != static_cast<uint64_t>(
                    spv::CooperativeVectorMatrixLayout::TrainingOptimalEXT)) {
    return _.diag(SPV_ERROR_INVALID_ID, inst)
           << opcode_name
           << " Memory Layout must be TrainingOptimalEXT in the Vulkan "
              "environment.";
  }

  return SPV_SUCCESS;
}

}  // namespace

spv_result_t CooperativeVectorPass(ValidationState_t& _,
                                   const Instruction* inst) {
  switch (inst->opcode()) {
    case spv::Op::OpCooperativeVectorMatrixLoadEXT:
      return ValidateCooperativeVectorMatrixLoadEXT(_, inst);
    case spv::Op::OpCooperativeVectorMatrixMulEXT:
    case spv::Op::OpCooperativeVectorMatrixMulAddEXT:
      return ValidateCooperativeVectorMatrixMulEXT(_, inst);
    case spv::Op::OpCooperativeVectorOuterProductEXT:
      return ValidateCooperativeVectorOuterProductEXT(_, inst);
    case spv::Op::OpCooperativeVectorMatrixAccumulateEXT:
      return ValidateCooperativeVectorMatrixAccumulateEXT(_, inst);
    default:
      break;
  }
  return SPV_SUCCESS;
}

}  // namespace val
}  // namespace spvtools
