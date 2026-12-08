#include "3dsa.h"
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
      Idx++;
      Argument = Argv[Idx];

      FilePath = Argument;
    }
  }

  if (FilePath == NULL) {
    LogFatal("No input file");
  }

  const char *Extension = GetExtension(FilePath);
  LogInfo("Found %s path: %s", Extension, FilePath);

  const char *Code = Fopen(FilePath, "rb");

  int Result = ArmRecompile(Code);

  if (Result == Fail) {
    free(Code);
    return 1;
  }

  free(Code);

  return 0;
}
