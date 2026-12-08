#include "3dsa.h"

static uint16_t ReadU16(const char **Pointer) {
  uint16_t Value = (uint16_t)(unsigned char)(*(*Pointer));
  (*Pointer)++;

  Value |= (uint16_t)((uint16_t)(unsigned char)(*(*Pointer)) << 8);
  (*Pointer)++;

  return Value;
}

static uint32_t ReadU32(const char **Pointer) {
  uint32_t Value = (uint32_t)(unsigned char)(*(*Pointer));
  (*Pointer)++;

  Value |= (uint32_t)(unsigned char)(*(*Pointer)) << 8;
  (*Pointer)++;

  Value |= (uint32_t)(unsigned char)(*(*Pointer)) << 16;
  (*Pointer)++;

  Value |= (uint32_t)(unsigned char)(*(*Pointer)) << 24;
  (*Pointer)++;

  return Value;
}

FileObjectType *Parse3dsxFile(const char *File, size_t FileSize) {
  if (!File || FileSize < 32) {
    LogFatal("File is NULL or file is too small");
    return NULL;
  }

  const char *Pointer = File;

  uint32_t Magic = ReadU32(&Pointer);

  if (Magic != 0x58534433) {
    LogFatal("Magic value isn't valid");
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
    LogFatal("HeaderSize is invalid");
    return NULL;
  }

  if (RelocationHeaderSize < 8 || RelocationHeaderSize % 4 != 0) {
    LogFatal("RelocationHeaderSize is invalid");
    return NULL;
  }

  if (BssSize > DataSegmentSize) {
    LogFatal("BssSize is invalid");
    return NULL;
  }

  uint32_t RelocationTableCount = RelocationHeaderSize / 4;
  size_t RelocationCountSize =
      (size_t)3 * RelocationTableCount * sizeof(uint32_t);

  if (RelocationCountSize > FileSize - HeaderSize) {
    LogFatal("RelocationCountSize is invalid");
    return NULL;
  }

  Pointer = File + HeaderSize;

  uint32_t *RelocationCounts = Malloc(RelocationCountSize);

  uint32_t *CountPointer = RelocationCounts;

  for (uint32_t Index = 0; Index < 3 * RelocationTableCount; Index++) {
    *CountPointer = ReadU32(&Pointer);
    CountPointer++;
  }

  FileObjectType *FileObject = Malloc(sizeof(FileObjectType));

  memset(FileObject, 0, sizeof(FileObjectType));

  FileObject->CodeSegmentSize = CodeSegmentSize;
  FileObject->RodataSegmentSize = RodataSegmentSize;
  FileObject->DataSegmentSize = DataSegmentSize;
  FileObject->BssSize = BssSize;

  size_t Remaining = FileSize - (size_t)(Pointer - File);

  if (CodeSegmentSize > Remaining) {
    LogFatal("CodeSegmentSize is invalid");
    goto Cleanup;
  }

  FileObject->CodeSegment = Pointer;
  Pointer += CodeSegmentSize;
  Remaining -= CodeSegmentSize;

  if (RodataSegmentSize > Remaining) {
    LogFatal("RodataSegmentSize is invalid");
    goto Cleanup;
  }

  FileObject->RodataSegment = Pointer;
  Pointer += RodataSegmentSize;
  Remaining -= RodataSegmentSize;

  // DataSegmentSize includes BSS, but BSS is not stored in the file.
  uint32_t DataFileSize = DataSegmentSize - BssSize;

  if (DataFileSize > Remaining) {
    LogFatal("DataFileSize is invalid");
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
        LogFatal("Relocation table is invalid");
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

      // Advance over this table, including any additional unknown tables.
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
