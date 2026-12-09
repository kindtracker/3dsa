#include "Ya3ds.h"
#include <capstone/arm.h>
#include <capstone/capstone.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>

static csh Handle;

int AppendLine(const char *Format, ...) {
  va_list Args;
  va_start(Args, Format);

  vprintf(Format, Args);
  printf("\n");

  va_end(Args);

  return Ya3dsOk;
}

#define Require(Condition)                                                     \
  do {                                                                         \
    if (!(Condition))                                                          \
      return Ya3dsFail;                                                        \
  } while (0)

#define RequireCount(Arm, Count) Require((Arm)->op_count == (Count))
#define RequireMinCount(Arm, Count) Require((Arm)->op_count >= (Count))

#define Operand(Arm, Index) (&(Arm)->operands[Index])
#define DestinationOperand(Arm) Operand(Arm, 0)
#define SourceOperand(Arm, Index) Operand(Arm, Index)

#define IsRegister(Operand) ((Operand)->type == ARM_OP_REG)
#define IsImmediate(Operand) ((Operand)->type == ARM_OP_IMM)
#define IsMemory(Operand) ((Operand)->type == ARM_OP_MEM)

#define IsRegisterOrImmediate(Operand)                                         \
  (IsRegister(Operand) || IsImmediate(Operand))

#define RequireType(Operand, Type) Require((Operand)->type == (Type))

#define RequireTypes(Operand, ...)                                             \
  Require(IsOperandType((Operand)->type, __VA_ARGS__))

#define RegisterName(Operand) cs_reg_name(Handle, (Operand)->reg)

#define HandleInstruction(Id, Function)                                        \
  case Id:                                                                     \
    Status = Function(Instruction);                                            \
    break

#define IsInstruction(Instruction, Id) ((Instruction)->id == (Id))

static int IsOperandType(int Type, ...) {
  va_list Args;
  va_start(Args, Type);

  int Current;

  while ((Current = va_arg(Args, int)) != -1) {
    if (Type == Current) {
      va_end(Args);
      return 1;
    }
  }

  va_end(Args);
  return 0;
}

static int ArmRecompileMove(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  RequireCount(Arm, 2);

  cs_arm_op *Destination = DestinationOperand(Arm);
  cs_arm_op *Source = SourceOperand(Arm, 1);

  RequireType(Destination, ARM_OP_REG);

  switch (Source->type) {
  case ARM_OP_REG:
    AppendLine("%s = %s;", RegisterName(Destination), RegisterName(Source));
    break;

  case ARM_OP_IMM:
    AppendLine("%s = 0x%x;", RegisterName(Destination), (uint32_t)Source->imm);
    break;

  default:
    return Ya3dsFail;
  }

  return Ya3dsOk;
}

static int ArmRecompileBranch(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  RequireCount(Arm, 1);

  cs_arm_op *Destination = DestinationOperand(Arm);

  RequireType(Destination, ARM_OP_IMM);

  AppendLine("Pc = 0x%08x;", (uint32_t)Destination->imm);

  return Ya3dsOk;
}

static int ArmRecompileLdcLvVs(cs_insn *Instruction) {
  AppendLine("// Not implemented");
  return Ya3dsOk;
}

static int ArmRecompileBitwiseEq(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  Require(Arm->cc == ARM_CC_EQ);

  if (Instruction->id == ARM_INS_MVN) {
    RequireCount(Arm, 2);

    cs_arm_op *Destination = DestinationOperand(Arm);
    cs_arm_op *Source = SourceOperand(Arm, 1);

    RequireType(Destination, ARM_OP_REG);
    RequireTypes(Source, ARM_OP_REG, ARM_OP_IMM, -1);

    AppendLine("if (Cpsr.Z == 1) {");

    if (IsRegister(Source)) {
      AppendLine("  %s = ~%s;", RegisterName(Destination),
                 RegisterName(Source));
    } else {
      AppendLine("  %s = ~0x%x;", RegisterName(Destination),
                 (uint32_t)Source->imm);
    }

    AppendLine("}");
    return Ya3dsOk;
  }

  RequireCount(Arm, 3);

  cs_arm_op *Destination = DestinationOperand(Arm);
  cs_arm_op *Left = SourceOperand(Arm, 1);
  cs_arm_op *Right = SourceOperand(Arm, 2);

  RequireType(Destination, ARM_OP_REG);
  RequireType(Left, ARM_OP_REG);
  RequireTypes(Right, ARM_OP_REG, ARM_OP_IMM, -1);

  const char *Operator = NULL;
  int IsBitClear = 0;

  switch (Instruction->id) {
  case ARM_INS_AND:
    Operator = "&";
    break;

  case ARM_INS_ORR:
    Operator = "|";
    break;

  case ARM_INS_EOR:
    Operator = "^";
    break;

  case ARM_INS_BIC:
    Operator = "&";
    IsBitClear = 1;
    break;

  default:
    return Ya3dsFail;
  }

  AppendLine("if (Cpsr.Z == 1) {");

  if (IsRegister(Right)) {
    AppendLine("  %s = %s %s %s%s;", RegisterName(Destination),
               RegisterName(Left), Operator, IsBitClear ? "~" : "",
               RegisterName(Right));
  } else {
    AppendLine("  %s = %s %s %s0x%x;", RegisterName(Destination),
               RegisterName(Left), Operator, IsBitClear ? "~" : "",
               (uint32_t)Right->imm);
  }

  AppendLine("}");

  return Ya3dsOk;
}

static int ArmRecompileLdr(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  int IsDouble = Instruction->id == ARM_INS_LDRD;
  RequireCount(Arm, IsDouble ? 3 : 2);

  cs_arm_op *Destination = Operand(Arm, 0);
  cs_arm_op *Memory = Operand(Arm, IsDouble ? 2 : 1);

  RequireType(Destination, ARM_OP_REG);
  RequireType(Memory, ARM_OP_MEM);

  const char *DestinationName = RegisterName(Destination);
  const char *BaseName = cs_reg_name(Handle, Memory->mem.base);

  Require(BaseName != NULL);

  switch (Instruction->id) {
  case ARM_INS_LDR:
  case ARM_INS_LDRT:
    AppendLine("%s = MemoryRead32(%s);", DestinationName, BaseName);
    break;

  case ARM_INS_LDRB:
  case ARM_INS_LDRBT:
    AppendLine("%s = MemoryRead8(%s);", DestinationName, BaseName);
    break;

  case ARM_INS_LDRH:
  case ARM_INS_LDRHT:
    AppendLine("%s = MemoryRead16(%s);", DestinationName, BaseName);
    break;

  case ARM_INS_LDRSB:
  case ARM_INS_LDRSBT:
    AppendLine("%s = (int32_t)(int8_t)MemoryRead8(%s);", DestinationName,
               BaseName);
    break;

  case ARM_INS_LDRSH:
  case ARM_INS_LDRSHT:
    AppendLine("%s = (int32_t)(int16_t)MemoryRead16(%s);", DestinationName,
               BaseName);
    break;

  case ARM_INS_LDRD: {
    cs_arm_op *DestinationHigh = Operand(Arm, 1);
    RequireType(DestinationHigh, ARM_OP_REG);

    AppendLine("%s = MemoryRead32(%s);", DestinationName, BaseName);
    AppendLine("%s = MemoryRead32(%s + 4);", RegisterName(DestinationHigh),
               BaseName);
    break;
  }
  default:
    return Ya3dsFail;
  }

  return Ya3dsOk;
}

static int ArmRecompileOperator(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  int Count = 3;

  switch (Instruction->id) {
  case ARM_INS_MLA:
  case ARM_INS_MLS:
  case ARM_INS_UMULL:
  case ARM_INS_SMULL:
  case ARM_INS_UMLAL:
  case ARM_INS_SMLAL:
    Count = 4;
    break;
  }

  RequireCount(Arm, Count);

  cs_arm_op *Destination = Operand(Arm, 0);
  cs_arm_op *Source1 = Operand(Arm, 1);
  cs_arm_op *Source2 = Operand(Arm, 2);

  RequireType(Destination, ARM_OP_REG);
  RequireType(Source1, ARM_OP_REG);

  const char *DestinationName = RegisterName(Destination);
  const char *Source1Name = RegisterName(Source1);

  Require(DestinationName != NULL);
  Require(Source1Name != NULL);

  char Right[64];

  if (IsRegister(Source2)) {
    const char *Name = RegisterName(Source2);
    Require(Name != NULL);
    snprintf(Right, sizeof(Right), "%s", Name);
  } else if (IsImmediate(Source2)) {
    snprintf(Right, sizeof(Right), "0x%x", (uint32_t)Source2->imm);
  } else {
    return Ya3dsFail;
  }

  const char *Condition = NULL;

  switch (Arm->cc) {
  case ARM_CC_EQ:
    Condition = "Cpsr.Z == 1";
    break;
  case ARM_CC_NE:
    Condition = "Cpsr.Z == 0";
    break;
  case ARM_CC_HS:
    Condition = "Cpsr.C == 1";
    break;
  case ARM_CC_LO:
    Condition = "Cpsr.C == 0";
    break;
  case ARM_CC_MI:
    Condition = "Cpsr.N == 1";
    break;
  case ARM_CC_PL:
    Condition = "Cpsr.N == 0";
    break;
  case ARM_CC_VS:
    Condition = "Cpsr.V == 1";
    break;
  case ARM_CC_VC:
    Condition = "Cpsr.V == 0";
    break;
  case ARM_CC_HI:
    Condition = "Cpsr.C && !Cpsr.Z";
    break;
  case ARM_CC_LS:
    Condition = "!Cpsr.C || Cpsr.Z";
    break;
  case ARM_CC_GE:
    Condition = "Cpsr.N == Cpsr.V";
    break;
  case ARM_CC_LT:
    Condition = "Cpsr.N != Cpsr.V";
    break;
  case ARM_CC_GT:
    Condition = "!Cpsr.Z && Cpsr.N == Cpsr.V";
    break;
  case ARM_CC_LE:
    Condition = "Cpsr.Z || Cpsr.N != Cpsr.V";
    break;
  case ARM_CC_AL:
  case ARM_CC_INVALID:
    break;
  default:
    return Ya3dsFail;
  }

  if (Condition != NULL)
    AppendLine("if (%s) {", Condition);

  const char *Prefix = Condition != NULL ? "  " : "";

  if (Instruction->id == ARM_INS_ADD) {
    AppendLine("%s%s = %s + %s;", Prefix, DestinationName, Source1Name, Right);
  } else if (Instruction->id == ARM_INS_ADC) {
    AppendLine("%s%s = %s + %s + Cpsr.C;", Prefix, DestinationName, Source1Name,
               Right);
  } else if (Instruction->id == ARM_INS_SUB) {
    AppendLine("%s%s = %s - %s;", Prefix, DestinationName, Source1Name, Right);
  } else if (Instruction->id == ARM_INS_SBC) {
    AppendLine("%s%s = %s - %s - !Cpsr.C;", Prefix, DestinationName,
               Source1Name, Right);
  } else if (Instruction->id == ARM_INS_RSB) {
    AppendLine("%s%s = %s - %s;", Prefix, DestinationName, Right, Source1Name);
  } else if (Instruction->id == ARM_INS_RSC) {
    AppendLine("%s%s = %s - %s - !Cpsr.C;", Prefix, DestinationName, Right,
               Source1Name);
  } else if (Instruction->id == ARM_INS_MUL) {
    AppendLine("%s%s = %s * %s;", Prefix, DestinationName, Source1Name, Right);
  } else if (Instruction->id == ARM_INS_MLA) {
    cs_arm_op *Accumulator = Operand(Arm, 3);
    RequireType(Accumulator, ARM_OP_REG);

    const char *AccumulatorName = RegisterName(Accumulator);
    Require(AccumulatorName != NULL);

    AppendLine("%s%s = (%s * %s) + %s;", Prefix, DestinationName, Source1Name,
               Right, AccumulatorName);
  } else if (Instruction->id == ARM_INS_MLS) {
    cs_arm_op *Accumulator = Operand(Arm, 3);
    RequireType(Accumulator, ARM_OP_REG);

    const char *AccumulatorName = RegisterName(Accumulator);
    Require(AccumulatorName != NULL);

    AppendLine("%s%s = %s - (%s * %s);", Prefix, DestinationName,
               AccumulatorName, Source1Name, Right);
  } else if (Instruction->id == ARM_INS_UMULL ||
             Instruction->id == ARM_INS_SMULL ||
             Instruction->id == ARM_INS_UMLAL ||
             Instruction->id == ARM_INS_SMLAL) {

    cs_arm_op *DestinationHigh = Operand(Arm, 1);
    cs_arm_op *SourceLow = Operand(Arm, 2);
    cs_arm_op *SourceHigh = Operand(Arm, 3);

    RequireType(DestinationHigh, ARM_OP_REG);
    RequireType(SourceLow, ARM_OP_REG);
    RequireType(SourceHigh, ARM_OP_REG);

    const char *HighName = RegisterName(DestinationHigh);
    const char *LowSourceName = RegisterName(SourceLow);
    const char *HighSourceName = RegisterName(SourceHigh);

    Require(HighName != NULL);
    Require(LowSourceName != NULL);
    Require(HighSourceName != NULL);

    if (Instruction->id == ARM_INS_UMULL) {
      AppendLine("{");
      AppendLine("  uint64_t Result = (uint64_t)%s * %s;", LowSourceName,
                 HighSourceName);
      AppendLine("  %s = (uint32_t)Result;", DestinationName);
      AppendLine("  %s = (uint32_t)(Result >> 32);", HighName);
      AppendLine("}");
    } else if (Instruction->id == ARM_INS_SMULL) {
      AppendLine("{");
      AppendLine("  int64_t Result = (int64_t)(int32_t)%s * "
                 "(int32_t)%s;",
                 LowSourceName, HighSourceName);
      AppendLine("  %s = (uint32_t)Result;", DestinationName);
      AppendLine("  %s = (uint32_t)((uint64_t)Result >> 32);", HighName);
      AppendLine("}");
    } else if (Instruction->id == ARM_INS_UMLAL) {
      AppendLine("{");
      AppendLine("  uint64_t Result = ((uint64_t)%s << 32) | %s;", HighName,
                 DestinationName);
      AppendLine("  Result += (uint64_t)%s * %s;", LowSourceName,
                 HighSourceName);
      AppendLine("  %s = (uint32_t)Result;", DestinationName);
      AppendLine("  %s = (uint32_t)(Result >> 32);", HighName);
      AppendLine("}");
    } else {
      AppendLine("{");
      AppendLine("  int64_t Result = (int64_t)"
                 "(((uint64_t)%s << 32) | %s);",
                 HighName, DestinationName);
      AppendLine("  Result += (int64_t)(int32_t)%s * "
                 "(int32_t)%s;",
                 LowSourceName, HighSourceName);
      AppendLine("  %s = (uint32_t)Result;", DestinationName);
      AppendLine("  %s = (uint32_t)((uint64_t)Result >> 32);", HighName);
      AppendLine("}");
    }
  } else {
    return Ya3dsFail;
  }

  if (Condition != NULL)
    AppendLine("}");

  return Ya3dsOk;
}

static int ArmRecompileInstruction(cs_insn *Instruction) {
  AppendLine("// 0x%" PRIx64 " %s %s", Instruction->address,
             Instruction->mnemonic, Instruction->op_str);

  int Status = Ya3dsOk;

  switch (Instruction->id) {
  case ARM_INS_MOV:
    Status = ArmRecompileMove(Instruction);
    break;
  case ARM_INS_B:
    Status = ArmRecompileBranch(Instruction);
    break;
  case ARM_INS_LDC:
  case ARM_INS_LDCL:
  case ARM_INS_LDC2:
  case ARM_INS_LDC2L:
    Status = ArmRecompileLdcLvVs(Instruction);
    break;
  case ARM_INS_AND:
  case ARM_INS_EOR:
  case ARM_INS_ORR:
  case ARM_INS_BIC:
  case ARM_INS_MVN:
    Status = ArmRecompileBitwiseEq(Instruction);
    break;
  case ARM_INS_LDR:
  case ARM_INS_LDRB:
  case ARM_INS_LDRBT:
  case ARM_INS_LDRD:
  case ARM_INS_LDRH:
  case ARM_INS_LDRSB:
  case ARM_INS_LDRSBT:
  case ARM_INS_LDRSH:
  case ARM_INS_LDRT:
    Status = ArmRecompileLdr(Instruction);
    break;
  case ARM_INS_ADD:
  case ARM_INS_ADC:
  case ARM_INS_SUB:
  case ARM_INS_SBC:
  case ARM_INS_RSB:
  case ARM_INS_RSC:
  case ARM_INS_MUL:
  case ARM_INS_MLA:
  case ARM_INS_MLS:
  case ARM_INS_UMULL:
  case ARM_INS_SMULL:
  case ARM_INS_UMLAL:
  case ARM_INS_SMLAL:
    Status = ArmRecompileOperator(Instruction);
    break;
  }

  return Status;
}

int ArmRecompile(const char *Code, size_t CodeSize) {
  if (cs_open(CS_ARCH_ARM, CS_MODE_ARM, &Handle) != CS_ERR_OK) {
    LogError("Failed to open capstone handle");
    return Ya3dsFail;
  }

  if (cs_option(Handle, CS_OPT_SKIPDATA, CS_OPT_ON) != CS_ERR_OK) {
    LogError("Failed to enable skip data option in capstone handle");
    cs_close(&Handle);
    return Ya3dsFail;
  }

  if (cs_option(Handle, CS_OPT_DETAIL, CS_OPT_ON) != CS_ERR_OK) {
    LogError("Failed to enable detail option in capstone handle");
    cs_close(&Handle);
    return Ya3dsFail;
  }

  cs_insn *Instructions = NULL;

  size_t Count =
      cs_disasm(Handle, (const uint8_t *)Code, CodeSize, 0x0, 0, &Instructions);

  if (Count == 0) {
    LogError("Failed to disassemble code");
    cs_close(&Handle);
    return Ya3dsFail;
  }

  for (size_t Index = 0; Index < Count; Index++) {
    cs_insn *Instruction = &Instructions[Index];

    int Status = ArmRecompileInstruction(Instruction);

    if (Status != Ya3dsOk) {
      LogError("Failed to recompile instruction: 0x%" PRIx64 " %s %s",
               Instruction->address, Instruction->mnemonic,
               Instruction->op_str);

      cs_free(Instructions, Count);
      cs_close(&Handle);
      return Ya3dsFail;
    }
  }

  cs_free(Instructions, Count);
  cs_close(&Handle);

  return Ya3dsOk;
}
