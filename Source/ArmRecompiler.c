#include "3dsa.h"
#include <capstone/capstone.h>

int ArmRecompile(const uint8_t *Code) {
  csh Handle;

  if (cs_open(CS_ARCH_ARM, CS_MODE_ARM, &Handle) != CS_ERR_OK) {
    return Fail;
  }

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
    LogFatal("Failed to disassemble code");
    return Fail;
  }

  cs_close(&Handle);

  return Ok;
}
