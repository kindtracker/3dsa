#pragma once
#include "Logger.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define Ya3dsOk 1
#define Ya3dsFail -1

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

typedef struct {
  const char *AbsoluteEntries;
  uint32_t AbsoluteCount;
  const char *RelativeEntries;
  uint32_t RelativeCount;
} RelocationTableType;

typedef struct {
  uint32_t CodeSegmentSize;
  uint32_t RodataSegmentSize;
  uint32_t DataSegmentSize;
  uint32_t BssSize;
  const char *CodeSegment;
  const char *RodataSegment;
  const char *DataSegment;
  RelocationTableType Relocations[3];
} FileObjectType;

const char *Fopen(const char *FileName, const char *Mode, size_t *FileSize);
int ArmRecompile(const char *Code, size_t CodeSize);
FileObjectType *Parse3dsxFile(const char *File, size_t FileSize);
