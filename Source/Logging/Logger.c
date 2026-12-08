#include "Logger.h"
#include "Ya3ds.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static const char *LevelStrings[] = {"Trace", "Debug", "Info",
                                     "Warn",  "Error", "Fatal"};

static const char *LevelColors[] = {"\x1b[94m", "\x1b[36m", "\x1b[32m",
                                    "\x1b[33m", "\x1b[31m", "\x1b[35m"};

static int CurrentLevel = 0;

int Log(int Level, const char *FileName, int Line, const char *Format, ...) {
  if (Level < CurrentLevel) {
    return Ya3dsOk;
  }

  time_t LowTime = time(NULL);
  struct tm *Time = localtime(&LowTime);

  char Buffer[16];
  Buffer[strftime(Buffer, sizeof(Buffer), "%H:%M:%S", Time)] = '\0';

  fprintf(stderr, "%s %s%-5s\x1b[0m \x1b[90m%s:%d:\x1b[0m ", Buffer,
          LevelColors[Level], LevelStrings[Level], FileName, Line);

  va_list Args;
  va_start(Args, Format);
  vfprintf(stderr, Format, Args);
  va_end(Args);
  putchar('\n');

  fflush(stderr);

  if (Level >= LogFatalLevel) {
    exit(1);
  }

  return Ya3dsOk;
}

int LogSetLevel(int Level) {
  CurrentLevel = Level;
  return Ya3dsOk;
}
