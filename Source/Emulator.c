#pragma once
#include "Emulator.h"
#include "Ya3ds.h"
#include <capstone/capstone.h>
#include <stdio.h>

static CpuType *Cpu = NULL;
static csh Handle = NULL;

static int EmulatorRunInstruction(CpuType *Cou) { return Ya3dsFail; }

int EmulatorRun(const char *Code, size_t CodeSize, cs_mode Mode) {
  if (Handle == NULL) {
    if (cs_open(CS_ARCH_ARM, Mode, &Handle) != CS_ERR_OK) {
      LogError("Failed to open Capstone handle");
      return Ya3dsFail;
    }

    if (cs_option(Handle, CS_OPT_DETAIL, CS_OPT_ON) != CS_ERR_OK) {
      cs_close(&Handle);
      return Ya3dsFail;
    }

    if (cs_option(Handle, CS_OPT_SKIPDATA, CS_OPT_ON) != CS_ERR_OK) {
      cs_close(&Handle);
      return Ya3dsFail;
    }
  }

  if (Cpu != NULL) {
    free(Cpu);
  }

  Cpu = Malloc(sizeof(CpuType));

  int Status = Ya3dsFail;

  while (true) {
    Status = EmulatorRunInstruction(Cpu);

    if (Status == Ya3dsFail) {
      LogError("Failed to execute instruction at 0x%x", Cpu->Pc);
      break;
      return Ya3dsFail;
    }
  }

  free(Cpu);
  Cpu = NULL;

  cs_free(Instructions, Count);
  cs_close(&Handle);

  return Status;
}
