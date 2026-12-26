// If GTA crashes while our script runs its frame (round 24: linking the Audi's lookalike, the Omnis, crashed GTA
// with no clue where), the link steps file (Documents\GtaAcLink\gta_link_steps.txt) gets a last line saying in which
// part of the frame it happened: the stage the puppet set last. It changes nothing else: the crash goes on as before.
// Windows only.
#pragma once
#include <string>

void setCrashNoteFile(const std::string& path);
void setCrashStage(const char* stage);  // a string literal (kept as a pointer)
void runNotingCrash(void (*fn)(void*), void* ctx);
