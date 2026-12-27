// Finding a piece of GTA's machine code by its bytes ("f3 45 0f 10 8f ? ? ? ? 4c 89 f9", ? = any byte), to read
// where GTA keeps a value inside its vehicle structure. Portable (tested on Linux); the scan of GTA's memory itself is
// in vehicle_mem.cpp.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Bytes of a pattern; -1 for a "?" (any byte). Empty if the text isn't a valid pattern.
std::vector<int> parsePattern(const std::string& text);
// First place in [begin, begin + size) where the pattern matches, or null.
const uint8_t* findPattern(const uint8_t* begin, size_t size, const std::vector<int>& pattern);
// The 32-bit number stored at `at` (little endian, as in x64 code).
int32_t readInt32(const uint8_t* at);

// GTA's rev counter value: 0 engine off .. 1 the needle's full sweep.
// real: the needle shows the real rpm. From the rev needle test (photos of seven cars): GTA's needle turns evenly
// from the dial's 0 (value 0) on, and the dial's last number sits at a fixed value per car, but not the same on every
// car: 0.84 on two 7000 dials (1.0 on a third), 0.8 on two 8000 dials, 1.0 on two 10000 dials. So: rpm / dialEnd x
// needleAtEnd (per car, set by eye in F6 or the new-car prompt), up to 1.2. Else (limiter mode) rpm / limiter (AC's
// rev limiter at the end of the dial). x scale.
constexpr float kGtaDialRpm = 7000.f;
// The needle's value at a dial's last number when the car's own isn't known, from those cars: 0.84 up to 7000 rpm
// dials, then towards 0.8 at 8000, from 8000 to 10000 rpm dialEnd / 10000 (the needle's full sweep at 10000), 1.0
// above.
float defaultNeedleAtDialEnd(float dialEnd);
// The rev dial of a GTA car (by its display name, any case) that Los Setto knows, so the player isn't asked for it;
// nullptr = not known. end = the last number on the dial (rpm), needle = the needle's value there.
struct KnownDial {
  const char* car;
  float end, needle;
};
const KnownDial* knownDial(const std::string& car);
// The rev needle test: GTA's needle held at each of these values in turn (seconds each), to read the dial by eye.
constexpr float kNeedleTestValues[] = {0.2f, 0.4f, 0.6f, 0.8f, 1.0f};
constexpr double kNeedleTestSeconds = 4.0;
float gtaRevShare(float rpm, float limiter, float scale, bool real = false, float dialEnd = kGtaDialRpm,
                  float needleAtEnd = -1);
// While driving GTA's own engine pulls the rpm value towards its own before the dial is drawn (standing still the
// value holds). The fix added to what is written, one frame on: wanted = what the dial should show, seen = what
// GTA had made of last frame's write (wrote). Grows until seen = wanted; kept within -0.3..0.4.
float revFixStep(float fix, float wanted, float seen, float wrote);

// A vehicle structure offset found in GTA's code is believable: inside the vehicle, past its base classes.
bool plausibleVehicleOffset(int offset);
