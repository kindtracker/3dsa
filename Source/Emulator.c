#include "Emulator.h"
#include "Ya3ds.h"
#include <capstone/arm.h>
#include <capstone/capstone.h>
#include <stdio.h>

static CpuType *Cpu = NULL;
static csh *Handle = NULL;

static uint32_t CpuMemoryRead32(uint32_t Address) {
  uint32_t Result;
  memcpy(&Result, &Cpu->Memory[Address], 4);

  return Result;
}

static int EmulatorRunInstruction(void) {
  uint32_t Code = CpuMemoryRead32(Cpu->Pc);
  cs_insn *Instruction = NULL;

  size_t Count =
      cs_disasm(*Handle, (const uint8_t *)(&Code), 4, Cpu->Pc, 0, &Instruction);

  if (Count == 0) {
    LogError("Failed to decode instruction at 0x%x: 0x%08x", Cpu->Pc, Code);
    cs_close(Handle);
    return Ya3dsFail;
  }

  LogTrace("0x%08x: %s %s", Instruction->address, Instruction->mnemonic,
           Instruction->op_str);

  switch (Instruction->id) {
  case ARM_INS_ADD:
    break;
  default:
    LogError("Unknown instruction at 0x%0x: 0x%08x", Cpu->Pc, Code);
    LogError("0x%08x: %s %s", Instruction->address, Instruction->mnemonic,
             Instruction->op_str);
    free(Instruction);
    return Ya3dsFail;
  }

  Cpu->Pc += 4;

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
      LogError("Failed to execute instruction at 0x%x", Cpu->Pc);
      goto Cleanup;
    }
  }

Cleanup:
  free(Cpu);
  Cpu = NULL;

  cs_close(Handle);

  return Status;
}
