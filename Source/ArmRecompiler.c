#include "Ya3ds.h"
#include <capstone/capstone.h>
#include <inttypes.h>
#include <stdio.h>

int ArmRecompile(const char *Code, size_t CodeSize) {
  csh Handle;

  if (cs_open(CS_ARCH_ARM, CS_MODE_ARM, &Handle) != CS_ERR_OK) {
    return Ya3dsFail;
  }

  if (cs_option(Handle, CS_OPT_SKIPDATA, CS_OPT_ON) != CS_ERR_OK) {
    cs_close(&Handle);
    return Ya3dsFail;
  }

  cs_insn *Instructions = NULL;

  size_t Count =
      cs_disasm(Handle, (const uint8_t *)Code, CodeSize, 0x0, 0, &Instructions);

  if (Count == 0) {
    LogFatal("Failed to disassemble code");
    cs_close(&Handle);
    return Ya3dsFail;
  }

  for (size_t Index = 0; Index < Count; Index++) {
    printf("0x%" PRIx64 ": %s %s\n", Instructions[Index].address,
           Instructions[Index].mnemonic, Instructions[Index].op_str);
  }

  cs_free(Instructions, Count);
  cs_close(&Handle);

  return Ya3dsOk;
}
