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

  const char *InputFile = Fopen(FilePath);

  csh Handle;

  if (cs_open(CS_ARCH_ARM, CS_MODE_ARM, &Handle) != CS_ERR_OK) {
    return 1;
  }

  const uint8_t Code[] = {
      0x01, 0x00, 0xA0, 0xE3, // MOV R0, #1
      0x1E, 0xFF, 0x2F, 0xE1  // BX LR
  };

  cs_insn *Instructions;
  size_t Count =
      cs_disasm(Handle, Code, sizeof(Code), 0x8000, 0, &Instructions);

  if (Count > 0) {
    for (size_t Index = 0; Index < Count; Index++) {
      printf("0x%" PRIx64 ": %s %s\n", Instructions[Index].address,
             Instructions[Index].mnemonic, Instructions[Index].op_str);
    }

    cs_free(Instructions, Count);
  } else {
    printf("Failed to disassemble!\n");
  }

  cs_close(&Handle);

  free(InputFile);

  return 0;
}
