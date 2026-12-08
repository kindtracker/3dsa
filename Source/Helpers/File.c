#include "3dsa.h"
#include <stdio.h>

const char *Fopen(const char *FileName, const char *Mode) {
  FILE *FilePtr = fopen(FileName, Mode);
  if (!FilePtr) {
    LogWarn("Failed to open file: %s", FileName);
    return NULL;
  }

  fseek(FilePtr, 0, SEEK_END);
  size_t Size = ftell(FilePtr);
  fseek(FilePtr, 0, SEEK_SET);

  char *Content = Malloc(Size + 1);
  fread(Content, Size, 1, FilePtr);
  Content[Size] = '\0';

  fclose(FilePtr);

  return Content;
}
