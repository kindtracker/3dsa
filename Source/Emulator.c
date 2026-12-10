#include "Emulator.h"
#include "Ya3ds.h"
#include <capstone/arm.h>
#include <capstone/capstone.h>
#include <stdint.h>
#include <stdio.h>

static CpuType *Cpu = NULL;
static csh *Handle = NULL;

#define Operand(Arm, Index) (&(Arm)->operands[Index])
#define DestinationOperand(Arm) Operand(Arm, 0)
#define SourceOperand(Arm, Index) Operand(Arm, Index)

#define IsRegister(Operand) ((Operand)->type == ARM_OP_REG)
#define IsImmediate(Operand) ((Operand)->type == ARM_OP_IMM)
#define IsMemory(Operand) ((Operand)->type == ARM_OP_MEM)
#define IsRegisterOrImmediate(Operand)                                         \
  (IsRegister(Operand) || IsImmediate(Operand))

#define Bit(Value, Index) (((Value) >> (Index)) & 1u)

static uint32_t CpuMemoryRead8(uint32_t Address) {
  uint8_t Result = *((uint8_t *)Cpu->Memory + Address);

  return Result;
}

static uint32_t CpuMemoryRead16(uint32_t Address) {
  uint16_t Result;
  memcpy(&Result, (uint8_t *)Cpu->Memory + Address, sizeof(Result));

  return Result;
}

static uint32_t CpuMemoryRead32(uint32_t Address) {
  uint32_t Result;
  memcpy(&Result, (uint8_t *)Cpu->Memory + Address, sizeof(Result));

  return Result;
}

static void CpuMemoryWrite8(uint32_t Address, uint8_t Value) {
  *((uint8_t *)Cpu->Memory + Address) = Value;
}

static void CpuMemoryWrite16(uint32_t Address, uint16_t Value) {
  memcpy((uint8_t *)Cpu->Memory + Address, &Value, sizeof(Value));
}

static void CpuMemoryWrite32(uint32_t Address, uint32_t Value) {
  memcpy((uint8_t *)Cpu->Memory + Address, &Value, sizeof(Value));
}

static int CpuRegisterIndex(arm_reg Register) {
  switch (Register) {
  case ARM_REG_R0:
    return 0;
  case ARM_REG_R1:
    return 1;
  case ARM_REG_R2:
    return 2;
  case ARM_REG_R3:
    return 3;
  case ARM_REG_R4:
    return 4;
  case ARM_REG_R5:
    return 5;
  case ARM_REG_R6:
    return 6;
  case ARM_REG_R7:
    return 7;
  case ARM_REG_R8:
    return 8;
  case ARM_REG_R9:
    return 9;
  case ARM_REG_R10:
    return 10;
  case ARM_REG_R11:
    return 11;
  case ARM_REG_R12:
    return 12;
  case ARM_REG_SP:
    return 13;
  case ARM_REG_LR:
    return 14;
  case ARM_REG_PC:
    return 15;
  default:
    return -1;
  }
}

static void CpuReadRegister(arm_reg Register, uint32_t *Result) {
  int Index = CpuRegisterIndex(Register);

  if (Index < 0 || Index >= 16) {
    LogError("Invalid register: %d", Index);
  }

  Index = Index % 16;

  *Result = Cpu->R[Index];
}

static void CpuWriteRegister(arm_reg Register, uint32_t Value) {
  int Index = CpuRegisterIndex(Register);

  if (Index < 0 || Index >= 16) {
    LogError("Invalid register: %d", Index);
  }

  Index = Index % 16;

  Cpu->R[Index] = Value;
}

static void CpuUpdateFlags(uint32_t Value) {
  Cpu->Cpsr &= ~(CpsrNegativeMask | CpsrZeroMask);

  if (Value & 0x80000000u) {
    Cpu->Cpsr |= CpsrNegativeMask;
  }

  if (Value == 0) {
    Cpu->Cpsr |= CpsrZeroMask;
  }
}

static void CpuUpdateArithmeticFlags(bool Carry, bool Overflow) {
  Cpu->Cpsr &= ~(CpsrCarryMask | CpsrOverflowMask);

  if (Carry) {
    Cpu->Cpsr |= CpsrCarryMask;
  }

  if (Overflow) {
    Cpu->Cpsr |= CpsrOverflowMask;
  }
}

static int CpuCheckCondition(arm_cc Condition) {
  int N = (Cpu->Cpsr & CpsrNegativeMask) != 0;
  int Z = (Cpu->Cpsr & CpsrZeroMask) != 0;
  int C = (Cpu->Cpsr & CpsrCarryMask) != 0;
  int V = (Cpu->Cpsr & CpsrOverflowMask) != 0;

  switch (Condition) {
  case ARM_CC_EQ:
    return Z;
  case ARM_CC_NE:
    return !Z;
  case ARM_CC_HS:
    return C;
  case ARM_CC_LO:
    return !C;
  case ARM_CC_MI:
    return N;
  case ARM_CC_PL:
    return !N;
  case ARM_CC_VS:
    return V;
  case ARM_CC_VC:
    return !V;
  case ARM_CC_HI:
    return C && !Z;
  case ARM_CC_LS:
    return !C || Z;
  case ARM_CC_GE:
    return N == V;
  case ARM_CC_LT:
    return N != V;
  case ARM_CC_GT:
    return !Z && N == V;
  case ARM_CC_LE:
    return Z || N != V;
  case ARM_CC_AL:
  case ARM_CC_INVALID:
    return 1;
  default:
    return 0;
  }
}

static int EmulatorReadOperand(cs_arm_op *Operand, uint32_t *Result) {
  if (IsImmediate(Operand)) {
    *Result = (uint32_t)Operand->imm;
    return Ya3dsOk;
  }

  if (!IsRegister(Operand)) {
    return Ya3dsFail;
  }

  CpuReadRegister(Operand->reg, Result);

  uint32_t Amount = Operand->shift.value;

  switch (Operand->shift.type) {
  case ARM_SFT_INVALID:
    break;

  case ARM_SFT_LSL:
    if (Amount >= 32) {
      *Result = 0;
    } else {
      *Result <<= Amount;
    }
    break;

  case ARM_SFT_LSR:
    if (Amount >= 32) {
      *Result = 0;
    } else {
      *Result >>= Amount;
    }
    break;

  case ARM_SFT_ASR:
    if (Amount >= 32) {
      *Result = (uint32_t)((int32_t)*Result < 0 ? -1 : 0);
    } else if (Amount != 0) {
      *Result = (uint32_t)((int32_t)*Result >> Amount);
    }
    break;

  case ARM_SFT_ROR:
    Amount %= 32;
    if (Amount != 0) {
      *Result = (*Result >> Amount) | (*Result << (32 - Amount));
    }
    break;

  case ARM_SFT_RRX: {
    uint32_t Carry = Bit(Cpu->Cpsr, 29);
    *Result = (Carry << 31) | (*Result >> 1);
    break;
  }

  default:
    return Ya3dsFail;
  }

  return Ya3dsOk;
}

static int EmulatorRunBranch(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;
  cs_arm_op *Destination = DestinationOperand(Arm);

  uint32_t Target = 0;

  switch (Instruction->id) {
  case ARM_INS_B:
    Target = (uint32_t)Destination->imm;
    Cpu->R[15] = Target;
    break;
  case ARM_INS_BL:
    Cpu->R[14] = Cpu->R[15] + 4;
    Cpu->R[15] = (uint32_t)Destination->imm;
    break;
  case ARM_INS_BX:
  case ARM_INS_BLX: {
    if (!IsRegister(Destination)) {
      return Ya3dsFail;
    }

    CpuReadRegister(Destination->reg, &Target);

    if (Instruction->id == ARM_INS_BLX) {
      Cpu->R[14] = Cpu->R[15] + 4;
    }

    Cpu->ThumbMode = (Target & 1u) != 0;
    Cpu->R[15] = Target & (Cpu->ThumbMode ? ~1u : ~3u);
    break;
  }

  default:
    LogError("Invalid instruction in EmulatorRunBranch at 0x%x: %s", Cpu->R[15],
             Instruction->mnemonic);
    LogError("Expected 'b', 'bl', 'bx', or 'blx'");
    return Ya3dsFail;
  }

  return Ya3dsOk;
}

static int EmulatorRunDataProcessing(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  cs_arm_op *Destination = DestinationOperand(Arm);
  cs_arm_op *Left = NULL;
  cs_arm_op *Right = NULL;

  uint32_t A = 0;
  uint32_t B = 0;
  uint32_t Result = 0;

  bool Carry = false;
  bool Overflow = false;

  if (Arm->op_count > 1) {
    Left = SourceOperand(Arm, 1);
  }

  if (Arm->op_count > 2) {
    Right = SourceOperand(Arm, 2);
  }

  switch (Instruction->id) {
  case ARM_INS_CMP:
  case ARM_INS_CMN:
  case ARM_INS_TST:
  case ARM_INS_TEQ:
    Destination = NULL;
    Left = SourceOperand(Arm, 0);
    Right = SourceOperand(Arm, 1);
    Arm->update_flags = true;
    break;
  }

  if (Left != NULL) {
    if (EmulatorReadOperand(Left, &A) != Ya3dsOk) {
      return Ya3dsFail;
    }
  }

  if (Right != NULL) {
    if (EmulatorReadOperand(Right, &B) != Ya3dsOk) {
      return Ya3dsFail;
    }
  }

  switch (Instruction->id) {
  case ARM_INS_MOV:
    Result = A;
    break;
  case ARM_INS_MVN:
    Result = ~A;
    break;
  case ARM_INS_AND:
    Result = A & B;
    break;
  case ARM_INS_EOR:
    Result = A ^ B;
    break;
  case ARM_INS_ORR:
    Result = A | B;
    break;
  case ARM_INS_BIC:
    Result = A & ~B;
    break;
  case ARM_INS_ADD: {
    uint64_t WideResult = (uint64_t)A + B;
    Result = (uint32_t)WideResult;

    Carry = (WideResult >> 32) != 0;
    Overflow = (~(A ^ B) & (A ^ Result) & 0x80000000u) != 0;

    break;
  }
  case ARM_INS_ADC: {
    uint32_t CarryIn = Bit(Cpu->Cpsr, 29);
    uint64_t WideResult = (uint64_t)A + B + CarryIn;
    Result = (uint32_t)WideResult;

    Carry = (WideResult >> 32) != 0;
    Overflow = (~(A ^ B) & (A ^ Result) & 0x80000000u) != 0;

    break;
  }
  case ARM_INS_SUB: {
    uint64_t Subtrahend = (uint64_t)B;
    Result = A - B;

    Carry = (uint64_t)A >= Subtrahend;
    Overflow = ((A ^ B) & (A ^ Result) & 0x80000000u) != 0;

    break;
  }
  case ARM_INS_SBC: {
    uint32_t BorrowIn = 1u - Bit(Cpu->Cpsr, 29);
    uint64_t Subtrahend = (uint64_t)B + BorrowIn;
    Result = A - (uint32_t)Subtrahend;

    Carry = (uint64_t)A >= Subtrahend;
    Overflow = ((A ^ B) & (A ^ Result) & 0x80000000u) != 0;

    break;
  }
  case ARM_INS_RSB:
    Result = B - A;
    break;
  case ARM_INS_RSC:
    Result = B - A - (1u - Bit(Cpu->Cpsr, 29));
    break;
  case ARM_INS_CMP:
    Result = A - B;
    break;
  case ARM_INS_CMN:
    Result = A + B;
    break;
  case ARM_INS_TST:
    Result = A & B;
    break;
  case ARM_INS_TEQ:
    Result = A ^ B;
    break;
  case ARM_INS_MUL:
    Result = A * B;
    break;
  case ARM_INS_MLA: {
    uint32_t Accumulator = 0;

    if (Arm->op_count != 4 ||
        EmulatorReadOperand(Operand(Arm, 3), &Accumulator) != Ya3dsOk) {
      return Ya3dsFail;
    }

    Result = A * B + Accumulator;
    break;
  }
  case ARM_INS_MLS: {
    uint32_t Accumulator = 0;

    if (Arm->op_count != 4 ||
        EmulatorReadOperand(Operand(Arm, 3), &Accumulator) != Ya3dsOk) {
      return Ya3dsFail;
    }

    Result = Accumulator - A * B;
    break;
  }
  case ARM_INS_UMULL:
  case ARM_INS_SMULL:
  case ARM_INS_UMLAL:
  case ARM_INS_SMLAL: {
    if (Arm->op_count != 4) {
      return Ya3dsFail;
    }

    cs_arm_op *High = Operand(Arm, 1);
    cs_arm_op *Rm = Operand(Arm, 2);
    cs_arm_op *Rs = Operand(Arm, 3);

    int LowIndex = CpuRegisterIndex(Destination->reg);
    int HighIndex = CpuRegisterIndex(High->reg);
    int RmIndex = CpuRegisterIndex(Rm->reg);
    int RsIndex = CpuRegisterIndex(Rs->reg);

    if (LowIndex < 0 || HighIndex < 0 || RmIndex < 0 || RsIndex < 0 ||
        LowIndex == HighIndex) {
      return Ya3dsFail;
    }

    uint64_t Accumulator =
        ((uint64_t)Cpu->R[HighIndex] << 32) | Cpu->R[LowIndex];

    uint64_t Product = 0;

    if (Instruction->id == ARM_INS_SMULL || Instruction->id == ARM_INS_SMLAL) {
      int64_t SignedProduct =
          (int64_t)(int32_t)Cpu->R[RmIndex] * (int64_t)(int32_t)Cpu->R[RsIndex];

      Product = (uint64_t)SignedProduct;
    } else {
      Product = (uint64_t)Cpu->R[RmIndex] * (uint64_t)Cpu->R[RsIndex];
    }

    if (Instruction->id == ARM_INS_UMLAL || Instruction->id == ARM_INS_SMLAL) {
      Product += Accumulator;
    }

    Cpu->R[LowIndex] = (uint32_t)Product;
    Cpu->R[HighIndex] = (uint32_t)(Product >> 32);

    return Ya3dsOk;
  }
  case ARM_INS_LSL:
    Result = A << (B & 31u);
    break;
  case ARM_INS_LSR:
    Result = A >> (B & 31u);
    break;
  case ARM_INS_ASR:
    Result = (uint32_t)((int32_t)A >> (B & 31u));
    break;
  case ARM_INS_ROR: {
    uint32_t Amount = B & 31u;

    if (Amount == 0) {
      Result = A;
    } else {
      Result = (A >> Amount) | (A << (32 - Amount));
    }
    break;
  }
  case ARM_INS_RRX:
    Result = (Bit(Cpu->Cpsr, 29) << 31) | (A >> 1);
    break;

  default:
    LogError("Invalid instruction in EmulatorRunDataProcessing: %s",
             Instruction->mnemonic);
    return Ya3dsFail;
  }

  if (Destination) {
    CpuWriteRegister(Destination->reg, Result);
  }

  if (Arm->update_flags) {
    CpuUpdateFlags(Result);
    CpuUpdateArithmeticFlags(Carry, Overflow);
  }

  return Ya3dsOk;
}

static int EmulatorRunSystem(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;
  (void)Arm;

  switch (Instruction->id) {
  case ARM_INS_NOP:
  case ARM_INS_HINT:
  case ARM_INS_WFI:
  case ARM_INS_WFE:
  case ARM_INS_SEV:
  case ARM_INS_DMB:
  case ARM_INS_DSB:
  case ARM_INS_ISB:
    break;
  default:
    LogError("Invalid instruction in EmulatorRunSystem: %s",
             Instruction->mnemonic);
    LogError(
        "Expected 'nop', 'hint', 'wfi', 'wfe', 'sev', 'dmb', 'dsb', or 'isb'");
    return Ya3dsFail;
  }

  return Ya3dsOk;
}

static int EmulatorRunLoad(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  cs_arm_op *Destination = DestinationOperand(Arm);
  cs_arm_op *SourceOp = SourceOperand(Arm, 1);

  uint32_t Address = 0;
  uint32_t Result = 0;

  if (Instruction->id != ARM_INS_LDRD) {
    if (IsImmediate(SourceOp)) {
      Address = (uint32_t)SourceOp->imm;
    } else if (IsRegister(SourceOp)) {
      CpuReadRegister(SourceOp->reg, &Address);
    } else if (IsMemory(SourceOp)) {
      CpuReadRegister(SourceOp->mem.base, &Address);

      if (SourceOp->mem.base == ARM_REG_PC) {
        Address += 8;
      }

      Address += SourceOp->mem.disp;
    } else {
      return Ya3dsFail;
    }
  }

  switch (Instruction->id) {
  case ARM_INS_LDR:
  case ARM_INS_LDRT:
    Result = CpuMemoryRead32(Address);
    break;
  case ARM_INS_LDRB:
  case ARM_INS_LDRBT:
    Result = CpuMemoryRead8(Address);
    break;
  case ARM_INS_LDRH:
  case ARM_INS_LDRHT:
    Result = CpuMemoryRead16(Address);
    break;
  case ARM_INS_LDRSB:
  case ARM_INS_LDRSBT:
    Result = (uint32_t)(int32_t)(int8_t)CpuMemoryRead8(Address);
    break;
  case ARM_INS_LDRSH:
  case ARM_INS_LDRSHT:
    Result = (uint32_t)(int32_t)(int16_t)CpuMemoryRead16(Address);
    break;
  case ARM_INS_LDRD: {
    cs_arm_op *Destination2 = Operand(Arm, 1);
    SourceOp = SourceOperand(Arm, 2);

    if (IsImmediate(SourceOp)) {
      Address = (uint32_t)SourceOp->imm;
    } else if (IsRegister(SourceOp)) {
      CpuReadRegister(SourceOp->reg, &Address);
    } else if (IsMemory(SourceOp)) {
      CpuReadRegister(SourceOp->mem.base, &Address);
      Address += SourceOp->mem.disp;
    } else {
      return Ya3dsFail;
    }

    uint32_t Result1 = CpuMemoryRead32(Address);
    uint32_t Result2 = CpuMemoryRead32(Address + 4);

    CpuWriteRegister(Destination->reg, Result1);
    CpuWriteRegister(Destination2->reg, Result2);

    return Ya3dsOk;
  }
  default:
    LogError("Invalid instruction in EmulatorRunLoad: %s",
             Instruction->mnemonic);
    LogError("Expected 'ldr', 'ldrt', 'ldrb', 'ldrbt', 'ldrh', 'ldrht', "
             "'ldrsb', 'ldrsbt', 'ldrsh', 'ldrsht', or 'ldrd'");
    return Ya3dsFail;
  }

  CpuWriteRegister(Destination->reg, Result);

  return Ya3dsOk;
}

static int EmulatorRunStore(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  bool IsDouble = Instruction->id == ARM_INS_STRD;

  cs_arm_op *Source1 = Operand(Arm, 0);
  cs_arm_op *Source2 = IsDouble ? Operand(Arm, 1) : NULL;
  cs_arm_op *Memory = Operand(Arm, IsDouble ? 2 : 1);

  uint32_t Address = 0;
  uint32_t Value1 = 0;
  uint32_t Value2 = 0;

  CpuReadRegister(Memory->mem.base, &Address);

  if (Memory->mem.base == ARM_REG_PC) {
    Address += 8;
  }

  Address += Memory->mem.disp;

  CpuReadRegister(Source1->reg, &Value1);

  switch (Instruction->id) {
  case ARM_INS_STR:
  case ARM_INS_STRT:
    CpuMemoryWrite32(Address, Value1);
    break;
  case ARM_INS_STRB:
  case ARM_INS_STRBT:
    CpuMemoryWrite8(Address, (uint8_t)Value1);
    break;
  case ARM_INS_STRH:
  case ARM_INS_STRHT:
    CpuMemoryWrite16(Address, (uint16_t)Value1);
    break;
  case ARM_INS_STRD: {
    CpuReadRegister(Source2->reg, &Value2);

    CpuMemoryWrite32(Address, Value1);
    CpuMemoryWrite32(Address + 4, Value2);
    break;
  }

  default:
    LogError("Invalid instruction in EmulatorRunStore: %s",
             Instruction->mnemonic);
    LogError("Expected 'str', 'strt', 'strb', 'strbt', 'strh', 'strht', "
             "or 'strd'");
    return Ya3dsFail;
  }

  return Ya3dsOk;
}

static int EmulatorRunLoadStore(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  bool IsLoad = false;
  bool IsStack = false;
  bool Increment = true;
  bool Before = false;

  arm_reg BaseRegister = ARM_REG_INVALID;
  uint8_t RegisterStart = 1;

  switch (Instruction->id) {
  case ARM_INS_LDM:
    IsLoad = true;
    break;
  case ARM_INS_LDMDA:
    IsLoad = true;
    Increment = false;
    break;
  case ARM_INS_LDMDB:
    IsLoad = true;
    Increment = false;
    Before = true;
    break;
  case ARM_INS_LDMIB:
    IsLoad = true;
    Before = true;
    break;
  case ARM_INS_STM:
    break;
  case ARM_INS_STMDA:
    Increment = false;
    break;
  case ARM_INS_STMDB:
    Increment = false;
    Before = true;
    break;
  case ARM_INS_STMIB:
    Before = true;
    break;
  case ARM_INS_PUSH:
    IsStack = true;
    Increment = false;
    Before = true;
    RegisterStart = 0;
    BaseRegister = ARM_REG_SP;
    break;
  case ARM_INS_POP:
    IsLoad = true;
    IsStack = true;
    RegisterStart = 0;
    BaseRegister = ARM_REG_SP;
    break;
  default:
    LogError("Invalid instruction in EmulatorRunLoadStore: %s",
             Instruction->mnemonic);
    LogError("Expected 'ldm', 'ldmda', 'ldmdb', 'ldmib', 'stm', "
             "'stmda', 'stmdb', 'stmib', 'push', or 'pop'");
    return Ya3dsFail;
  }

  if (Arm->usermode || Arm->op_count <= RegisterStart) {
    return Ya3dsFail;
  }

  if (!IsStack) {
    cs_arm_op *Base = Operand(Arm, 0);

    if (!IsRegister(Base) || Base->reg == ARM_REG_PC) {
      return Ya3dsFail;
    }

    BaseRegister = Base->reg;
  }

  arm_reg Registers[16];
  uint32_t RegisterCount = 0;

  for (uint32_t i = RegisterStart; i < Arm->op_count; i++) {
    cs_arm_op *OperandOp = Operand(Arm, i);

    if (!IsRegister(OperandOp) || RegisterCount >= 16) {
      return Ya3dsFail;
    }

    if (CpuRegisterIndex(OperandOp->reg) < 0) {
      return Ya3dsFail;
    }

    Registers[RegisterCount++] = OperandOp->reg;
  }

  for (uint32_t i = 0; i < RegisterCount; i++) {
    for (uint32_t j = i + 1; j < RegisterCount; j++) {
      if (CpuRegisterIndex(Registers[j]) < CpuRegisterIndex(Registers[i])) {
        arm_reg Temporary = Registers[i];
        Registers[i] = Registers[j];
        Registers[j] = Temporary;
      }
    }
  }

  uint32_t BaseAddress = 0;
  CpuReadRegister(BaseRegister, &BaseAddress);

  uint32_t Address = BaseAddress;
  uint32_t Offset = RegisterCount * 4;

  if (Increment) {
    if (Before) {
      Address += 4;
    }
  } else {
    Address -= Offset;

    if (!Before) {
      Address += 4;
    }
  }

  for (uint32_t i = 0; i < RegisterCount; i++) {
    if (IsLoad) {
      uint32_t Value = CpuMemoryRead32(Address);

      if (Registers[i] == ARM_REG_PC) {
        Cpu->ThumbMode = (Value & 1u) != 0;
        Cpu->R[15] = Value & (Cpu->ThumbMode ? ~1u : ~3u);
      } else {
        CpuWriteRegister(Registers[i], Value);
      }
    } else {
      uint32_t Value = 0;

      CpuReadRegister(Registers[i], &Value);

      if (Registers[i] == ARM_REG_PC) {
        Value = Cpu->R[15] + 12;
      }

      CpuMemoryWrite32(Address, Value);
    }

    Address += 4;
  }

  if (IsStack || Arm->writeback) {
    uint32_t UpdatedAddress =
        Increment ? BaseAddress + Offset : BaseAddress - Offset;

    CpuWriteRegister(BaseRegister, UpdatedAddress);
  }

  return Ya3dsOk;
}

static int EmulatorRunInstruction(void) {
  uint32_t Code = CpuMemoryRead32(Cpu->R[15]);
  cs_insn *Instruction = NULL;

  if (Cpu->ThumbMode) {
    LogFatal("Cpu is in thumb mode");
    return Ya3dsFail;
  }

  uint32_t PreviousPc = Cpu->R[15];

  size_t Count = cs_disasm(*Handle, (const uint8_t *)(&Code), 4, Cpu->R[15], 0,
                           &Instruction);

  if (Count == 0) {
    LogError("Failed to decode instruction at 0x%x: 0x%08x", Cpu->R[15], Code);
    cs_close(Handle);
    return Ya3dsFail;
  }

  LogTrace("0x%08x: %s %s", Instruction->address, Instruction->mnemonic,
           Instruction->op_str);

  int Status = Ya3dsFail;

  switch (Instruction->id) {
  case ARM_INS_B:
  case ARM_INS_BL:
  case ARM_INS_BX:
  case ARM_INS_BLX:
    Status = EmulatorRunBranch(Instruction);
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
  case ARM_INS_CMP:
  case ARM_INS_CMN:
  case ARM_INS_TST:
  case ARM_INS_TEQ:
    Status = EmulatorRunDataProcessing(Instruction);
    break;
  case ARM_INS_NOP:
  case ARM_INS_HINT:
  case ARM_INS_WFI:
  case ARM_INS_WFE:
  case ARM_INS_SEV:
  case ARM_INS_DMB:
  case ARM_INS_DSB:
  case ARM_INS_ISB:
    Status = EmulatorRunSystem(Instruction);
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
    Status = EmulatorRunLoad(Instruction);
    break;
  case ARM_INS_STR:
  case ARM_INS_STRB:
  case ARM_INS_STRBT:
  case ARM_INS_STRD:
  case ARM_INS_STRH:
  case ARM_INS_STRHT:
  case ARM_INS_STRT:
    Status = EmulatorRunStore(Instruction);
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
    Status = EmulatorRunLoadStore(Instruction);
    break;
  default:
    LogError("Unknown instruction at 0x%0x: 0x%08x", Cpu->R[15], Code);
    LogError("0x%08x: %s %s", Instruction->address, Instruction->mnemonic,
             Instruction->op_str);
    cs_free(Instruction, Count);
    return Ya3dsFail;
  }

  cs_free(Instruction, Count);

  if (Status != Ya3dsOk) {
    return Status;
  }

  if (Cpu->R[15] == PreviousPc) {
    Cpu->R[15] += 4;
  }

  return Ya3dsOk;
}

int EmulatorRun(const char *Code, size_t CodeSize, cs_mode Mode) {
  if (Handle == NULL) {
    Handle = Malloc(sizeof(csh));

    if (cs_open(CS_ARCH_ARM, Mode, Handle) != CS_ERR_OK) {
      LogError("Failed to open Capstone handle");
      return Ya3dsFail;
    }

    if (cs_option(*Handle, CS_OPT_DETAIL, CS_OPT_ON) != CS_ERR_OK) {
      cs_close(Handle);
      return Ya3dsFail;
    }

    if (cs_option(*Handle, CS_OPT_SKIPDATA, CS_OPT_ON) != CS_ERR_OK) {
      cs_close(Handle);
      return Ya3dsFail;
    }
  }

  if (Cpu != NULL) {
    free(Cpu);
  }

  Cpu = Malloc(sizeof(CpuType));

  memcpy(Cpu->Memory, Code, CodeSize);

  Cpu->R[13] = MemorySize - (1024 * 1024);

  int Status = Ya3dsFail;

  while (true) {
    Status = EmulatorRunInstruction();

    if (Status == Ya3dsFail) {
      LogError("Failed to execute instruction at 0x%x", Cpu->R[15]);
      goto Cleanup;
    }
  }

Cleanup:
  free(Cpu);
  Cpu = NULL;

  cs_close(Handle);

  return Status;
}
