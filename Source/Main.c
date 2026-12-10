#include "Emulator.h"
#include "Ya3ds.h"
#include <capstone/capstone.h>
#include <stdio.h>
#include <string.h>

const char *GetExtension(const char *Path) {
  const char *Dot = strrchr(Path, '.');

  if (!Dot || Dot == Path) {
    return "";
  }

  return Dot + 1;
}

int main(int Argc, char *Argv[]) {
  char *FilePath = NULL;

  for (int Idx = 1; Idx < Argc; Idx++) {
    char *Argument = Argv[Idx];

    if (strcmp(Argument, "-File") == 0 || strcmp(Argument, "-FilePath") == 0) {
      if (Idx + 1 >= Argc) {
        LogFatal("Missing file path argument");
        return 1;
      }

      Idx++;
      FilePath = Argv[Idx];
    }
  }

  if (FilePath == NULL) {
    LogFatal("No input file");
    return 1;
  }

  const char *Extension = GetExtension(FilePath);
  LogInfo("Found %s path: %s", Extension, FilePath);

  size_t Size = 0;

  const char *InputFile = Fopen(FilePath, "rb", &Size);

  if (!InputFile) {
    LogFatal("Failed to open input file");
    return 1;
  }

  FileObjectType *FileObject = Parse3dsxFile(InputFile, Size);

  if (!FileObject) {
    free(InputFile);
    return 1;
  }

  int Result = EmulatorRun(FileObject->CodeSegment, FileObject->CodeSegmentSize,
                           CS_MODE_ARM);

  free(FileObject);
  free(InputFile);

  if (Result == Ya3dsFail) {
    return 1;
  }

  return 0;
}
