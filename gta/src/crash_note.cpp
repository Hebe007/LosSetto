#include "crash_note.hpp"
#include <windows.h>
#include <cstdio>

namespace {
char g_file[MAX_PATH] = "";
const char* volatile g_stage = "the script's frame";

int noteCrash(unsigned long code) {
  if (g_file[0]) {
    if (FILE* f = std::fopen(g_file, "a")) {
      std::fprintf(f, "CRASHED during: %s (exception %08lX)\n", g_stage, code);
      std::fclose(f);
    }
  }
  return EXCEPTION_CONTINUE_SEARCH;  // only noted: GTA and Script Hook V handle it as before
}
}  // namespace

void setCrashNoteFile(const std::string& path) { std::snprintf(g_file, sizeof g_file, "%s", path.c_str()); }
void setCrashStage(const char* stage) { g_stage = stage; }

void runNotingCrash(void (*fn)(void*), void* ctx) {
  __try {
    fn(ctx);
  } __except (noteCrash(GetExceptionCode())) {
  }
}
