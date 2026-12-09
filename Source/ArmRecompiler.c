#include "Ya3ds.h"
#include <capstone/arm.h>
#include <capstone/capstone.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdint.h>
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

#define Operand(Arm, Index) (&(Arm)->operands[Index])
#define DestinationOperand(Arm) Operand(Arm, 0)
#define SourceOperand(Arm, Index) Operand(Arm, Index)
#define RegisterName(Operand) cs_reg_name(Handle, (Operand)->reg)

#define IsRegister(Operand) ((Operand)->type == ARM_OP_REG)
#define IsImmediate(Operand) ((Operand)->type == ARM_OP_IMM)
#define IsMemory(Operand) ((Operand)->type == ARM_OP_MEM)
#define IsRegisterOrImmediate(Operand)                                         \
  (IsRegister(Operand) || IsImmediate(Operand))

#define HandleInstruction(Id, Function)                                        \
  case Id:                                                                     \
    Status = Function(Instruction);                                            \
    break

#define IsInstruction(Instruction, Id) ((Instruction)->id == (Id))

static const char *GetCondition(cs_arm *Arm) {
  const char *Condition = NULL;

  switch (Arm->cc) {
  case ARM_CC_EQ:
    Condition = "cpsr.Z == 1";
    break;
  case ARM_CC_NE:
    Condition = "cpsr.Z == 0";
    break;
  case ARM_CC_HS:
    Condition = "cpsr.C == 1";
    break;
  case ARM_CC_LO:
    Condition = "cpsr.C == 0";
    break;
  case ARM_CC_MI:
    Condition = "cpsr.N == 1";
    break;
  case ARM_CC_PL:
    Condition = "cpsr.N == 0";
    break;
  case ARM_CC_VS:
    Condition = "cpsr.V == 1";
    break;
  case ARM_CC_VC:
    Condition = "cpsr.V == 0";
    break;
  case ARM_CC_HI:
    Condition = "cpsr.C && !cpsr.Z";
    break;
  case ARM_CC_LS:
    Condition = "!cpsr.C || cpsr.Z";
    break;
  case ARM_CC_GE:
    Condition = "cpsr.N == cpsr.V";
    break;
  case ARM_CC_LT:
    Condition = "cpsr.N != cpsr.V";
    break;
  case ARM_CC_GT:
    Condition = "!cpsr.Z && cpsr.N == Cpsr.V";
    break;
  case ARM_CC_LE:
    Condition = "cpsr.Z || cpsr.N != Cpsr.V";
    break;
  case ARM_CC_AL:
  case ARM_CC_INVALID:
    break;
  default:
    return NULL;
  }

  return Condition;
}

static int ArmRecompileBranch(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  cs_arm_op *Destination = DestinationOperand(Arm);
  char DestinationName[64];

  bool IsExchange =
      Instruction->id == ARM_INS_BX || Instruction->id == ARM_INS_BLX;

  if (IsExchange && IsRegister(Destination)) {
    const char *Name = RegisterName(Destination);

    snprintf(DestinationName, sizeof(DestinationName), "%s", Name);
  } else {

    snprintf(DestinationName, sizeof(DestinationName), "0x%08x",
             (uint32_t)Destination->imm);
  }

  const char *Condition = GetCondition(Arm);

  if (Condition != NULL) {
    AppendLine("if (%s) {", Condition);
  }

  const char *Prefix = Condition != NULL ? "  " : "";

  switch (Instruction->id) {
  case ARM_INS_B:
    AppendLine("%spc = %s;", Prefix, DestinationName);
    break;

  case ARM_INS_BL:
    AppendLine("%slr = pc + 4;", Prefix);
    AppendLine("%spc = %s;", Prefix, DestinationName);
    break;

  case ARM_INS_BX:
    AppendLine("%spc = %s & ~1u;", Prefix, DestinationName);
    AppendLine("%sThumbMode = %s & 1;", Prefix, DestinationName);
    break;

  case ARM_INS_BLX:
    AppendLine("%slr = pc + 4;", Prefix);

    if (IsRegister(Destination)) {
      AppendLine("%spc = %s & ~1u;", Prefix, DestinationName);
      AppendLine("%sThumbMode = %s & 1;", Prefix, DestinationName);
    } else {
      AppendLine("%spc = %s & ~1u;", Prefix, DestinationName);
      AppendLine("%sThumbMode = 1;", Prefix);
    }
    break;

  default:
    return Ya3dsFail;
  }

  if (Condition != NULL) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

static int ArmRecompileLoad(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  int IsDouble = Instruction->id == ARM_INS_LDRD;

  cs_arm_op *Destination = Operand(Arm, 0);
  cs_arm_op *Memory = Operand(Arm, IsDouble ? 2 : 1);

  const char *DestinationName = RegisterName(Destination);
  const char *BaseName = cs_reg_name(Handle, Memory->mem.base);

  const char *Condition = GetCondition(Arm);

  if (Condition != NULL) {
    AppendLine("if (%s) {", Condition);
  }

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

    AppendLine("%s = MemoryRead32(%s);", DestinationName, BaseName);
    AppendLine("%s = MemoryRead32(%s + 4);", RegisterName(DestinationHigh),
               BaseName);
    break;
  }
  default:
    return Ya3dsFail;
  }

  if (Condition != NULL) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

static int ArmRecompileStore(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  int IsDouble = Instruction->id == ARM_INS_STRD;

  cs_arm_op *Source1 = Operand(Arm, 0);
  cs_arm_op *Source2 = IsDouble ? Operand(Arm, 1) : NULL;
  cs_arm_op *Memory = Operand(Arm, IsDouble ? 2 : 1);

  const char *Source1Name = RegisterName(Source1);
  const char *Source2Name = IsDouble ? RegisterName(Source2) : NULL;
  const char *BaseName = cs_reg_name(Handle, Memory->mem.base);

  char MemoryName[64];

  snprintf(MemoryName, sizeof(MemoryName), "%s + (%d)", BaseName,
           Memory->mem.disp);

  const char *Condition = GetCondition(Arm);

  if (Condition != NULL) {
    AppendLine("if (%s) {", Condition);
  }

  switch (Instruction->id) {
  case ARM_INS_STR:
  case ARM_INS_STRT:
    AppendLine("MemoryWrite32(%s, %s);", MemoryName, Source1Name);
    break;
  case ARM_INS_STRB:
  case ARM_INS_STRBT:
    AppendLine("MemoryWrite8(%s, (uint8_t)%s);", MemoryName, Source1Name);
    break;
  case ARM_INS_STRH:
  case ARM_INS_STRHT:
    AppendLine("MemoryWrite16(%s, (uint16_t)%s);", MemoryName, Source1Name);
    break;
  case ARM_INS_STRD:
    AppendLine("MemoryWrite32(%s, %s);", MemoryName, Source1Name);
    AppendLine("MemoryWrite32(%s + 4, %s);", MemoryName, Source2Name);
    break;
  default:
    return Ya3dsFail;
  }

  if (Condition != NULL) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

static int ArmRecompileMultipleLoadStore(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  int IsLoad = 0;
  int IsPush = Instruction->id == ARM_INS_PUSH;
  int IsPop = Instruction->id == ARM_INS_POP;
  int IsStack = IsPush || IsPop;

  int Increment = 1;
  int Before = 0;

  switch (Instruction->id) {
  case ARM_INS_LDM:
  case ARM_INS_STM:
    Increment = 1;
    Before = 0;
    IsLoad = Instruction->id == ARM_INS_LDM;
    break;
  case ARM_INS_LDMIB:
  case ARM_INS_STMIB:
    Increment = 1;
    Before = 1;
    IsLoad = Instruction->id == ARM_INS_LDMIB;
    break;
  case ARM_INS_LDMDA:
  case ARM_INS_STMDA:
    Increment = 0;
    Before = 0;
    IsLoad = Instruction->id == ARM_INS_LDMDA;
    break;
  case ARM_INS_LDMDB:
  case ARM_INS_STMDB:
    Increment = 0;
    Before = 1;
    IsLoad = Instruction->id == ARM_INS_LDMDB;
    break;
  case ARM_INS_PUSH:
    Increment = 0;
    Before = 1;
    break;
  case ARM_INS_POP:
    Increment = 1;
    Before = 0;
    IsLoad = 1;
    break;
  default:
    return Ya3dsFail;
  }

  int FirstRegister = IsStack ? 0 : 1;

  cs_arm_op *Base = IsStack ? NULL : Operand(Arm, 0);

  if (!IsStack) {
  }

  int RegisterCount = Arm->op_count - FirstRegister;

  const char *BaseName = IsStack ? "sp" : RegisterName(Base);

  int Writeback = IsStack || Arm->writeback;
  int Delta = (Increment ? 1 : -1) * RegisterCount * 4;

  if (Writeback && !IsStack) {
    for (int i = FirstRegister; i < Arm->op_count; i++) {
      cs_arm_op *Register = Operand(Arm, i);
      (void)Register;
    }
  }

  const char *Condition = GetCondition(Arm);

  if (Condition != NULL) {
    AppendLine("if (%s) {", Condition);
  }

  for (int i = 0; i < RegisterCount; i++) {
    cs_arm_op *Register = Operand(Arm, FirstRegister + i);

    const char *RegisterNameValue = RegisterName(Register);

    int Offset;

    if (Increment) {
      Offset = (Before ? 4 : 0) + i * 4;
    } else {
      Offset = -(RegisterCount * 4) + (Before ? 0 : 4) + i * 4;
    }

    if (IsLoad) {
      AppendLine("%s = MemoryRead32(%s + (%d));", RegisterNameValue, BaseName,
                 Offset);
    } else {
      AppendLine("MemoryWrite32(%s + (%d), %s);", BaseName, Offset,
                 RegisterNameValue);
    }
  }

  if (Writeback) {
    AppendLine("%s = %s + (%d);", BaseName, BaseName, Delta);
  }

  if (Condition != NULL) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

static int ArmRecompileCompare(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  cs_arm_op *Operand1 = Operand(Arm, 0);
  cs_arm_op *Operand2 = Operand(Arm, 1);

  const char *Operand1Name = RegisterName(Operand1);

  char Operand2Name[64];

  if (IsImmediate(Operand2)) {
    snprintf(Operand2Name, sizeof(Operand2Name), "0x%x",
             (uint32_t)Operand2->imm);
  } else {
    const char *Name = RegisterName(Operand2);

    snprintf(Operand2Name, sizeof(Operand2Name), "%s", Name);
  }

  char Operator;

  switch (Instruction->id) {
  case ARM_INS_CMP:
    Operator = '-';
    break;
  case ARM_INS_CMN:
    Operator = '+';
    break;
  case ARM_INS_TST:
    Operator = '&';
    break;
  case ARM_INS_TEQ:
    Operator = '^';
    break;
  default:
    return Ya3dsFail;
  }

  const char *Condition = GetCondition(Arm);

  if (Condition != NULL) {
    AppendLine("if (%s) {", Condition);
  }

  AppendLine("uint32_t Result = %s %c %s;", Operand1Name, Operator,
             Operand2Name);
  AppendLine("cpsr.Z = (Result == 0);");

  if (Condition != NULL) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

static int ArmRecompileDataProcess(cs_insn *Instruction) {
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
  case ARM_INS_MVN:
  case ARM_INS_MOV:
    Count = 2;
    break;
  case ARM_INS_LSL:
  case ARM_INS_LSR:
  case ARM_INS_ASR:
  case ARM_INS_ROR:
  case ARM_INS_RRX:
    Count = Arm->op_count;
    break;
  }

  cs_arm_op *Destination = Operand(Arm, 0);
  cs_arm_op *Source1 = Operand(Arm, 1);
  cs_arm_op *Source2 = Operand(Arm, 2);

  const char *DestinationName = RegisterName(Destination);

  char Source1Name[64];

  if ((Instruction->id != ARM_INS_MOV && Instruction->id != ARM_INS_MVN) ||
      IsRegister(Source1)) {
    const char *Name = RegisterName(Source1);

    snprintf(Source1Name, sizeof(Source1Name), "%s", Name);
  }

  char Right[64];

  if (IsRegister(Source2) && Instruction->id != ARM_INS_MVN) {
    const char *Name = RegisterName(Source2);

    snprintf(Right, sizeof(Right), "%s", Name);
  } else if (IsImmediate(Source2)) {
    snprintf(Right, sizeof(Right), "0x%x", (uint32_t)Source2->imm);
  } else if (Count == 2) {
    memset(Right, 0, sizeof(Right));
  } else {
    return Ya3dsFail;
  }

  const char *Condition = GetCondition(Arm);

  if (Condition != NULL) {
    AppendLine("if (%s) {", Condition);
  }

  const char *Prefix = Condition != NULL ? "  " : "";

  if (Instruction->id == ARM_INS_ADD) {
    AppendLine("%s = %s + %s;", Prefix, DestinationName, Source1Name, Right);
  } else if (Instruction->id == ARM_INS_ADC) {
    AppendLine("%s = %s + %s + cpsr.C;", Prefix, DestinationName, Source1Name,
               Right);
  } else if (Instruction->id == ARM_INS_SUB) {
    AppendLine("%s = %s - %s;", Prefix, DestinationName, Source1Name, Right);
  } else if (Instruction->id == ARM_INS_SBC) {
    AppendLine("%s = %s - %s - !cpsr.C;", Prefix, DestinationName, Source1Name,
               Right);
  } else if (Instruction->id == ARM_INS_RSB) {
    AppendLine("%s = %s - %s;", Prefix, DestinationName, Right, Source1Name);
  } else if (Instruction->id == ARM_INS_RSC) {
    AppendLine("%s = %s - %s - !cpsr.C;", Prefix, DestinationName, Right,
               Source1Name);
  } else if (Instruction->id == ARM_INS_MUL) {
    AppendLine("%s = %s * %s;", Prefix, DestinationName, Source1Name, Right);
  } else if (Instruction->id == ARM_INS_MLA) {
    cs_arm_op *Accumulator = Operand(Arm, 3);

    const char *AccumulatorName = RegisterName(Accumulator);

    AppendLine("%s = (%s * %s) + %s;", Prefix, DestinationName, Source1Name,
               Right, AccumulatorName);
  } else if (Instruction->id == ARM_INS_MLS) {
    cs_arm_op *Accumulator = Operand(Arm, 3);

    const char *AccumulatorName = RegisterName(Accumulator);

    AppendLine("%s = %s - (%s * %s);", Prefix, DestinationName, AccumulatorName,
               Source1Name, Right);
  } else if (Instruction->id == ARM_INS_UMULL ||
             Instruction->id == ARM_INS_SMULL ||
             Instruction->id == ARM_INS_UMLAL ||
             Instruction->id == ARM_INS_SMLAL) {

    cs_arm_op *DestinationHigh = Operand(Arm, 1);
    cs_arm_op *SourceLow = Operand(Arm, 2);
    cs_arm_op *SourceHigh = Operand(Arm, 3);

    const char *HighName = RegisterName(DestinationHigh);
    const char *LowSourceName = RegisterName(SourceLow);
    const char *HighSourceName = RegisterName(SourceHigh);

    if (Instruction->id == ARM_INS_UMULL) {
      AppendLine("uint64_t Result = (uint64_t)%s * %s;", LowSourceName,
                 HighSourceName);
      AppendLine("%s = (uint32_t)Result;", DestinationName);
      AppendLine("%s = (uint32_t)(Result >> 32);", HighName);
    } else if (Instruction->id == ARM_INS_SMULL) {
      AppendLine("int64_t Result = (int64_t)(int32_t)%s * "
                 "(int32_t)%s;",
                 LowSourceName, HighSourceName);
      AppendLine("%s = (uint32_t)Result;", DestinationName);
      AppendLine("%s = (uint32_t)((uint64_t)Result >> 32);", HighName);
    } else if (Instruction->id == ARM_INS_UMLAL) {
      AppendLine("uint64_t Result = ((uint64_t)%s << 32) | %s;", HighName,
                 DestinationName);
      AppendLine("Result += (uint64_t)%s * %s;", LowSourceName, HighSourceName);
      AppendLine("%s = (uint32_t)Result;", DestinationName);
      AppendLine("%s = (uint32_t)(Result >> 32);", HighName);
    } else {
      AppendLine("int64_t Result = (int64_t)"
                 "(((uint64_t)%s << 32) | %s);",
                 HighName, DestinationName);
      AppendLine("Result += (int64_t)(int32_t)%s * "
                 "(int32_t)%s;",
                 LowSourceName, HighSourceName);
      AppendLine("%s = (uint32_t)Result;", DestinationName);
      AppendLine("%s = (uint32_t)((uint64_t)Result >> 32);", HighName);
    }
  } else if (Instruction->id == ARM_INS_MOV) {
    if (IsImmediate(Source1)) {
      AppendLine("%s = 0x%x;", DestinationName, (uint32_t)Source1->imm);
    } else {
      AppendLine("%s = %s;", DestinationName, Source1Name);
    }
  } else if (Instruction->id == ARM_INS_AND || Instruction->id == ARM_INS_ORR ||
             Instruction->id == ARM_INS_EOR || Instruction->id == ARM_INS_BIC) {
    char Operator;
    bool IsBitClear = false;

    switch (Instruction->id) {
    case ARM_INS_AND:
      Operator = '&';
      break;
    case ARM_INS_ORR:
      Operator = '|';
      break;
    case ARM_INS_EOR:
      Operator = '^';
      break;
    case ARM_INS_BIC:
      Operator = '&';
      IsBitClear = 1;
      break;
    default:
      return Ya3dsFail;
    }

    AppendLine("%s = %s %c %c%s;", DestinationName, Source1Name, Operator,
               IsBitClear ? '~' : ' ', Right);
  } else if (Instruction->id == ARM_INS_MVN) {
    if (IsImmediate(Source1)) {
      AppendLine("%s = ~0x%x;", DestinationName, (uint32_t)Source1->imm);
    } else {
      AppendLine("%s = ~%s;", DestinationName, Source1Name);
    }
  } else if (Instruction->id == ARM_INS_LSL || Instruction->id == ARM_INS_LSR ||
             Instruction->id == ARM_INS_ASR || Instruction->id == ARM_INS_ROR ||
             Instruction->id == ARM_INS_RRX) {
    uint32_t Shift = Count == 2 ? Source1->shift.value : (unsigned)Source2->reg;

    switch (Instruction->id) {
    case ARM_INS_LSL:
      AppendLine("%s = (uint32_t)%s << %u;", DestinationName, Source1Name,
                 Shift);
      break;
    case ARM_INS_LSR:
      AppendLine("%s = (uint32_t)%s >> %u;", DestinationName, Source1Name,
                 Shift);
      break;
    case ARM_INS_ASR:
      AppendLine("%s = (uint32_t)((int32_t)%s >> %u);", DestinationName,
                 Source1Name, Shift);
      break;
    case ARM_INS_ROR:
      AppendLine("%s = ((uint32_t)%s >> %u) | "
                 "((uint32_t)%s << (32 - %u));",
                 DestinationName, Source1Name, Shift, Source1Name, Shift);
      break;
    case ARM_INS_RRX:
      AppendLine("%s = ((uint32_t)cpsr.C << 31) | ((uint32_t)%s >> 1);",
                 DestinationName, Source1Name);
      break;
    default:
      return Ya3dsFail;
    }
  } else {
    return Ya3dsFail;
  }

  if (Arm->update_flags) {
    AppendLine("UpdateFlags(%s)", DestinationName);
  }

  if (Condition != NULL) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

static int ArmRecompileSwap(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  cs_arm_op *Destination = Operand(Arm, 0);
  cs_arm_op *Source = Operand(Arm, 1);
  cs_arm_op *Memory = Operand(Arm, 2);

  if (!IsRegister(Destination) || !IsRegister(Source) || !IsMemory(Memory))
    return Ya3dsFail;

  const char *DestinationName = RegisterName(Destination);
  const char *SourceName = RegisterName(Source);
  const char *BaseName = cs_reg_name(Handle, Memory->mem.base);

  const char *Condition = GetCondition(Arm);

  if (Condition) {
    AppendLine("if (%s) {", Condition);
  }

  char Address[128];

  snprintf(Address, sizeof(Address), "%s + (%d)", BaseName, Memory->mem.disp);

  AppendLine("uint32_t SwapValue = %s;", DestinationName);

  if (Instruction->id == ARM_INS_SWP) {
    AppendLine("%s = MemoryRead32(%s);", DestinationName, Address);
    AppendLine("MemoryWrite32(%s, SwapValue);", Address, SourceName);
  } else if (Instruction->id == ARM_INS_SWPB) {
    AppendLine("%s = MemoryRead8(%s);", DestinationName, Address);
    AppendLine("MemoryWrite8(%s, (uint8_t)%s);", Address, SourceName);
  } else {
    return Ya3dsFail;
  }

  if (Condition) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

static int ArmRecompileQArithmetic(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  cs_arm_op *Destination = Operand(Arm, 0);
  cs_arm_op *Source1 = Operand(Arm, 1);
  cs_arm_op *Source2 = Operand(Arm, 2);

  const char *DestinationName = RegisterName(Destination);
  const char *Source1Name = RegisterName(Source1);
  const char *Source2Name = RegisterName(Source2);

  const char *Condition = GetCondition(Arm);

  if (Condition) {
    AppendLine("if (%s) {", Condition);
  }

  AppendLine("int64_t Result;");

  switch (Instruction->id) {
  case ARM_INS_QADD:
    AppendLine("Result = (int64_t)(int32_t)%s + (int64_t)(int32_t)%s;",
               Source1Name, Source2Name);
    break;
  case ARM_INS_QSUB:
    AppendLine("Result = (int64_t)(int32_t)%s - (int64_t)(int32_t)%s;",
               Source1Name, Source2Name);
    break;
  case ARM_INS_QDADD:
    AppendLine("Result = (int64_t)(int32_t)%s * 2;", Source2Name);
    AppendLine("if (Result > INT32_MAX) { Result = INT32_MAX; cpsr.Q = 1; }");
    AppendLine("if (Result < INT32_MIN) { Result = INT32_MIN; cpsr.Q = 1; }");
    AppendLine("Result += (int64_t)(int32_t)%s;", Source1Name);
    break;
  case ARM_INS_QDSUB:
    AppendLine("Result = (int64_t)(int32_t)%s * 2;", Source2Name);
    AppendLine("if (Result > INT32_MAX) { Result = INT32_MAX; cpsr.Q = 1; }");
    AppendLine("if (Result < INT32_MIN) { Result = INT32_MIN; cpsr.Q = 1; }");
    AppendLine("Result = (int64_t)(int32_t)%s - Result;", Source1Name);
    break;
  default:
    return Ya3dsFail;
  }

  AppendLine("if (Result > INT32_MAX) { Result = INT32_MAX; cpsr.Q = 1; }");
  AppendLine("if (Result < INT32_MIN) { Result = INT32_MIN; cpsr.Q = 1; }");
  AppendLine("%s = (uint32_t)(int32_t)Result;", DestinationName);

  if (Condition) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

static int ArmRecompilePreload(cs_insn *Instruction) {
  switch (Instruction->id) {
  case ARM_INS_PLD:
    return Ya3dsOk;
  default:
    return Ya3dsFail;
  }
}

static int ArmRecompileBitOperation(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  cs_arm_op *Destination = Operand(Arm, 0);
  cs_arm_op *Source = Operand(Arm, 1);

  const char *DestinationName = RegisterName(Destination);
  const char *SourceName = RegisterName(Source);

  const char *Condition = GetCondition(Arm);

  if (Condition) {
    AppendLine("if (%s) {", Condition);
  }

  switch (Instruction->id) {
  case ARM_INS_CLZ:
    AppendLine("%s = (%s == 0) ? 32u : "
               "(uint32_t)__builtin_clz((uint32_t)%s);",
               DestinationName, SourceName, SourceName);
    break;
  default:
    return Ya3dsFail;
  }

  if (Condition) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

static int ArmRecompileMemoryBarrier(cs_insn *Instruction) {
  switch (Instruction->id) {
  case ARM_INS_DMB:
  case ARM_INS_DSB:
  case ARM_INS_ISB:
    return Ya3dsOk;
  default:
    return Ya3dsFail;
  }
}

static int ArmRecompileSystem(cs_insn *Instruction) {
  switch (Instruction->id) {
  case ARM_INS_NOP:
  case ARM_INS_HINT:
    return Ya3dsOk;
  case ARM_INS_WFE:
  case ARM_INS_WFI:
  case ARM_INS_SEV:
    // Meow
    return Ya3dsOk;
  default:
    return Ya3dsFail;
  }
}

static int ArmRecompileException(cs_insn *Instruction) {
  // TODO: Meow

  switch (Instruction->id) {
  case ARM_INS_BKPT:
  case ARM_INS_UDF:
    AppendLine("RaiseUndefinedInstructionException();");
    return Ya3dsOk;
  case ARM_INS_SVC:
    AppendLine("RaiseUndefinedInstructionException();");
    return Ya3dsOk;
  default:
    return Ya3dsFail;
  }
}

static int ArmRecompileDspArithmetic(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  cs_arm_op *Destination = DestinationOperand(Arm);
  cs_arm_op *Source1 = SourceOperand(Arm, 1);
  cs_arm_op *Source2 = SourceOperand(Arm, 2);

  AppendLine("DspArithmetic(%u, &%s, %s, %s);", Instruction->id,
             RegisterName(Destination), RegisterName(Source1),
             RegisterName(Source2));

  return Ya3dsOk;
}

static int ArmRecompileDspMultiply(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  cs_arm_op *Destination = DestinationOperand(Arm);

  for (int Index = 1; Index < Arm->op_count; Index++) {
  }

  AppendLine("DspMultiply(%u, &%s, %d, %s, %s, %s);", Instruction->id,
             RegisterName(Destination), Arm->op_count,
             Arm->op_count > 1 ? RegisterName(Operand(Arm, 1)) : "0",
             Arm->op_count > 2 ? RegisterName(Operand(Arm, 2)) : "0",
             Arm->op_count > 3 ? RegisterName(Operand(Arm, 3)) : "0");

  return Ya3dsOk;
}

static int ArmRecompileDspMedia(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  cs_arm_op *Destination = DestinationOperand(Arm);

  const char *DestinationName = RegisterName(Destination);

  switch (Instruction->id) {
  case ARM_INS_PKHBT:
  case ARM_INS_PKHTB: {
    cs_arm_op *Source1 = SourceOperand(Arm, 1);
    cs_arm_op *Source2 = SourceOperand(Arm, 2);

    unsigned Shift = Source2->shift.value;

    if (Instruction->id == ARM_INS_PKHBT) {
      AppendLine("%s = (%s & 0x0000FFFFu) | (%s << %u);", DestinationName,
                 RegisterName(Source1), RegisterName(Source2), Shift);
    } else {
      if (Shift == 0) {
        Shift = 32;
      }

      AppendLine("%s = (%s & 0xFFFF0000u) | ((uint32_t)((int32_t)%s >> %u) & "
                 "0x0000FFFFu);",
                 DestinationName, RegisterName(Source1), RegisterName(Source2),
                 Shift);
    }

    return Ya3dsOk;
  }
  case ARM_INS_SEL: {
    cs_arm_op *Source1 = SourceOperand(Arm, 1);
    cs_arm_op *Source2 = SourceOperand(Arm, 2);

    AppendLine("%s = "
               "((cpsr.GE & 0x1) ? (%s & 0x000000FFu) : (%s & 0x000000FFu)) | "
               "((cpsr.GE & 0x2) ? (%s & 0x0000FF00u) : (%s & 0x0000FF00u)) | "
               "((cpsr.GE & 0x4) ? (%s & 0x00FF0000u) : (%s & 0x00FF0000u)) | "
               "((cpsr.GE & 0x8) ? (%s & 0xFF000000u) : (%s & 0xFF000000u));",
               DestinationName, RegisterName(Source1), RegisterName(Source2),
               RegisterName(Source1), RegisterName(Source2),
               RegisterName(Source1), RegisterName(Source2),
               RegisterName(Source1), RegisterName(Source2));

    return Ya3dsOk;
  }
  case ARM_INS_REV: {
    cs_arm_op *Source = SourceOperand(Arm, 1);

    AppendLine("%s = __builtin_bswap32(%s);", DestinationName,
               RegisterName(Source));

    return Ya3dsOk;
  }
  case ARM_INS_REV16: {
    cs_arm_op *Source = SourceOperand(Arm, 1);

    AppendLine("%s = ((%s & 0x00FF00FFu) << 8) | ((%s & 0xFF00FF00u) >> 8);",
               DestinationName, RegisterName(Source), RegisterName(Source));

    return Ya3dsOk;
  }
  case ARM_INS_REVSH: {
    cs_arm_op *Source = SourceOperand(Arm, 1);

    AppendLine(
        "%s = (uint32_t)(int32_t)(int16_t)((%s << 8) | ((%s >> 8) & 0xFFu));",
        DestinationName, RegisterName(Source), RegisterName(Source));

    return Ya3dsOk;
  }
  case ARM_INS_SXTB:
  case ARM_INS_SXTH:
  case ARM_INS_UXTB:
  case ARM_INS_UXTH:
  case ARM_INS_SXTB16:
  case ARM_INS_UXTB16: {
    cs_arm_op *Source = SourceOperand(Arm, 1);

    unsigned Rotate = Source->shift.value;

    if (Rotate != 0 && Rotate != 8 && Rotate != 16 && Rotate != 24) {
      return Ya3dsFail;
    }

    const char *SourceName = RegisterName(Source);

    if (Instruction->id == ARM_INS_SXTB) {
      AppendLine("%s = (uint32_t)(int32_t)(int8_t)((%s >> %u) | (%s << %u));",
                 DestinationName, SourceName, Rotate, SourceName, 32 - Rotate);
    } else if (Instruction->id == ARM_INS_SXTH) {
      AppendLine("%s = (uint32_t)(int32_t)(int16_t)((%s >> %u) | (%s << %u));",
                 DestinationName, SourceName, Rotate, SourceName, 32 - Rotate);
    } else if (Instruction->id == ARM_INS_UXTB) {
      AppendLine("%s = ((%s >> %u) | (%s << %u)) & 0xFFu;", DestinationName,
                 SourceName, Rotate, SourceName, 32 - Rotate);
    } else if (Instruction->id == ARM_INS_UXTH) {
      AppendLine("%s = ((%s >> %u) | (%s << %u)) & 0xFFFFu;", DestinationName,
                 SourceName, Rotate, SourceName, 32 - Rotate);
    } else if (Instruction->id == ARM_INS_SXTB16) {
      AppendLine("%s = (uint32_t)(int32_t)(int16_t)((%s >> %u) & 0xFFu) | "
                 "((uint32_t)(int32_t)(int16_t)((%s >> %u) & 0xFF00u) << 8);",
                 DestinationName, SourceName, Rotate, SourceName, Rotate);
    } else {
      AppendLine("%s = ((%s >> %u) & 0xFFu) | ((%s >> %u) & 0xFF00u);",
                 DestinationName, SourceName, Rotate, SourceName, Rotate - 8);
    }

    return Ya3dsOk;
  }

  default:
    return Ya3dsFail;
  }
}

static int ArmRecompileCoprocessor(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  const char *Condition = GetCondition(Arm);
  const char *Prefix = Condition ? "  " : "";

  if (Condition) {
    AppendLine("if (%s) {", Condition);
  }

  switch (Instruction->id) {
  case ARM_INS_CDP: {
    AppendLine("%sCoprocessorDataProcessing(%d, %d, %d, %d, %d, %d);", Prefix,
               Operand(Arm, 0)->imm, Operand(Arm, 1)->imm, Operand(Arm, 2)->imm,
               Operand(Arm, 3)->imm, Operand(Arm, 4)->imm,
               Operand(Arm, 5)->imm);
    break;
  }
  case ARM_INS_LDC:
  case ARM_INS_LDCL:
  case ARM_INS_LDC2:
  case ARM_INS_LDC2L: {
    cs_arm_op *Memory = Operand(Arm, 2);

    const char *Base = cs_reg_name(Handle, Memory->mem.base);
    int Coprocessor = Operand(Arm, 0)->imm;
    int CRd = Operand(Arm, 1)->imm;

    int LongTransfer =
        Instruction->id == ARM_INS_LDCL || Instruction->id == ARM_INS_LDC2L;

    int Offset = Memory->mem.disp;
    if (Memory->subtracted) {
      Offset = -Offset;
    }

    if (Arm->post_index) {
      AppendLine("%sCoprocessorLoad(%d, %d, %s, %d, %d);", Prefix, Coprocessor,
                 CRd, Base, LongTransfer, Offset);
      if (Arm->writeback) {
        AppendLine("%s = %s + (%d);", Prefix, Base, Base, Offset);
      }
    } else {
      AppendLine("%sCoprocessorLoad(%d, %d, (%s + (%d)), %d, 0);", Prefix,
                 Coprocessor, CRd, Base, Offset, LongTransfer);

      if (Arm->writeback) {
        AppendLine("%s = %s + (%d);", Prefix, Base, Base, Offset);
      }
    }
    break;
  }
  case ARM_INS_STC:
  case ARM_INS_STC2: {
    cs_arm_op *Memory = Operand(Arm, 2);

    const char *Base = cs_reg_name(Handle, Memory->mem.base);
    int Coprocessor = Operand(Arm, 0)->imm;
    int CRd = Operand(Arm, 1)->imm;

    int Offset = Memory->mem.disp;
    if (Memory->subtracted) {
      Offset = -Offset;
    }

    if (Arm->post_index) {
      AppendLine("%sCoprocessorStore(%d, %d, %s, %d);", Prefix, Coprocessor,
                 CRd, Base, Offset);

      if (Arm->writeback) {
        AppendLine("%s = %s + (%d);", Prefix, Base, Base, Offset);
      }
    } else {
      AppendLine("%sCoprocessorStore(%d, %d, (%s + (%d)), 0);", Prefix,
                 Coprocessor, CRd, Base, Offset);

      if (Arm->writeback) {
        AppendLine("%s = %s + (%d);", Prefix, Base, Base, Offset);
      }
    }
    break;
  }
  case ARM_INS_MCR:
  case ARM_INS_MRC: {
    int Coprocessor = Operand(Arm, 0)->imm;
    int Opcode1 = Operand(Arm, 1)->imm;
    cs_arm_op *Rt = Operand(Arm, 2);
    int CRn = Operand(Arm, 3)->imm;
    int CRm = Operand(Arm, 4)->imm;
    int Opcode2 = Operand(Arm, 5)->imm;

    const char *Register = RegisterName(Rt);

    if (Instruction->id == ARM_INS_MCR) {
      AppendLine("%sCoprocessorWrite(%d, %d, %d, %d, %d, %s);", Prefix,
                 Coprocessor, Opcode1, CRn, CRm, Opcode2, Register);
    } else {
      AppendLine("%s{ uint32_t CoprocessorValue = "
                 "CoprocessorRead(%d, %d, %d, %d, %d);",
                 Prefix, Coprocessor, Opcode1, CRn, CRm, Opcode2);

      if (Rt->reg == ARM_REG_PC) {
        AppendLine("%scpsr.N = (CoprocessorValue >> 31) & 1;", Prefix);
        AppendLine("%scpsr.Z = (CoprocessorValue >> 30) & 1;", Prefix);
        AppendLine("%scpsr.C = (CoprocessorValue >> 29) & 1;", Prefix);
        AppendLine("%scpsr.V = (CoprocessorValue >> 28) & 1;", Prefix);
      } else {
        AppendLine("%s = CoprocessorValue;", Prefix, Register);
      }

      AppendLine("%s}", Prefix);
    }
    break;
  }
  case ARM_INS_MCRR:
  case ARM_INS_MRRC: {
    int Coprocessor = Operand(Arm, 0)->imm;
    int Opcode = Operand(Arm, 1)->imm;

    cs_arm_op *Rt = Operand(Arm, 2);
    cs_arm_op *Rt2 = Operand(Arm, 3);
    int CRm = Operand(Arm, 4)->imm;

    const char *Register1 = RegisterName(Rt);
    const char *Register2 = RegisterName(Rt2);

    if (Instruction->id == ARM_INS_MCRR) {
      AppendLine("%sCoprocessorWritePair(%d, %d, %d, %s, %s);", Prefix,
                 Coprocessor, Opcode, CRm, Register1, Register2);
    } else {
      AppendLine("%sCoprocessorReadPair(%d, %d, %d, &%s, &%s);", Prefix,
                 Coprocessor, Opcode, CRm, Register1, Register2);
    }
    break;
  }
  default:
    return Ya3dsFail;
  }

  if (Condition) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

int ArmRecompileVfp(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;
  const char *Condition = GetCondition(Arm);

  cs_arm_op *Destination = DestinationOperand(Arm);
  cs_arm_op *Source = SourceOperand(Arm, 1);
  cs_arm_op *Source2 = SourceOperand(Arm, 2);

  const char *DestinationName = RegisterName(Destination);
  const char *SourceName = RegisterName(Source);
  const char *Source2Name = RegisterName(Source2);

  if (Condition) {
    AppendLine("if (%s) {", Condition);
  }

  switch (Instruction->id) {
  case ARM_INS_VLDR:
  case ARM_INS_VSTR: {
    cs_arm_op *Memory = Source;
    const char *BaseName = cs_reg_name(Handle, Memory->mem.base);
    int Offset = Memory->mem.disp;

    if (Memory->subtracted) {
      Offset = -Offset;
    }

    int IsDouble = DestinationName[0] == 'd';
    int Register = atoi(DestinationName + 1);

    AppendLine("uint32_t Address = %s + 0x%x;", BaseName, Offset);

    if (Instruction->id == ARM_INS_VLDR) {
      if (IsDouble) {
        AppendLine("VfpDoubleRegisters[%d] = MemoryRead64(Address);", Register);
      } else {
        AppendLine("VfpSingleRegisters[%d] = MemoryRead32(Address);", Register);
      }
    } else {
      if (IsDouble) {
        AppendLine("MemoryWrite64(Address, VfpDoubleRegisters[%d]);", Register);
      } else {
        AppendLine("MemoryWrite32(Address, VfpSingleRegisters[%d]);", Register);
      }
    }

    AppendLine("}");
    break;
  }

  case ARM_INS_VADD:
    AppendLine("%s = %s + %s;", DestinationName, SourceName, Source2Name);
    break;
  case ARM_INS_VSUB:
    AppendLine("%s = %s - %s;", DestinationName, SourceName, Source2Name);
    break;
  case ARM_INS_VMUL:
    AppendLine("%s = %s * %s;", DestinationName, SourceName, Source2Name);
    break;
  case ARM_INS_VDIV:
    AppendLine("%s = %s / %s;", DestinationName, SourceName, Source2Name);
    break;
  case ARM_INS_VMLA:
    AppendLine("%s += %s * %s;", DestinationName, SourceName, Source2Name);
    break;
  case ARM_INS_VMLS:
    AppendLine("%s -= %s * %s;", DestinationName, SourceName, Source2Name);
    break;
  case ARM_INS_VNMLA:
    AppendLine("%s = -(%s + (%s * %s));", DestinationName, DestinationName,
               SourceName, Source2Name);
    break;
  case ARM_INS_VNMLS:
    AppendLine("%s = -(%s - (%s * %s));", DestinationName, DestinationName,
               SourceName, Source2Name);
    break;
  case ARM_INS_VNMUL:
    AppendLine("%s = -(%s * %s);", DestinationName, SourceName, Source2Name);
    break;
  case ARM_INS_VABS:
    AppendLine("%s = fabs%s(%s);", DestinationName,
               DestinationName[0] == 's' ? "f" : "", SourceName);
    break;
  case ARM_INS_VNEG:
    AppendLine("%s = -%s;", DestinationName, SourceName);
    break;
  case ARM_INS_VSQRT:
    AppendLine("%s = sqrt%s(%s);", DestinationName,
               DestinationName[0] == 's' ? "f" : "", SourceName);
    break;
  case ARM_INS_VMOV:
    AppendLine("%s = %s;", DestinationName, SourceName);
    break;
  case ARM_INS_VCMP:
  case ARM_INS_VCMPE:
    AppendLine("if (%s == %s) {", DestinationName, SourceName);
    AppendLine("    FpScr = (FPSCR & 0x0FFFFFFF) | 0x60000000;");
    AppendLine("} else if (%s < %s) {", DestinationName, SourceName);
    AppendLine("    FpScr = (FPSCR & 0x0FFFFFFF) | 0x80000000;");
    AppendLine("} else if (%s > %s) {", DestinationName, SourceName);
    AppendLine("    FpScr = (FPSCR & 0x0FFFFFFF) | 0x20000000;");
    AppendLine("} else {");
    AppendLine("    FpScr = (FPSCR & 0x0FFFFFFF) | 0x30000000;");
    AppendLine("}");
    break;
  case ARM_INS_VCVT:
  case ARM_INS_VCVTR:
    AppendLine("%s = (%s)%s;", DestinationName,
               DestinationName[0] == 's'   ? "float"
               : DestinationName[0] == 'd' ? "double"
                                           : "int",
               SourceName);
    break;
  case ARM_INS_VMRS:
    AppendLine("%s = FpScr;", DestinationName);
    break;
  case ARM_INS_VMSR:
    AppendLine("FpScr = %s;", DestinationName);
    break;
  default:
    return Ya3dsFail;
  }

  if (Condition) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

int ArmRecompileExclusive(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  const char *Condition = GetCondition(Arm);

  if (Condition) {
    AppendLine("if (%s) {", Condition);
  }

  switch (Instruction->id) {
  case ARM_INS_CLREX: {
    AppendLine("    ExclusiveMonitorClear();");
    break;
  }

  case ARM_INS_LDREX:
  case ARM_INS_LDREXB:
  case ARM_INS_LDREXH: {
    cs_arm_op *Destination = DestinationOperand(Arm);
    cs_arm_op *Memory = SourceOperand(Arm, 1);

    const char *DestinationName = RegisterName(Destination);
    const char *BaseName = RegisterName(Operand(Arm, 1));

    int Size = Instruction->id == ARM_INS_LDREXB   ? 1
               : Instruction->id == ARM_INS_LDREXH ? 2
                                                   : 4;

    int Offset = Memory->mem.disp;

    if (Memory->subtracted) {
      Offset = -Offset;
    }

    AppendLine("uint32_t Address = %s + %d;", BaseName, Offset);
    AppendLine("ExclusiveMonitorLoad(Address, %d);", Size);

    if (Size == 1) {
      AppendLine("%s = MemoryRead8(Address);", DestinationName);
    } else if (Size == 2) {
      AppendLine("%s = MemoryRead16(Address);", DestinationName);
    } else {
      AppendLine("%s = MemoryRead32(Address);", DestinationName);
    }

    break;
  }

  case ARM_INS_STREX:
  case ARM_INS_STREXB:
  case ARM_INS_STREXH: {
    cs_arm_op *Status = DestinationOperand(Arm);
    cs_arm_op *Value = SourceOperand(Arm, 1);
    cs_arm_op *Memory = SourceOperand(Arm, 2);

    const char *StatusName = RegisterName(Status);
    const char *ValueName = RegisterName(Value);
    const char *BaseName = cs_reg_name(Handle, Memory->mem.base);

    int Size = Instruction->id == ARM_INS_STREXB   ? 1
               : Instruction->id == ARM_INS_STREXH ? 2
                                                   : 4;

    int Offset = Memory->mem.disp;

    if (Memory->subtracted) {
      Offset = -Offset;
    }

    AppendLine("uint32_t Address = R[%s] + %d;", BaseName, Offset);
    AppendLine("%s = ExclusiveMonitorStore(Address, %d, R[%s]);", StatusName,
               Size, ValueName);

    break;
  }
  default:
    return Ya3dsFail;
  }

  if (Condition) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

static int ArmRecompileInstruction(cs_insn *Instruction) {
  AppendLine("// 0x%" PRIx64 " %s %s", Instruction->address,
             Instruction->mnemonic, Instruction->op_str);

  int Status = Ya3dsFail;

  switch (Instruction->id) {
  case ARM_INS_B:
  case ARM_INS_BL:
  case ARM_INS_BX:
  case ARM_INS_BLX:
    Status = ArmRecompileBranch(Instruction);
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
  case ARM_INS_LDRSHT:
    Status = ArmRecompileLoad(Instruction);
    break;
  case ARM_INS_STR:
  case ARM_INS_STRB:
  case ARM_INS_STRBT:
  case ARM_INS_STRD:
  case ARM_INS_STRH:
  case ARM_INS_STRHT:
  case ARM_INS_STRT:
    Status = ArmRecompileStore(Instruction);
    break;
  case ARM_INS_LDM:
  case ARM_INS_LDMDA:
  case ARM_INS_LDMDB:
  case ARM_INS_LDMIB:
  case ARM_INS_STM:
  case ARM_INS_STMDA:
  case ARM_INS_STMDB:
  case ARM_INS_STMIB:
  case ARM_INS_PUSH:
  case ARM_INS_POP:
    Status = ArmRecompileMultipleLoadStore(Instruction);
    break;
  case ARM_INS_CMP:
  case ARM_INS_CMN:
  case ARM_INS_TST:
  case ARM_INS_TEQ:
    Status = ArmRecompileCompare(Instruction);
    break;
  case ARM_INS_CDP:
  case ARM_INS_LDC:
  case ARM_INS_LDCL:
  case ARM_INS_LDC2:
  case ARM_INS_LDC2L:
  case ARM_INS_MCR:
  case ARM_INS_MCRR:
  case ARM_INS_MRC:
  case ARM_INS_MRRC:
  case ARM_INS_STC:
  case ARM_INS_STC2:
    Status = ArmRecompileCoprocessor(Instruction);
    break;
  case ARM_INS_NOP:
  case ARM_INS_HINT:
  case ARM_INS_WFE:
  case ARM_INS_WFI:
  case ARM_INS_SEV:
    Status = ArmRecompileSystem(Instruction);
    break;
  case ARM_INS_CLZ:
    Status = ArmRecompileBitOperation(Instruction);
    break;
  case ARM_INS_SWP:
  case ARM_INS_SWPB:
    Status = ArmRecompileSwap(Instruction);
    break;
  case ARM_INS_QADD:
  case ARM_INS_QSUB:
  case ARM_INS_QDADD:
  case ARM_INS_QDSUB:
    Status = ArmRecompileQArithmetic(Instruction);
    break;
  case ARM_INS_PLD:
    Status = ArmRecompilePreload(Instruction);
    break;
  case ARM_INS_DMB:
  case ARM_INS_DSB:
  case ARM_INS_ISB:
    Status = ArmRecompileMemoryBarrier(Instruction);
    break;
  case ARM_INS_BKPT:
  case ARM_INS_SVC:
  case ARM_INS_UDF:
    Status = ArmRecompileException(Instruction);
    break;
  case ARM_INS_LDREX:
  case ARM_INS_LDREXB:
  case ARM_INS_LDREXH:
  case ARM_INS_LDREXD:
  case ARM_INS_STREX:
  case ARM_INS_STREXB:
  case ARM_INS_STREXH:
  case ARM_INS_STREXD:
  case ARM_INS_CLREX:
    Status = ArmRecompileExclusive(Instruction);
    break;
  case ARM_INS_MOV:
  case ARM_INS_AND:
  case ARM_INS_EOR:
  case ARM_INS_ORR:
  case ARM_INS_BIC:
  case ARM_INS_MVN:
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
  case ARM_INS_LSL:
  case ARM_INS_LSR:
  case ARM_INS_ASR:
  case ARM_INS_ROR:
  case ARM_INS_RRX:
    Status = ArmRecompileDataProcess(Instruction);
    break;

  case ARM_INS_VLDR:
  case ARM_INS_VSTR:
  case ARM_INS_VADD:
  case ARM_INS_VSUB:
  case ARM_INS_VMUL:
  case ARM_INS_VDIV:
  case ARM_INS_VMLA:
  case ARM_INS_VMLS:
  case ARM_INS_VNMLA:
  case ARM_INS_VNMLS:
  case ARM_INS_VNMUL:
  case ARM_INS_VABS:
  case ARM_INS_VNEG:
  case ARM_INS_VSQRT:
  case ARM_INS_VMOV:
  case ARM_INS_VCMP:
  case ARM_INS_VCMPE:
  case ARM_INS_VCVT:
  case ARM_INS_VCVTR:
  case ARM_INS_VMRS:
  case ARM_INS_VMSR:
    Status = ArmRecompileVfp(Instruction);
    break;

  case ARM_INS_SADD8:
  case ARM_INS_SADD16:
  case ARM_INS_SASX:
  case ARM_INS_SSAX:
  case ARM_INS_SSUB8:
  case ARM_INS_SSUB16:
  case ARM_INS_QADD8:
  case ARM_INS_QADD16:
  case ARM_INS_QASX:
  case ARM_INS_QSAX:
  case ARM_INS_QSUB8:
  case ARM_INS_QSUB16:
  case ARM_INS_SHADD8:
  case ARM_INS_SHADD16:
  case ARM_INS_SHASX:
  case ARM_INS_SHSAX:
  case ARM_INS_SHSUB8:
  case ARM_INS_SHSUB16:
  case ARM_INS_UADD8:
  case ARM_INS_UADD16:
  case ARM_INS_UASX:
  case ARM_INS_USAX:
  case ARM_INS_USUB8:
  case ARM_INS_USUB16:
  case ARM_INS_UQADD8:
  case ARM_INS_UQADD16:
  case ARM_INS_UQASX:
  case ARM_INS_UQSAX:
  case ARM_INS_UQSUB8:
  case ARM_INS_UQSUB16:
  case ARM_INS_UHADD8:
  case ARM_INS_UHADD16:
  case ARM_INS_UHASX:
  case ARM_INS_UHSAX:
  case ARM_INS_UHSUB8:
  case ARM_INS_UHSUB16:
  case ARM_INS_SSAT:
  case ARM_INS_USAT:
  case ARM_INS_SSAT16:
  case ARM_INS_USAT16:
    Status = ArmRecompileDspArithmetic(Instruction);
    break;

  case ARM_INS_SMLABB:
  case ARM_INS_SMLABT:
  case ARM_INS_SMLATB:
  case ARM_INS_SMLATT:
  case ARM_INS_SMLALBB:
  case ARM_INS_SMLALBT:
  case ARM_INS_SMLALTB:
  case ARM_INS_SMLALTT:
  case ARM_INS_SMLAWB:
  case ARM_INS_SMLAWT:
  case ARM_INS_SMULBB:
  case ARM_INS_SMULBT:
  case ARM_INS_SMULTB:
  case ARM_INS_SMULTT:
  case ARM_INS_SMULWB:
  case ARM_INS_SMULWT:
  case ARM_INS_SMLAD:
  case ARM_INS_SMLADX:
  case ARM_INS_SMLSD:
  case ARM_INS_SMLSDX:
  case ARM_INS_SMLALD:
  case ARM_INS_SMLALDX:
  case ARM_INS_SMLSLD:
  case ARM_INS_SMLSLDX:
  case ARM_INS_SMUAD:
  case ARM_INS_SMUADX:
  case ARM_INS_SMUSD:
  case ARM_INS_SMUSDX:
  case ARM_INS_SMMLA:
  case ARM_INS_SMMLAR:
  case ARM_INS_SMMLS:
  case ARM_INS_SMMLSR:
  case ARM_INS_SMMUL:
  case ARM_INS_SMMULR:
  case ARM_INS_USAD8:
  case ARM_INS_USADA8:
    Status = ArmRecompileDspMultiply(Instruction);
    break;

  case ARM_INS_PKHBT:
  case ARM_INS_PKHTB:
  case ARM_INS_SEL:
  case ARM_INS_REV:
  case ARM_INS_REV16:
  case ARM_INS_REVSH:
  case ARM_INS_SXTB:
  case ARM_INS_SXTH:
  case ARM_INS_SXTB16:
  case ARM_INS_UXTB:
  case ARM_INS_UXTH:
  case ARM_INS_UXTB16:
    Status = ArmRecompileDspMedia(Instruction);
    break;

  default:
    LogError("Unsupported instruction: %s %s", Instruction->mnemonic,
             Instruction->op_str);
    Status = Ya3dsFail;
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
