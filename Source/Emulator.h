#pragma once
#include <capstone/capstone.h>
#include <stddef.h>
#include <stdint.h>

#define MemorySize (1024 * 1024 * 4)

#define CpsrNegativeBit 31
#define CpsrZeroBit 30
#define CpsrCarryBit 29
#define CpsrOverflowBit 28

#define CpsrNegativeMask (1u << CpsrNegativeBit)
#define CpsrZeroMask (1u << CpsrZeroBit)
#define CpsrCarryMask (1u << CpsrCarryBit)
#define CpsrOverflowMask (1u << CpsrOverflowBit)

typedef struct {
  uint32_t
      R[32]; // R13 = Stack pointer R14 = Link register R15 = Program counter
  uint32_t D[32]; // Float-pointing registers
  uint32_t Cpsr;
  uint32_t Memory[MemorySize];
  bool ThumbMode;
} CpuType;

int EmulatorRun(const char *Code, size_t CodeSize, cs_mode Mode);
