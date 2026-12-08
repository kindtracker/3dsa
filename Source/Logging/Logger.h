#pragma once
#include <stdarg.h>

enum {
  LogTraceLevel,
  LogDebugLevel,
  LogInfoLevel,
  LogWarnLevel,
  LogErrorLevel,
  LogFatalLevel
};

#define LogTrace(...) Log(LogTraceLevel, __FILE__, __LINE__, __VA_ARGS__)
#define LogDebug(...) Log(LogDebugLevel, __FILE__, __LINE__, __VA_ARGS__)
#define LogInfo(...) Log(LogInfoLevel, __FILE__, __LINE__, __VA_ARGS__)
#define LogWarn(...) Log(LogWarnLevel, __FILE__, __LINE__, __VA_ARGS__)
#define LogError(...) Log(LogErrorLevel, __FILE__, __LINE__, __VA_ARGS__)
#define LogFatal(...) Log(LogFatalLevel, __FILE__, __LINE__, __VA_ARGS__)

int Log(int Level, const char *FileName, int Line, const char *Format, ...);
int LogSetLevel(int Level);
