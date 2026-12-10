#pragma once
#include <capstone/capstone.h>
#include <stddef.h>
#include <stdint.h>

#define MemorySize (1024 * 1024 * 4)

typedef struct {
  uint32_t Pc;
  uint32_t R[32];
  uint32_t D[32]; // Float-pointing registers
  uint32_t Cpsr;
  uint32_t Memory[MemorySize];
} CpuType;

int EmulatorRun(const char *Code, size_t CodeSize, cs_mode Mode);
