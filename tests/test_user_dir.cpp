#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <windows.h>
#include <cstdio>
#include "user_dir.hpp"

// a folder of its own in Windows' temporary folder
static std::wstring testFolder(const wchar_t* name) {
  wchar_t tmp[MAX_PATH];
  GetTempPathW(MAX_PATH, tmp);
  std::wstring p = std::wstring(tmp) + name + std::to_wstring(GetCurrentProcessId());
  CreateDirectoryW(p.c_str(), nullptr);
  return p;
}

TEST_CASE("an ordinary folder stays as it is") {
  std::wstring p = testFolder(L"los setto ");
  std::string a = narrowPath(p);
  CHECK(std::wstring(a.begin(), a.end()).find(L"los setto ") != std::wstring::npos);
  RemoveDirectoryW(p.c_str());
}

TEST_CASE("a user name this PC's code page doesn't have: files can still be written there") {
  std::wstring p = testFolder(L"\x6E38\x620F\x0416 ");  // Chinese and Russian letters in one name: no code page has both
  wchar_t brief[MAX_PATH];
  if (GetShortPathNameW(p.c_str(), brief, MAX_PATH) && p == brief) {  // short names are off on this drive
    MESSAGE("no short names here: nothing to check");
  } else {
    std::string a = narrowPath(p);
    FILE* f = std::fopen((a + "\\settings.ini").c_str(), "w");
    CHECK(f);
    if (f) std::fclose(f);
    CHECK(GetFileAttributesW((p + L"\\settings.ini").c_str()) != INVALID_FILE_ATTRIBUTES);
  }
  DeleteFileW((p + L"\\settings.ini").c_str());
  RemoveDirectoryW(p.c_str());
}

TEST_CASE("your Documents folder is found") {
  std::string d = documentsDir();
  REQUIRE(!d.empty());
  CHECK((GetFileAttributesA(d.c_str()) & FILE_ATTRIBUTE_DIRECTORY));
}
