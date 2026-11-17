#include "Log.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace {
std::mutex g_mutex;
FILE* g_file = nullptr;
}  // namespace

void LogInit(const std::wstring& path) {
  std::lock_guard lock(g_mutex);
  if (g_file) fclose(g_file);
  g_file = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
}

void Log(const char* fmt, ...) {
  char buf[2048];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  SYSTEMTIME st;
  GetLocalTime(&st);
  std::lock_guard lock(g_mutex);
  if (g_file) {
    fprintf(g_file, "%02d:%02d:%02d.%03d %s\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, buf);
    fflush(g_file);
  }
  OutputDebugStringA(buf);
  OutputDebugStringA("\n");
}
