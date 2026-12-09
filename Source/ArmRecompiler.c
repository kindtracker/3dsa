#include "Ya3ds.h"
#include <capstone/arm.h>
#include <capstone/capstone.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>

/*
 * Architecture:
 *   -march=armv6k
 *   -mtune=mpcore
 *   -mfloat-abi=hard
 *   -mtp=soft
 *
 * Instruction Set:
 *   ARM (A32) only.
 *
 * Instructions:
 *
 *   Data Processing (ArmRecompileDataProcess):
 *     ADC:  Implemented (Not tested)
 *     ADD:  Implemented (Not tested)
 *     AND:  Implemented (Not tested)
 *     BIC:  Implemented (Not tested)
 *     EOR:  Implemented (Not tested)
 *     MOV:  Implemented (Not tested)
 *     MVN:  Implemented (Not tested)
 *     ORR:  Implemented (Not tested)
 *     RSB:  Implemented (Not tested)
 *     RSC:  Implemented (Not tested)
 *     SBC:  Implemented (Not tested)
 *     SUB:  Implemented (Not tested)
 *     MUL:   Implemented (Not tested)
 *     MLA:   Implemented (Not tested)
 *     UMULL: Implemented (Not tested)
 *     UMLAL: Implemented (Not tested)
 *     SMULL: Implemented (Not tested)
 *     SMLAL: Implemented (Not tested)
 *     LSL: Implemented (Not tested)
 *     LSR: Implemented (Not tested)
 *     ASR: Implemented (Not tested)
 *     ROR: Implemented (Not tested)
 *     RRX: Implemented (Not tested)
 *
 *   Comparisons (ArmRecompileCompare):
 *     CMP: Implemented (Not tested)
 *     CMN: Implemented (Not tested)
 *     TST: Implemented (Not tested)
 *     TEQ: Implemented (Not tested)
 *
 *   Branching (ArmRecompileBranch):
 *     B:   Implemented (Not tested)
 *     BL:  Implemented (Not tested)
 *     BX:  Implemented (Not tested)
 *     BLX: Implemented (Not tested)
 *
 *   Load (ArmRecompileLoad):
 *     LDR:   Implemented (Not tested)
 *     LDRB:  Implemented (Not tested)
 *     LDRBT: Implemented (Not tested)
 *     LDRD:  Implemented (Not tested)
 *     LDRH:  Implemented (Not tested)
 *     LDRSB: Implemented (Not tested)
 *     LDRSBT: Implemented (Not tested)
 *     LDRSH: Implemented (Not tested)
 *     LDRSHT: Implemented (Not tested)
 *     LDRT:  Implemented (Not tested)
 *
 *   Store (ArmRecompileStore):
 *     STR:   Implemented (Not tested)
 *     STRB:  Implemented (Not tested)
 *     STRBT: Implemented (Not tested)
 *     STRD:  Implemented (Not tested)
 *     STRH:  Implemented (Not tested)
 *     STRHT: Implemented (Not tested)
 *     STRT:  Implemented (Not tested)
 *
 *   Multiple Load/Store (ArmRecompileMultipleLoadStore):
 *     LDM: Implemented (Not tested)
 *     STM: Implemented (Not tested)
 *     PUSH: Implemented (Not tested)
 *     POP:  Implemented (Not tested)
 *
 *   Swap (ArmRecompileSwap):
 *     SWP:  Not implemented
 *     SWPB: Not implemented
 *
 *   Status Registers (ArmRecompileStatus):
 *     MRS: Not implemented
 *     MSR: Not implemented
 *
 *   Conditional Execution (ArmRecompileConditional):
 *     Condition evaluation: Partially implemented
 *     Conditional instructions: Partially implemented
 *
 *   Saturating Arithmetic (ArmRecompileQArithmetic):
 *     QADD:  Not implemented
 *     QDADD: Not implemented
 *     QSUB:  Not implemented
 *     QDSUB: Not implemented
 *
 *   DSP Multiply (ArmRecompileDspMultiply):
 *     SMLAxy:  Not implemented
 *     SMLAWy:  Not implemented
 *     SMULxy:  Not implemented
 *     SMULWy:  Not implemented
 *     SMLALxy: Not implemented
 *
 *   DSP / Parallel Arithmetic (ArmRecompileDspArithmetic):
 *     SADD16: Implemented (Not tested)
 *     SADD8:  Implemented (Not tested)
 *     SASX:   Implemented (Not tested)
 *     SSAX:   Implemented (Not tested)
 *     SSUB16: Implemented (Not tested)
 *     SSUB8:  Implemented (Not tested)
 *     UADD16: Implemented (Not tested)
 *     UADD8:  Implemented (Not tested)
 *     UASX:   Implemented (Not tested)
 *     USAX:   Implemented (Not tested)
 *     USUB16: Implemented (Not tested)
 *     USUB8:  Implemented (Not tested)
 *     QADD16: Implemented (Not tested)
 *     QADD8:  Implemented (Not tested)
 *     QASX:   Implemented (Not tested)
 *     QSAX:   Implemented (Not tested)
 *     QSUB16: Implemented (Not tested)
 *     QSUB8:  Implemented (Not tested)
 *     UQADD16: Implemented (Not tested)
 *     UQADD8:  Implemented (Not tested)
 *     UQASX:   Implemented (Not tested)
 *     UQSAX:   Implemented (Not tested)
 *     UQSUB16: Implemented (Not tested)
 *     UQSUB8:  Implemented (Not tested)
 *     SHADD16: Implemented (Not tested)
 *     SHADD8:  Implemented (Not tested)
 *     SHASX:   Implemented (Not tested)
 *     SHSAX:   Implemented (Not tested)
 *     SHSUB16: Implemented (Not tested)
 *     SHSUB8:  Implemented (Not tested)
 *     UHADD16: Implemented (Not tested)
 *     UHADD8:  Implemented (Not tested)
 *     UHASX:   Implemented (Not tested)
 *     UHSAX:   Implemented (Not tested)
 *     UHSUB16: Implemented (Not tested)
 *     UHSUB8:  Implemented (Not tested)
 *
 *   DSP / Media (ArmRecompileDspMedia):
 *     PKHBT:  Not implemented
 *     PKHTB:  Not implemented
 *     REV:    Not implemented
 *     REV16:  Not implemented
 *     REVSH:  Not implemented
 *     SEL:    Not implemented
 *     SSAT:   Not implemented
 *     SSAT16: Not implemented
 *     USAT:   Not implemented
 *     USAT16: Not implemented
 *     USAD8:  Not implemented
 *     USADA8: Not implemented
 *
 *   Signed / Unsigned Extensions (ArmRecompileExtend):
 *     SXTB:  Not implemented
 *     SXTH:  Not implemented
 *     SXTB16: Not implemented
 *     SXTH:  Not implemented
 *     UXTB:  Not implemented
 *     UXTH:  Not implemented
 *     UXTB16: Not implemented
 *
 *   Bit Operations (ArmRecompileBitOperation):
 *     CLZ: Not implemented
 *
 *   Preload (ArmRecompilePreload):
 *     PLD: Not implemented
 *
 *   Coprocessor (ArmRecompileCoprocessor):
 *     CDP:   Not implemented
 *     LDC:   Not implemented
 *     LDC2:  Not implemented
 *     MCR:   Not implemented
 *     MCRR:  Not implemented
 *     MRC:   Not implemented
 *     MRRC:  Not implemented
 *     STC:   Not implemented
 *     STC2:  Not implemented
 *
 *   Synchronization (ArmRecompileSynchronization):
 *     LDREX:  Not implemented
 *     STREX:  Not implemented
 *     LDREXB: Not implemented
 *     STREXB: Not implemented
 *     LDREXH: Not implemented
 *     STREXH: Not implemented
 *     LDREXD: Not implemented
 *     STREXD: Not implemented
 *     CLREX:  Not implemented
 *
 *   Memory Barriers (ArmRecompileMemoryBarrier):
 *     DMB: Not implemented
 *     DSB: Not implemented
 *     ISB: Not implemented
 *
 *   System (ArmRecompileSystem):
 *     CPS:    Not implemented
 *     SETEND: Not implemented
 *     WFE:    Not implemented
 *     WFI:    Not implemented
 *     SEV:    Not implemented
 *     NOP:    Not implemented
 *
 *   Exceptions / Debug (ArmRecompileException):
 *     BKPT: Not implemented
 *     SVC:  Not implemented
 *     UDF:  Not implemented
 *
 *   Return From Exception (ArmRecompileExceptionReturn):
 *     RFE: Not implemented
 *
 *   Store Return State (ArmRecompileStoreReturnState):
 *     SRS: Not implemented
 *
 */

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
    Condition = "cpsr.C && !Cpsr.Z";
    break;
  case ARM_CC_LS:
    Condition = "!cpsr.C || Cpsr.Z";
    break;
  case ARM_CC_GE:
    Condition = "cpsr.N == Cpsr.V";
    break;
  case ARM_CC_LT:
    Condition = "cpsr.N != Cpsr.V";
    break;
  case ARM_CC_GT:
    Condition = "!cpsr.Z && Cpsr.N == Cpsr.V";
    break;
  case ARM_CC_LE:
    Condition = "cpsr.Z || Cpsr.N != Cpsr.V";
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

  RequireCount(Arm, 1);

  cs_arm_op *Destination = DestinationOperand(Arm);
  char DestinationName[64];

  bool IsExchange =
      Instruction->id == ARM_INS_BX || Instruction->id == ARM_INS_BLX;

  if (IsExchange && IsRegister(Destination)) {
    const char *Name = RegisterName(Destination);
    Require(Name != NULL);

    snprintf(DestinationName, sizeof(DestinationName), "%s", Name);
  } else {
    RequireType(Destination, ARM_OP_IMM);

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

static int ArmRecompileLdcLvVs(cs_insn *Instruction) {
  AppendLine("// Not implemented");
  return Ya3dsOk;
}

static int ArmRecompileLoad(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  int IsDouble = Instruction->id == ARM_INS_LDRD;

  RequireMinCount(Arm, IsDouble ? 3 : 2);

  cs_arm_op *Destination = Operand(Arm, 0);
  cs_arm_op *Memory = Operand(Arm, IsDouble ? 2 : 1);

  RequireType(Destination, ARM_OP_REG);
  RequireType(Memory, ARM_OP_MEM);

  if (IsDouble) {
    RequireType(Operand(Arm, 1), ARM_OP_REG);
  }

  const char *DestinationName = RegisterName(Destination);
  const char *BaseName = cs_reg_name(Handle, Memory->mem.base);

  Require(BaseName != NULL);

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
    RequireType(DestinationHigh, ARM_OP_REG);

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

  RequireCount(Arm, IsDouble ? 3 : 2);

  cs_arm_op *Source1 = Operand(Arm, 0);
  cs_arm_op *Source2 = IsDouble ? Operand(Arm, 1) : NULL;
  cs_arm_op *Memory = Operand(Arm, IsDouble ? 2 : 1);

  RequireType(Source1, ARM_OP_REG);
  RequireType(Memory, ARM_OP_MEM);

  if (IsDouble) {
    RequireType(Source2, ARM_OP_REG);
  }

  const char *Source1Name = RegisterName(Source1);
  const char *Source2Name = IsDouble ? RegisterName(Source2) : NULL;
  const char *BaseName = cs_reg_name(Handle, Memory->mem.base);

  Require(Source1Name != NULL);
  Require(BaseName != NULL);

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
    Require(Source2Name != NULL);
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

  RequireMinCount(Arm, IsStack ? 1 : 2);

  cs_arm_op *Base = IsStack ? NULL : Operand(Arm, 0);

  if (!IsStack) {
    RequireType(Base, ARM_OP_REG);
  }

  int RegisterCount = Arm->op_count - FirstRegister;

  Require(RegisterCount > 0);

  const char *BaseName = IsStack ? "sp" : RegisterName(Base);

  Require(BaseName != NULL);

  int Writeback = IsStack || Arm->writeback;
  int Delta = (Increment ? 1 : -1) * RegisterCount * 4;

  if (Writeback && !IsStack) {
    for (int i = FirstRegister; i < Arm->op_count; i++) {
      cs_arm_op *Register = Operand(Arm, i);

      RequireType(Register, ARM_OP_REG);
      Require(Register->reg != Base->reg);
    }
  }

  const char *Condition = GetCondition(Arm);

  if (Condition != NULL) {
    AppendLine("if (%s) {", Condition);
  }

  for (int i = 0; i < RegisterCount; i++) {
    cs_arm_op *Register = Operand(Arm, FirstRegister + i);

    RequireType(Register, ARM_OP_REG);

    const char *RegisterNameValue = RegisterName(Register);
    Require(RegisterNameValue != NULL);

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

  RequireCount(Arm, 2);

  cs_arm_op *Operand1 = Operand(Arm, 0);
  cs_arm_op *Operand2 = Operand(Arm, 1);

  RequireType(Operand1, ARM_OP_REG);
  RequireTypes(Operand2, ARM_OP_REG, ARM_OP_IMM);

  const char *Operand1Name = RegisterName(Operand1);
  Require(Operand1Name != NULL);

  char Operand2Name[64];

  if (IsImmediate(Operand2)) {
    snprintf(Operand2Name, sizeof(Operand2Name), "0x%x",
             (uint32_t)Operand2->imm);
  } else {
    const char *Name = RegisterName(Operand2);
    Require(Name != NULL);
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
  AppendLine("Cpsr.Z = (Result == 0);");

  if (Condition != NULL) {
    AppendLine("}");
  }

  return Ya3dsOk;
}

static int ArmRecompileBitOperator(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  RequireCount(Arm, 2);

  cs_arm_op *Destination = Operand(Arm, 0);
  cs_arm_op *Source = Operand(Arm, 1);

  RequireType(Destination, ARM_OP_REG);
  RequireType(Source, ARM_OP_REG);

  const char *DestinationName = RegisterName(Destination);
  Require(DestinationName != NULL);

  const char *SourceName = RegisterName(Source);
  Require(SourceName != NULL);

  switch (Instruction->id) {
  case ARM_INS_CLZ:
    AppendLine("%s = CountLeadingZeros(%s);", DestinationName, SourceName);
    break;
  default:
    return Ya3dsFail;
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

  RequireCount(Arm, Count);

  cs_arm_op *Destination = Operand(Arm, 0);
  cs_arm_op *Source1 = Operand(Arm, 1);
  cs_arm_op *Source2 = Operand(Arm, 2);

  RequireType(Destination, ARM_OP_REG);

  if (Instruction->id != ARM_INS_MOV && Instruction->id != ARM_INS_MVN) {
    RequireType(Source1, ARM_OP_REG);
  } else {
    RequireTypes(Source1, ARM_OP_REG, ARM_OP_IMM);
  }

  const char *DestinationName = RegisterName(Destination);
  Require(DestinationName != NULL);

  char Source1Name[64];

  if ((Instruction->id != ARM_INS_MOV && Instruction->id != ARM_INS_MVN) ||
      IsRegister(Source1)) {
    const char *Name = RegisterName(Source1);
    Require(Name != NULL);
    snprintf(Source1Name, sizeof(Source1Name), "%s", Name);
  }

  char Right[64];

  if (IsRegister(Source2) && Instruction->id != ARM_INS_MVN) {
    const char *Name = RegisterName(Source2);
    Require(Name != NULL);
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
    AppendLine("%s%s = %s + %s;", Prefix, DestinationName, Source1Name, Right);
  } else if (Instruction->id == ARM_INS_ADC) {
    AppendLine("%s%s = %s + %s + cpsr.C;", Prefix, DestinationName, Source1Name,
               Right);
  } else if (Instruction->id == ARM_INS_SUB) {
    AppendLine("%s%s = %s - %s;", Prefix, DestinationName, Source1Name, Right);
  } else if (Instruction->id == ARM_INS_SBC) {
    AppendLine("%s%s = %s - %s - !cpsr.C;", Prefix, DestinationName,
               Source1Name, Right);
  } else if (Instruction->id == ARM_INS_RSB) {
    AppendLine("%s%s = %s - %s;", Prefix, DestinationName, Right, Source1Name);
  } else if (Instruction->id == ARM_INS_RSC) {
    AppendLine("%s%s = %s - %s - !cpsr.C;", Prefix, DestinationName, Right,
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

static int ArmRecompileDspArithmetic(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  int Count = 3;
  bool IsParallel = false;
  bool IsSaturating = false;
  bool IsMultiply = false;
  bool IsLong = false;
  bool HasAccumulator = false;
  bool HasImmediate = false;
  bool IsDual = false;
  bool IsWordHalf = false;
  bool IsRounded = false;

  (void)IsParallel;
  (void)IsSaturating;
  (void)IsMultiply;
  (void)IsLong;
  (void)HasAccumulator;
  (void)HasImmediate;
  (void)IsDual;
  (void)IsWordHalf;
  (void)IsRounded;

  switch (Instruction->id) {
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
    IsParallel = true;
    break;

  case ARM_INS_QADD:
  case ARM_INS_QSUB:
  case ARM_INS_QDADD:
  case ARM_INS_QDSUB:
    IsSaturating = true;
    break;

  case ARM_INS_SSAT:
  case ARM_INS_SSAT16:
  case ARM_INS_USAT:
  case ARM_INS_USAT16:
    IsSaturating = true;
    HasImmediate = true;
    break;

  case ARM_INS_SMLABB:
  case ARM_INS_SMLABT:
  case ARM_INS_SMLATB:
  case ARM_INS_SMLATT:
  case ARM_INS_SMLAWB:
  case ARM_INS_SMLAWT:
  case ARM_INS_SMLAD:
  case ARM_INS_SMLADX:
  case ARM_INS_SMLSD:
  case ARM_INS_SMLSDX:
  case ARM_INS_SMMLA:
  case ARM_INS_SMMLAR:
  case ARM_INS_SMMLS:
  case ARM_INS_SMMLSR:
  case ARM_INS_USADA8:
    IsMultiply = true;
    HasAccumulator = true;
    Count = 4;
    break;

  case ARM_INS_SMLALBB:
  case ARM_INS_SMLALBT:
  case ARM_INS_SMLALTB:
  case ARM_INS_SMLALTT:
  case ARM_INS_SMLALD:
  case ARM_INS_SMLALDX:
  case ARM_INS_SMLSLD:
  case ARM_INS_SMLSLDX:
    IsMultiply = true;
    IsLong = true;
    Count = 4;
    break;

  case ARM_INS_SMULBB:
  case ARM_INS_SMULBT:
  case ARM_INS_SMULTB:
  case ARM_INS_SMULTT:
  case ARM_INS_SMULWB:
  case ARM_INS_SMULWT:
  case ARM_INS_SMUAD:
  case ARM_INS_SMUADX:
  case ARM_INS_SMUSD:
  case ARM_INS_SMUSDX:
  case ARM_INS_SMMUL:
  case ARM_INS_SMMULR:
  case ARM_INS_USAD8:
    IsMultiply = true;
    break;

  default:
    return Ya3dsFail;
  }

  RequireCount(Arm, Count);

  cs_arm_op *Destination = Operand(Arm, 0);
  RequireType(Destination, ARM_OP_REG);

  cs_arm_op *DestinationHigh = NULL;
  cs_arm_op *Source1 = NULL;
  cs_arm_op *Source2 = NULL;
  cs_arm_op *Accumulator = NULL;
  cs_arm_op *ImmediateOperand = NULL;

  if (HasImmediate) {
    ImmediateOperand = Operand(Arm, 1);
    Source1 = Operand(Arm, 2);

    RequireType(ImmediateOperand, ARM_OP_IMM);
    RequireType(Source1, ARM_OP_REG);
  } else if (IsLong) {
    DestinationHigh = Operand(Arm, 1);
    Source1 = Operand(Arm, 2);
    Source2 = Operand(Arm, 3);

    RequireType(DestinationHigh, ARM_OP_REG);
    RequireType(Source1, ARM_OP_REG);
    RequireType(Source2, ARM_OP_REG);
  } else {
    Source1 = Operand(Arm, 1);
    Source2 = Operand(Arm, 2);

    RequireType(Source1, ARM_OP_REG);
    RequireType(Source2, ARM_OP_REG);

    if (HasAccumulator) {
      Accumulator = Operand(Arm, 3);
      RequireType(Accumulator, ARM_OP_REG);
    }
  }

  const char *DestinationName = RegisterName(Destination);
  const char *DestinationHighName =
      IsLong ? RegisterName(DestinationHigh) : "NULL";
  const char *Source1Name = RegisterName(Source1);
  const char *Source2Name = Source2 ? RegisterName(Source2) : "0";
  const char *AccumulatorName = Accumulator ? RegisterName(Accumulator) : "0";

  Require(DestinationName != NULL);
  Require(Source1Name != NULL);

  if (Source2) {
    Require(Source2Name != NULL);
  }

  if (DestinationHigh) {
    Require(DestinationHighName != NULL);
  }

  if (Accumulator) {
    Require(AccumulatorName != NULL);
  }

  uint32_t Immediate = HasImmediate ? (uint32_t)ImmediateOperand->imm : 0;

  unsigned int ShiftType = Source2 ? Source2->shift.type : 0;
  unsigned int ShiftValue = Source2 ? Source2->shift.value : 0;

  const char *Condition = GetCondition(Arm);

  if (Condition != NULL) {
    AppendLine("if (%s) {", Condition);
  }

  AppendLine("DspArithmetic(%u, &%s, %s, %s, %s, %s, 0x%x, %u, %u, "
             "&cpsr.GE, &cpsr.Q);",
             Instruction->id, DestinationName, DestinationHighName, Source1Name,
             Source2Name, AccumulatorName, Immediate, ShiftType, ShiftValue);

  if (Condition != NULL) {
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
  case ARM_INS_LDC:
  case ARM_INS_LDCL:
  case ARM_INS_LDC2:
  case ARM_INS_LDC2L:
    Status = ArmRecompileLdcLvVs(Instruction);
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
  case ARM_INS_STM:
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
  case ARM_INS_CLZ:
    Status = ArmRecompileBitOperator(Instruction);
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
  case ARM_INS_NOP:
  case ARM_INS_HINT:
    Status = Ya3dsOk;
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
  case ARM_INS_QADD:
  case ARM_INS_QSUB:
  case ARM_INS_QDADD:
  case ARM_INS_QDSUB:
  case ARM_INS_SSAT:
  case ARM_INS_SSAT16:
  case ARM_INS_USAT:
  case ARM_INS_USAT16:
  case ARM_INS_SMLABB:
  case ARM_INS_SMLABT:
  case ARM_INS_SMLATB:
  case ARM_INS_SMLATT:
  case ARM_INS_SMLAWB:
  case ARM_INS_SMLAWT:
  case ARM_INS_SMLAD:
  case ARM_INS_SMLADX:
  case ARM_INS_SMLSD:
  case ARM_INS_SMLSDX:
  case ARM_INS_SMMLA:
  case ARM_INS_SMMLAR:
  case ARM_INS_SMMLS:
  case ARM_INS_SMMLSR:
  case ARM_INS_USADA8:
  case ARM_INS_SMLALBB:
  case ARM_INS_SMLALBT:
  case ARM_INS_SMLALTB:
  case ARM_INS_SMLALTT:
  case ARM_INS_SMLALD:
  case ARM_INS_SMLALDX:
  case ARM_INS_SMLSLD:
  case ARM_INS_SMLSLDX:
  case ARM_INS_SMULBB:
  case ARM_INS_SMULBT:
  case ARM_INS_SMULTB:
  case ARM_INS_SMULTT:
  case ARM_INS_SMULWB:
  case ARM_INS_SMULWT:
  case ARM_INS_SMUAD:
  case ARM_INS_SMUADX:
  case ARM_INS_SMUSD:
  case ARM_INS_SMUSDX:
  case ARM_INS_SMMUL:
  case ARM_INS_SMMULR:
  case ARM_INS_USAD8:
    Status = ArmRecompileDspArithmetic(Instruction);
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
