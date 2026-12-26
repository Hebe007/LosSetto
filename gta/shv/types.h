// GTA V script types as ScriptHookV passes them: handles are ints, a Vector3 is three floats each padded to 8 bytes.
#pragma once
#include <windows.h>
#include <cstdint>

typedef DWORD Void;
typedef DWORD Any;
typedef DWORD Hash;
typedef int Entity;
typedef int Player;
typedef int Ped;
typedef int Vehicle;
typedef int Object;
typedef int Blip;
typedef int Cam;

#pragma pack(push, 1)
struct Vector3 {
  float x;
  uint32_t padX;
  float y;
  uint32_t padY;
  float z;
  uint32_t padZ;
};
#pragma pack(pop)
static_assert(sizeof(Vector3) == 24, "Vector3 is passed to GTA by layout");
