#pragma once
#include <windows.h>
typedef DWORD Void; typedef DWORD Any; typedef DWORD Hash;
typedef int Entity; typedef int Player; typedef int Ped; typedef int Vehicle;
#pragma pack(push, 1)
typedef struct { float x; DWORD _paddingx; float y; DWORD _paddingy; float z; DWORD _paddingz; } Vector3;
#pragma pack(pop)
typedef int Blip; typedef int Object; typedef int Cam;
