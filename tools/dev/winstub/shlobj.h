#pragma once
#include "windows.h"
#define CSIDL_PERSONAL 5
#define SHGFP_TYPE_CURRENT 0
typedef long HRESULT;
inline HRESULT SHGetFolderPathA(void*, int, void*, DWORD, char*) { return 0; }
#define SUCCEEDED(x) ((x) >= 0)
