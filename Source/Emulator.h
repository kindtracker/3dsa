#pragma once
#include <capstone/capstone.h>
#include <stddef.h>
#include <stdint.h>

#define MemorySize (1024 * 1024 * 4)

#define CpsrNegativeBit 0
#define CpsrZeroBit 1
#define CpsrCarryBit 2
#define CpsrOverflowBit 3

typedef struct {
  uint32_t
      R[32]; // R13 = Stack pointer R14 = Link register R15 = Program counter
  uint32_t D[32]; // Float-pointing registers
  uint32_t Cpsr;
  uint32_t Memory[MemorySize];
  bool ThumbMode;
} CpuType;

int EmulatorRun(const char *Code, size_t CodeSize, cs_mode Mode);
