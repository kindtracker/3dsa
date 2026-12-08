#pragma once
#include "Logger.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define Ok 1
#define Fail 0

#define Malloc(Size)                                                           \
  ({                                                                           \
    void *Memory = malloc(Size);                                               \
    if (Memory == NULL) {                                                      \
      LogError("Failed to allocate %zu bytes of memory", Size);                \
    }                                                                          \
    memset(Memory, 0, Size);                                                   \
    Memory;                                                                    \
  })

#define StrDup(String) strcpy(Malloc(strlen(String) + 1), String)

const char *Fopen(const char *FileName, const char *Mode);
int ArmRecompile(const uint8_t *Code);
