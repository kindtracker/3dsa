#include "Emulator.h"
#include "Ya3ds.h"
#include <capstone/arm.h>
#include <capstone/capstone.h>
#include <stdio.h>

static CpuType *Cpu = NULL;
static csh *Handle = NULL;

#define Operand(Arm, Index) (&(Arm)->operands[Index])
#define DestinationOperand(Arm) Operand(Arm, 0)
#define SourceOperand(Arm, Index) Operand(Arm, Index)
#define RegisterName(Operand) cs_reg_name(Handle, (Operand)->reg)

#define IsRegister(Operand) ((Operand)->type == ARM_OP_REG)
#define IsImmediate(Operand) ((Operand)->type == ARM_OP_IMM)
#define IsMemory(Operand) ((Operand)->type == ARM_OP_MEM)
#define IsRegisterOrImmediate(Operand)                                         \
  (IsRegister(Operand) || IsImmediate(Operand))

#define Bit(Value, Index) (((Value) >> (Index)) & 1)

static uint32_t CpuMemoryRead32(uint32_t Address) {
  uint32_t Result;
  memcpy(&Result, &Cpu->Memory[Address], 4);

  return Result;
}

// TODO: Implement cpsr condition

static int EmulatorRunBranch(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;
  cs_arm_op *Destination = DestinationOperand(Arm);

  switch (Instruction->id) {
  case ARM_INS_B:
    Cpu->R[15] = Destination->imm;
    break;
  case ARM_INS_BL:
    Cpu->R[14] = Cpu->R[15] + 4;
    Cpu->R[15] = Destination->imm;
    break;
  case ARM_INS_BX:
    Cpu->R[15] = Cpu->R[Destination->reg] & ~1u;
    Cpu->ThumbMode = (Cpu->R[15] & 1) != 0;
    break;
  case ARM_INS_BLX:
    Cpu->R[14] = Cpu->R[15] + 4;
    Cpu->R[15] = Cpu->R[Destination->reg] & ~1u;
    Cpu->ThumbMode = (Cpu->R[15] & 1) != 0;
    break;
  default:
    LogError("Invalid instruction in EmulatorRunBranch: %s",
             Instruction->mnemonic);
    LogError("Expected 'b', 'bl', 'bx', or 'blx'");
    return Ya3dsFail;
  }

  return Ya3dsOk;
}

static int EmulatorRunDataProcessing(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;
  cs_arm_op *Destination = DestinationOperand(Arm);
  cs_arm_op *Left = SourceOperand(Arm, 1);
  cs_arm_op *Right = SourceOperand(Arm, 1);

  switch (Instruction->id) {
  case ARM_INS_MOV:
    if (IsImmediate(Left)) {
      Cpu->R[Destination->reg] = Left->imm;
    } else {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg];
    }
    break;
  case ARM_INS_AND:
    if (IsImmediate(Right)) {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] & Right->imm;
    } else {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] & Cpu->R[Right->reg];
    }
    break;
  case ARM_INS_EOR:
    if (IsImmediate(Right)) {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] ^ Right->imm;
    } else {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] ^ Cpu->R[Right->reg];
    }
    break;
  case ARM_INS_ORR:
    if (IsImmediate(Right)) {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] | Right->imm;
    } else {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] | Cpu->R[Right->reg];
    }
    break;
  case ARM_INS_BIC:
    if (IsImmediate(Right)) {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] & ~Right->imm;
    } else {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] & ~Cpu->R[Right->reg];
    }
    break;
  case ARM_INS_MVN:
    if (IsImmediate(Left)) {
      Cpu->R[Destination->reg] = ~Left->imm;
    } else {
      Cpu->R[Destination->reg] = ~Cpu->R[Left->reg];
    }
    break;
  case ARM_INS_ADD:
    if (IsImmediate(Right)) {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] + Right->imm;
    } else {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] + Cpu->R[Right->reg];
    }
    break;
  case ARM_INS_SUB:
    if (IsImmediate(Right)) {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] - Right->imm;
    } else {
      Cpu->R[Destination->reg] = Cpu->R[Left->reg] - Cpu->R[Right->reg];
    }
    break;
  case ARM_INS_ADC:
    if (IsImmediate(Right)) {
      Cpu->R[Destination->reg] =
          Cpu->R[Left->reg] + Right->imm + Bit(Cpu->Cpsr, CpsrCarryBit);
    } else {
      Cpu->R[Destination->reg] =
          Cpu->R[Left->reg] + Cpu->R[Right->reg] + Bit(Cpu->Cpsr, CpsrCarryBit);
    }
    break;
  case ARM_INS_SBC:
    if (IsImmediate(Right)) {
      Cpu->R[Destination->reg] =
          Cpu->R[Left->reg] - Right->imm - Bit(Cpu->Cpsr, CpsrCarryBit);
    } else {
      Cpu->R[Destination->reg] =
          Cpu->R[Left->reg] - Cpu->R[Right->reg] - Bit(Cpu->Cpsr, CpsrCarryBit);
    }
    break;
  case ARM_INS_MUL: {
    Cpu->R[Destination->reg] = Cpu->R[Left->reg] * Cpu->R[Right->reg];
    break;
  }
  case ARM_INS_MLA: {
    cs_arm_op *Accumulator = SourceOperand(Arm, 3);

    Cpu->R[Destination->reg] =
        Cpu->R[Left->reg] * Cpu->R[Right->reg] + Cpu->R[Accumulator->reg];
    break;
  }
  case ARM_INS_MLS: {
    cs_arm_op *Accumulator = SourceOperand(Arm, 3);

    Cpu->R[Destination->reg] =
        Cpu->R[Accumulator->reg] - Cpu->R[Left->reg] * Cpu->R[Right->reg];
    break;
  }
  case ARM_INS_UMULL: {
    cs_arm_op *High = Operand(Arm, 1);
    cs_arm_op *Rm = Operand(Arm, 2);
    cs_arm_op *Rs = Operand(Arm, 3);

    uint64_t Result = (uint64_t)Cpu->R[Rm->reg] * Cpu->R[Rs->reg];

    Cpu->R[Destination->reg] = (uint32_t)Result;
    Cpu->R[High->reg] = (uint32_t)(Result >> 32);
    break;
  }
  case ARM_INS_SMULL: {
    cs_arm_op *High = Operand(Arm, 1);
    cs_arm_op *Rm = Operand(Arm, 2);
    cs_arm_op *Rs = Operand(Arm, 3);

    int64_t Result =
        (int64_t)(int32_t)Cpu->R[Rm->reg] * (int64_t)(int32_t)Cpu->R[Rs->reg];

    Cpu->R[Destination->reg] = (uint32_t)Result;
    Cpu->R[High->reg] = (uint32_t)((uint64_t)Result >> 32);
    break;
  }
  case ARM_INS_UMLAL: {
    cs_arm_op *High = Operand(Arm, 1);
    cs_arm_op *Rm = Operand(Arm, 2);
    cs_arm_op *Rs = Operand(Arm, 3);

    uint64_t Accumulator =
        ((uint64_t)Cpu->R[High->reg] << 32) | Cpu->R[Destination->reg];

    uint64_t Result = (uint64_t)Cpu->R[Rm->reg] * Cpu->R[Rs->reg];

    Result += Accumulator;

    Cpu->R[Destination->reg] = (uint32_t)Result;
    Cpu->R[High->reg] = (uint32_t)(Result >> 32);
    break;
  }
  case ARM_INS_SMLAL: {
    cs_arm_op *High = Operand(Arm, 1);
    cs_arm_op *Rm = Operand(Arm, 2);
    cs_arm_op *Rs = Operand(Arm, 3);

    uint64_t Accumulator =
        ((uint64_t)Cpu->R[High->reg] << 32) | Cpu->R[Destination->reg];

    int64_t Product =
        (int64_t)(int32_t)Cpu->R[Rm->reg] * (int64_t)(int32_t)Cpu->R[Rs->reg];

    uint64_t Result = Accumulator + (uint64_t)Product;

    Cpu->R[Destination->reg] = (uint32_t)Result;
    Cpu->R[High->reg] = (uint32_t)(Result >> 32);
    break;
  }
  default:
    LogError("Invalid instruction in EmulatorRunDataProcessing: %s",
             Instruction->mnemonic);
    LogError(
        "Expected 'mov', 'and, 'eor', 'orr', 'bic', 'mvn', 'add', 'sub', "
        "'adc', 'sbc', 'mul",
        "'mls', 'mla', 'mls', 'umull', 'smull', 'umlal', or 'smlal'"); //  TODO:
                                                                       //  Need
                                                                       //  to
                                                                       //  implement
                                                                       //  rsb,
                                                                       //  rsc,
                                                                       //  lsl,
                                                                       //  lsr,
                                                                       //  asr,
                                                                       //  ror,
                                                                       //  and
                                                                       //  rrx
                                                                       //  clang-format
                                                                       //  hates
                                                                       //  me
    return Ya3dsFail;
  }

  return Ya3dsOk;
}

static int EmulatorRunInstruction(void) {
  uint32_t Code = CpuMemoryRead32(Cpu->R[15]);
  cs_insn *Instruction = NULL;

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
    Status = EmulatorRunDataProcessing(Instruction);
    break;
  default:
    LogError("Unknown instruction at 0x%0x: 0x%08x", Cpu->R[15], Code);
    LogError("0x%08x: %s %s", Instruction->address, Instruction->mnemonic,
             Instruction->op_str);
    free(Instruction);
    return Ya3dsFail;
  }

  free(Instruction);

  if (Status != Ya3dsOk) {
    return Status;
  }

  Cpu->R[15] += 4;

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
