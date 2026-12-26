// The few ScriptHookV functions GtaAcLink uses, declared here so the .asi builds without the ScriptHookV SDK.
// They are exported by ScriptHookV.dll (which players install anyway); the build makes an import library for them
// from ScriptHookV.def. The C++ signatures must stay exactly like this: the export names are their decorated forms.
#pragma once
#include <windows.h>

#define SHV_IMPORT __declspec(dllimport)

SHV_IMPORT void scriptRegister(HMODULE module, void (*scriptMain)());
SHV_IMPORT void scriptUnregister(HMODULE module);
SHV_IMPORT void scriptWait(DWORD milliseconds);
SHV_IMPORT void nativeInit(UINT64 hash);
SHV_IMPORT void nativePush64(UINT64 value);
SHV_IMPORT PUINT64 nativeCall();
