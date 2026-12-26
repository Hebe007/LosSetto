#include "user_dir.hpp"
#include <windows.h>
#include <shlobj.h>

// in the PC's own code page; false when that doesn't have all of its letters
static bool narrow(const std::wstring& path, std::string& out) {
  char b[MAX_PATH * 4] = "";
  bool ok = WideCharToMultiByte(CP_ACP, 0, path.c_str(), -1, b, sizeof b, nullptr, nullptr) > 0;
  out = b;
  wchar_t back[MAX_PATH * 4] = L"";
  MultiByteToWideChar(CP_ACP, 0, b, -1, back, MAX_PATH * 4);
  return ok && path == back;
}

std::string narrowPath(const std::wstring& path) {
  std::string a, s;
  if (narrow(path, a)) return a;
  wchar_t brief[MAX_PATH];  // its short name ("C:\\Users\\1A2B~1") has plain letters only
  DWORD n = GetShortPathNameW(path.c_str(), brief, MAX_PATH);
  if (n > 0 && n < MAX_PATH && narrow(brief, s)) return s;
  return a;
}

std::string documentsDir() {
  wchar_t docs[MAX_PATH];
  if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, docs))) return "";
  return narrowPath(docs);
}
