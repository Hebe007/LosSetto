// Your Documents folder, as the script's plain (not Unicode) file calls can open it. Windows only.
#pragma once
#include <string>

std::string narrowPath(const std::wstring& path);  // a path that exists, for the plain calls
std::string documentsDir();                        // "" if Windows doesn't say
