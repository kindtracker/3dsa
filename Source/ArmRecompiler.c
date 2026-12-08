#include "Ya3ds.h"
#include <capstone/capstone.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>

static csh Handle;

int AppendLine(const char *Format, ...) {
  va_list Args;
  va_start(Args, Format);

  vprintf(Format, Args);
  printf("\n");

  va_end(Args);

  return Ya3dsOk;
}

static int ArmRecompileMove(cs_insn *Instruction) {
  cs_arm *Arm = &Instruction->detail->arm;

  if (Arm->op_count != 2) {
    return Ya3dsFail;
  }

  cs_arm_op *Destination = &Arm->operands[0];
  cs_arm_op *Source = &Arm->operands[1];

  if (Destination->type != ARM_OP_REG) {
    return Ya3dsFail;
  }

  const char *DestinationName = cs_reg_name(Handle, Destination->reg);

  switch (Source->type) {
  case ARM_OP_REG:
    AppendLine("%s = %s;", DestinationName, cs_reg_name(Handle, Source->reg));
    break;

  case ARM_OP_IMM:
    AppendLine("%s = 0x%x;", DestinationName, (uint32_t)Source->imm);
    break;

  default:
    return Ya3dsFail;
  }

  return Ya3dsOk;
}

static int ArmRecompileInstruction(cs_insn *Instruction) {
  AppendLine("// 0x%" PRIx64 " %s %s", Instruction->address,
             Instruction->mnemonic, Instruction->op_str);

  int Status = Ya3dsOk;

  switch (Instruction->id) {
  case ARM_INS_MOV:
    Status = ArmRecompileMove(Instruction);
    break;
  default:
    AppendLine("// Unsupported instruction");
    return Ya3dsFail;
  }

  return Status;
}

int ArmRecompile(const char *Code, size_t CodeSize) {
  if (cs_open(CS_ARCH_ARM, CS_MODE_ARM, &Handle) != CS_ERR_OK) {
    LogError("Failed to open capstone handle");
    return Ya3dsFail;
  }

  if (cs_option(Handle, CS_OPT_SKIPDATA, CS_OPT_ON) != CS_ERR_OK) {
    LogError("Failed to enable skip data option in capstone handle");
    cs_close(&Handle);
    return Ya3dsFail;
  }

  if (cs_option(Handle, CS_OPT_DETAIL, CS_OPT_ON) != CS_ERR_OK) {
    LogError("Failed to enable detail option in capstone handle");
    cs_close(&Handle);
    return Ya3dsFail;
  }

  cs_insn *Instructions = NULL;

  size_t Count =
      cs_disasm(Handle, (const uint8_t *)Code, CodeSize, 0x0, 0, &Instructions);

  if (Count == 0) {
    LogError("Failed to disassemble code");
    cs_close(&Handle);
    return Ya3dsFail;
  }

  for (size_t Index = 0; Index < Count; Index++) {
    cs_insn *Instruction = &Instructions[Index];

    int Status = ArmRecompileInstruction(Instruction);

    if (Status != Ya3dsOk) {
      LogError("Failed to recompile instruction: 0x%" PRIx64 " %s %s",
               Instruction->address, Instruction->mnemonic,
               Instruction->op_str);

      cs_free(Instructions, Count);
      cs_close(&Handle);
      return Ya3dsFail;
    }
  }

  cs_free(Instructions, Count);
  cs_close(&Handle);

  return Ya3dsOk;
}
