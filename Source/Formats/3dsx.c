#include "3dsa.h"

static uint16_t ReadU16(const char **Pointer) {
  uint16_t Value = (uint16_t)*(*Pointer);
  (*Pointer)++;

  Value |= (uint16_t)*(*Pointer) << 8;
  (*Pointer)++;

  return Value;
}

static uint32_t ReadU32(const char **Pointer) {
  uint32_t Value = (uint32_t)*(*Pointer);
  (*Pointer)++;

  Value |= (uint32_t)*(*Pointer) << 8;
  (*Pointer)++;

  Value |= (uint32_t)*(*Pointer) << 16;
  (*Pointer)++;

  Value |= (uint32_t)*(*Pointer) << 24;
  (*Pointer)++;

  return Value;
}

static void WriteU32(char **Pointer, uint32_t Value) {
  **Pointer = (uint8_t)Value;
  (*Pointer)++;

  **Pointer = (uint8_t)(Value >> 8);
  (*Pointer)++;

  **Pointer = (uint8_t)(Value >> 16);
  (*Pointer)++;

  **Pointer = (uint8_t)(Value >> 24);
  (*Pointer)++;
}

FileObjectType *Parse3dsxFile(const char *File, size_t FileSize) {
  if (!File || FileSize < 32) {
    return NULL;
  }

  const char *Pointer = File;

  uint32_t Magic = ReadU32(&Pointer);

  if (Magic != 0x58534433) {
    return NULL;
  }

  uint16_t HeaderSize = ReadU16(&Pointer);
  uint16_t RelocationHeaderSize = ReadU16(&Pointer);

  uint32_t Version = ReadU32(&Pointer);
  uint32_t Flags = ReadU32(&Pointer);

  uint32_t CodeSegmentSize = ReadU32(&Pointer);
  uint32_t RodataSegmentSize = ReadU32(&Pointer);
  uint32_t DataSegmentSize = ReadU32(&Pointer);
  uint32_t BssSize = ReadU32(&Pointer);

  (void)Version;
  (void)Flags;

  if (HeaderSize < 32 || HeaderSize > FileSize) {
    return NULL;
  }

  if (RelocationHeaderSize < 8 || RelocationHeaderSize % 4 != 0) {
    return NULL;
  }

  if (BssSize > DataSegmentSize) {
    return NULL;
  }

  uint32_t RelocationTableCount = RelocationHeaderSize / 4;

  size_t RelocationCountSize =
      (size_t)3 * RelocationTableCount * sizeof(uint32_t);

  if (RelocationCountSize > FileSize - HeaderSize) {
    return NULL;
  }

  Pointer = File + HeaderSize;

  uint32_t *RelocationCounts = Malloc(RelocationCountSize);

  if (!RelocationCounts) {
    return NULL;
  }

  uint32_t *CountPointer = RelocationCounts;

  for (uint32_t Index = 0; Index < 3 * RelocationTableCount; Index++) {
    *CountPointer = ReadU32(&Pointer);
    CountPointer++;
  }

  FileObjectType *FileObject = Malloc(sizeof(FileObjectType));

  if (!FileObject) {
    free(RelocationCounts);
    return NULL;
  }

  memset(FileObject, 0, sizeof(FileObjectType));

  FileObject->CodeSegmentSize = CodeSegmentSize;
  FileObject->RodataSegmentSize = RodataSegmentSize;
  FileObject->DataSegmentSize = DataSegmentSize;
  FileObject->BssSize = BssSize;

  size_t Remaining = FileSize - (size_t)(Pointer - File);

  if (CodeSegmentSize > Remaining) {
    goto Cleanup;
  }

  FileObject->CodeSegment = Pointer;
  Pointer += CodeSegmentSize;
  Remaining -= CodeSegmentSize;

  if (RodataSegmentSize > Remaining) {
    goto Cleanup;
  }

  FileObject->RodataSegment = Pointer;
  Pointer += RodataSegmentSize;
  Remaining -= RodataSegmentSize;

  uint32_t DataFileSize = DataSegmentSize - BssSize;

  if (DataFileSize > Remaining) {
    goto Cleanup;
  }

  FileObject->DataSegment = Pointer;
  Pointer += DataFileSize;
  Remaining -= DataFileSize;

  for (uint32_t Segment = 0; Segment < 3; Segment++) {
    for (uint32_t Table = 0; Table < RelocationTableCount; Table++) {
      uint32_t Count =
          *(RelocationCounts + Segment * RelocationTableCount + Table);

      if (Count > Remaining / 4) {
        goto Cleanup;
      }

      size_t TableSize = (size_t)Count * 4;

      if (Table == 0) {
        FileObject->Relocations[Segment].AbsoluteEntries = Pointer;
        FileObject->Relocations[Segment].AbsoluteCount = Count;
      } else if (Table == 1) {
        FileObject->Relocations[Segment].RelativeEntries = Pointer;
        FileObject->Relocations[Segment].RelativeCount = Count;
      }

      Pointer += TableSize;
      Remaining -= TableSize;
    }
  }

  free(RelocationCounts);

  return FileObject;

Cleanup:
  free(RelocationCounts);
  free(FileObject);

  return NULL;
}
