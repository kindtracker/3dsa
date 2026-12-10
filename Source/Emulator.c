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

static uint32_t CpuMemoryRead32(uint32_t Address) {
  uint32_t Result;
  memcpy(&Result, &Cpu->Memory[Address], 4);

  return Result;
}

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
