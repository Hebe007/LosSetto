#pragma once
#include <cstdint>
#include <cstddef>
#define __declspec(x)
typedef int BOOL; typedef unsigned long DWORD; typedef unsigned long long DWORD64; typedef unsigned char BYTE; typedef void* HMODULE; typedef unsigned long long UINT64; typedef UINT64* PUINT64; typedef unsigned int UINT; typedef unsigned short WORD;
#define TRUE 1
#define FALSE 0
#define VK_F7 0x76
#define VK_F8 0x77
#define VK_F9 0x78
#define WINAPI
#define IMPORT
inline short GetAsyncKeyState(int){return 0;}
#define near
#define far
#define VK_F10 0x79
#define VK_F11 0x7A
#define VK_UP 0x26
#define VK_DOWN 0x28
#define VK_LEFT 0x25
#define VK_RIGHT 0x27
#define VK_RETURN 0x0D
#define MAX_PATH 260
#define APIENTRY
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define DLL_PROCESS_ATTACH 1
#define DLL_PROCESS_DETACH 0
typedef void* LPVOID; typedef const char* LPCSTR;
typedef union { long long QuadPart; } LARGE_INTEGER;
inline DWORD GetModuleFileNameA(HMODULE, char*, DWORD) { return 0; }
typedef struct { DWORD dwSignature, dwStrucVersion, dwFileVersionMS, dwFileVersionLS, dwProductVersionMS, dwProductVersionLS; } VS_FIXEDFILEINFO;
inline DWORD GetFileVersionInfoSizeA(const char*, DWORD*) { return 0; }
inline BOOL GetFileVersionInfoA(const char*, DWORD, DWORD, void*) { return 0; }
inline BOOL VerQueryValueA(const void*, const char*, void**, UINT*) { return 0; }
#define HIWORD(l) ((WORD)(((DWORD)(l) >> 16) & 0xffff))
#define LOWORD(l) ((WORD)((DWORD)(l) & 0xffff))
inline DWORD GetPrivateProfileStringA(LPCSTR, LPCSTR, LPCSTR, char*, DWORD, LPCSTR) { return 0; }
inline DWORD GetPrivateProfileSectionA(LPCSTR, char*, DWORD, LPCSTR) { return 0; }
inline DWORD GetFileAttributesA(LPCSTR) { return 0; }
inline int QueryPerformanceFrequency(LARGE_INTEGER*) { return 1; }
inline int QueryPerformanceCounter(LARGE_INTEGER*) { return 1; }
inline int CreateDirectoryA(LPCSTR, void*) { return 1; }
inline int WritePrivateProfileStringA(LPCSTR, LPCSTR, LPCSTR, LPCSTR) { return 1; }
inline int CopyFileA(LPCSTR, LPCSTR, int) { return 1; }
// for dash_mem.cpp
#define EXCEPTION_EXECUTE_HANDLER 1
#define EXCEPTION_CONTINUE_SEARCH 0
inline unsigned long GetExceptionCode() { return 0; }
#define MEM_COMMIT 0x1000
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_WRITECOPY 0x08
#define PAGE_EXECUTE_READ 0x20
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_EXECUTE_WRITECOPY 0x80
#define PAGE_GUARD 0x100
typedef struct { void* BaseAddress; void* AllocationBase; DWORD AllocationProtect; size_t RegionSize; DWORD State; DWORD Protect; DWORD Type; } MEMORY_BASIC_INFORMATION;
inline size_t VirtualQuery(const void*, MEMORY_BASIC_INFORMATION*, size_t) { return 0; }
typedef struct { WORD e_magic; long e_lfanew; } IMAGE_DOS_HEADER;
typedef struct { DWORD SizeOfImage; } IMAGE_OPTIONAL_HEADER;
typedef struct { DWORD Signature; IMAGE_OPTIONAL_HEADER OptionalHeader; } IMAGE_NT_HEADERS;
inline HMODULE GetModuleHandleA(LPCSTR) { return nullptr; }
typedef void (*FARPROC)();
inline FARPROC GetProcAddress(HMODULE, LPCSTR) { return nullptr; }
typedef unsigned long long ULONGLONG; inline ULONGLONG GetTickCount64() { return 0; }
#ifndef STUB_FILEATTR
#define STUB_FILEATTR
struct FILETIME_STUB { unsigned long dwLowDateTime, dwHighDateTime; };
typedef struct { unsigned long dwFileAttributes; FILETIME_STUB ftCreationTime, ftLastAccessTime, ftLastWriteTime; unsigned long nFileSizeHigh, nFileSizeLow; } WIN32_FILE_ATTRIBUTE_DATA;
enum { GetFileExInfoStandard = 0 };
inline int GetFileAttributesExA(const char*, int, void*) { return 0; }
#endif
#define VK_SHIFT 0x10
