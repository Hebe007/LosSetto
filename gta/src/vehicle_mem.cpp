#include "vehicle_mem.hpp"
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "pattern.hpp"

namespace {

// Byte patterns and where the offset sits in them, from Script Hook V .NET Enhanced (source/core/NativeMemory.cs).
struct Pat { const char* bytes; int at; };
const Pat kRpmEnhanced{"f3 45 0f 10 8f ? ? ? ? 4c 89 f9", 5};
const Pat kRpmLegacy{"76 03 0f 28 f0 f3 44 0f 10 93", 10};
const Pat kSpeedEnhanced{"f3 44 0f 10 86 ? ? ? ? f3 41 0f 5c c0 f3 0f 10 15", 5};  // the value the dials use
const Pat kSpeedLegacy{"f3 0f 10 8f ? ? ? ? f3 0f 59 05", 4};
constexpr int kClutchAfterRpm = 0xC;  // the clutch (0 out .. 1 in) follows the rpm in GTA's transmission
// GTA's steering input (-1..1); the front wheels' angle (radians) follows 8 bytes on
const Pat kSteerEnhanced{"0f 56 f9 f3 0f 11 be ? ? ? ? 48 8b 86", 7};
const Pat kSteerLegacy{"74 0a f3 0f 11 ? ? ? ? ? eb 25", 6};
constexpr int kAngleAfterSteer = 8;
// the vehicle's handling data (a pointer); its steering lock (radians) is at 0x80 in it
const Pat kHandlingEnhanced{"48 83 c0 ? 48 8b 8b ? ? ? ? f3 0f 10 89", 7};
const Pat kHandlingLegacy{"3c 03 0f 85 ? ? ? ? 48 8b 41 20 48 8b 88", 22};
constexpr int kMassInHandling = 0xC;            // fMass (kg), after the handling's name hash
constexpr int kSteeringLockInHandling = 0x80;
constexpr int kSteeringLockRatioInHandling = 0x84;  // 1 / the lock (written too if it holds that)

bool readable(const MEMORY_BASIC_INFORMATION& m) {
  if (m.State != MEM_COMMIT || (m.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
  return (m.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                       PAGE_EXECUTE_WRITECOPY)) != 0;
}

// Guarded: a page can change under us (GTA's protection), and a fault must not take GTA down.
const uint8_t* searchGuarded(const uint8_t* b, size_t n, const std::vector<int>* p) {
  __try {
    return findPattern(b, n, *p);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return nullptr;
  }
}

int32_t readInt32Guarded(const uint8_t* at) {
  __try {
    return readInt32(at);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return 0;
  }
}

bool readFloat(const unsigned char* p, float* out) {
  __try {
    *out = *reinterpret_cast<const volatile float*>(p);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

bool readFloats(const unsigned char* p, float* out, int n) {  // n floats in one guarded copy
  __try {
    for (int i = 0; i < n; i++) out[i] = reinterpret_cast<const volatile float*>(p)[i];
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

bool readPointer(const unsigned char* p, unsigned char** out) {
  __try {
    *out = *reinterpret_cast<unsigned char* const volatile*>(p);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

bool readInt(const unsigned char* p, int32_t* out) {
  __try {
    *out = *reinterpret_cast<const volatile int32_t*>(p);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

bool aligned8(const void* p) { return p && (reinterpret_cast<uintptr_t>(p) & 7) == 0; }

bool writeFloat(unsigned char* p, float v) {
  __try {
    *reinterpret_cast<volatile float*>(p) = v;
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

// First match anywhere in GTA's own exe (only the parts of it that can be read).
const uint8_t* scanGame(const char* text) {
  std::vector<int> pat = parsePattern(text);
  if (pat.empty()) return nullptr;
  auto* base = reinterpret_cast<const uint8_t*>(GetModuleHandleA(nullptr));
  auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
  auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
  const uint8_t* end = base + nt->OptionalHeader.SizeOfImage;
  const uint8_t* at = base;
  while (at < end) {
    MEMORY_BASIC_INFORMATION m{};
    if (!VirtualQuery(at, &m, sizeof m)) break;
    const uint8_t* stop = static_cast<const uint8_t*>(m.BaseAddress) + m.RegionSize;
    if (readable(m)) {
      // join the readable regions that follow, so a pattern across two of them is found too
      while (stop < end) {
        MEMORY_BASIC_INFORMATION n{};
        if (!VirtualQuery(stop, &n, sizeof n) || !readable(n)) break;
        stop = static_cast<const uint8_t*>(n.BaseAddress) + n.RegionSize;
      }
      if (stop > end) stop = end;
      if (const uint8_t* hit = searchGuarded(at, static_cast<size_t>(stop - at), &pat)) return hit;
    }
    at = stop;
  }
  return nullptr;
}

int offsetFrom(const Pat& p) {
  const uint8_t* hit = scanGame(p.bytes);
  if (!hit) return 0;
  int off = readInt32Guarded(hit + p.at);
  return plausibleVehicleOffset(off) ? off : 0;
}

}  // namespace

void VehicleMemory::find() {
  found_ = true;  // look only once
  char exe[MAX_PATH] = {};
  GetModuleFileNameA(nullptr, exe, MAX_PATH);
  for (char* c = exe; *c; c++) *c = static_cast<char>(std::tolower(static_cast<unsigned char>(*c)));
  enhanced_ = std::strstr(exe, "gta5_enhanced.exe") != nullptr;
  if (HMODULE shv = GetModuleHandleA("ScriptHookV.dll"))
    base_ = reinterpret_cast<unsigned char* (*)(int)>(GetProcAddress(shv, "?getScriptHandleBaseAddress@@YAPEAEH@Z"));
  if (!base_) { why_ = "ScriptHookV has no getScriptHandleBaseAddress"; return; }
  rpmOff_ = offsetFrom(enhanced_ ? kRpmEnhanced : kRpmLegacy);
  speedOff_ = offsetFrom(enhanced_ ? kSpeedEnhanced : kSpeedLegacy);
  steerOff_ = offsetFrom(enhanced_ ? kSteerEnhanced : kSteerLegacy);
  handlingOff_ = offsetFrom(enhanced_ ? kHandlingEnhanced : kHandlingLegacy);
  if (!rpmOff_ && !speedOff_ && !steerOff_) why_ = "not found in this GTA version";
}

unsigned char* VehicleMemory::address(int vehicle) {
  if (!found_) find();
  if (!base_ || vehicle == 0) return nullptr;
  return base_(vehicle);
}

float VehicleMemory::steerLock(int vehicle) {
  unsigned char* veh = address(vehicle);
  unsigned char* handling = nullptr;
  float lock = 0;
  if (!veh || !handlingOff_ || !readPointer(veh + handlingOff_, &handling) || !handling ||
      !readFloat(handling + kSteeringLockInHandling, &lock) || !(lock > 0.1f && lock < 1.5f))  // 6..86 degrees
    lock = 0;
  lock_ = lock;
  return lock;
}

float VehicleMemory::handlingMass(int vehicle) {
  unsigned char* veh = address(vehicle);
  unsigned char* handling = nullptr;
  float kg = 0;
  if (!veh || !handlingOff_ || !readPointer(veh + handlingOff_, &handling) || !handling ||
      !readFloat(handling + kMassInHandling, &kg) || !(kg > 20.f && kg < 300000.f))
    return 0;
  return kg;
}

float VehicleMemory::steerShare(int vehicle) {
  unsigned char* veh = address(vehicle);
  float angle = 0;
  if (!veh || !steerOff_ || steerBad_ || !(lock_ > 0) || !readFloat(veh + steerOff_ + kAngleAfterSteer, &angle) ||
      !(std::fabs(angle) <= 1.6f))
    return NAN;
  return angle / lock_;
}

bool VehicleMemory::setSteerLock(int vehicle, float rad) {
  unsigned char* veh = address(vehicle);
  unsigned char* handling = nullptr;
  if (!veh || !handlingOff_ || !(rad > 0.1f && rad < 1.3f) || !readPointer(veh + handlingOff_, &handling) || !handling)
    return false;
  if (handling != raisedHandling_) {
    restoreSteerLock();  // another car model: give the last one its own lock back first
    float lock = 0, ratio = 0;
    if (!readFloat(handling + kSteeringLockInHandling, &lock) || !(lock > 0.1f && lock < 1.5f)) return false;
    readFloat(handling + kSteeringLockRatioInHandling, &ratio);
    raisedHandling_ = handling;
    ownLock_ = lock;
    ownRatio_ = ratio;
    ratioToo_ = std::fabs(ratio * lock - 1.f) < 0.05f;
  }
  bool ok = writeFloat(handling + kSteeringLockInHandling, rad);
  if (ok && ratioToo_) writeFloat(handling + kSteeringLockRatioInHandling, 1.f / rad);
  if (ok) lock_ = rad;
  return ok;
}

void VehicleMemory::restoreSteerLock() {
  if (!raisedHandling_) return;
  writeFloat(raisedHandling_ + kSteeringLockInHandling, ownLock_);
  if (ratioToo_) writeFloat(raisedHandling_ + kSteeringLockRatioInHandling, ownRatio_);
  raisedHandling_ = nullptr;
}

bool VehicleMemory::writeSteer(int vehicle, float share) {
  unsigned char* veh = address(vehicle);
  if (!veh || !steerOff_ || steerBad_ || !(lock_ > 0)) return false;
  float input = 0, angle = 0;
  if (!readFloat(veh + steerOff_, &input) || !readFloat(veh + steerOff_ + kAngleAfterSteer, &angle) ||
      !(std::fabs(input) <= 1.01f) || !(std::fabs(angle) <= 1.6f)) {
    steerBad_ = true;
    why_ = "steering: value there looks wrong";
    return false;
  }
  sawSteer_ = input;
  sawAngle_ = angle;
  wroteSteer_ = std::fmin(1.f, std::fmax(-1.f, share));
  bool ok = writeFloat(veh + steerOff_, wroteSteer_);
  return writeFloat(veh + steerOff_ + kAngleAfterSteer, wroteSteer_ * lock_) && ok;
}

bool VehicleMemory::write(int vehicle, float revShare, float speedMs) {
  unsigned char* veh = address(vehicle);
  if (!veh) return false;
  if (vehicle != badVehicle_) { rpmBad_ = speedBad_ = false; badVehicle_ = vehicle; }  // one odd car isn't all of them
  bool wrote = false;
  if (revShare < 0) lastWanted_ = -1;
  if (rpmOff_ && !rpmBad_ && revShare >= 0) {
    float rpm = -1, clutch = -1;
    if (!readFloat(veh + rpmOff_, &rpm) || !readFloat(veh + rpmOff_ + kClutchAfterRpm, &clutch) ||
        !(rpm >= 0 && rpm <= 1.5f) || !(clutch >= -0.01f && clutch <= 1.5f)) {
      rpmBad_ = true;  // that isn't GTA's rpm: leave it alone from now on
      why_ = "rev counter: value there looks wrong";
    } else {
      if (vehicle != revVehicle_) { revVehicle_ = vehicle; revFix_ = 0; lastWanted_ = -1; }
      sawRpm_ = rpm;
      sawClutch_ = clutch;
      if (lastWanted_ >= 0) revFix_ = revFixStep(revFix_, lastWanted_, rpm, wroteRpm_);
      float want = std::fmin(1.2f, std::fmax(0.f, revShare));  // a little past the dial's end is allowed
      lastWanted_ = want;
      wroteRpm_ = std::fmin(1.2f, std::fmax(0.f, want + revFix_));
      writeFloat(veh + rpmOff_ + kClutchAfterRpm, 0.f);
      wrote = writeFloat(veh + rpmOff_, wroteRpm_) || wrote;
    }
  }
  if (speedOff_ && !speedBad_ && speedMs >= 0) {
    float now = 0;
    if (!readFloat(veh + speedOff_, &now) || !(std::fabs(now) < 250.f)) {
      speedBad_ = true;
      why_ = "speedometer: value there looks wrong";
    } else {
      sawSpeed_ = now;
      wroteSpeed_ = speedMs;
      wrote = writeFloat(veh + speedOff_, speedMs) || wrote;
    }
  }
  return wrote;
}

std::string VehicleMemory::status() const {
  char b[220], st[140];
  if (!found_) return "dashboard: not linked yet";
  if (!rpmOff_ && !speedOff_ && !steerOff_)
    return std::string("dashboard: off (") + why_ + (enhanced_ ? ", Enhanced)" : ", Legacy)");
  // set = what we wrote, was = what GTA had made of it by the next frame
  std::snprintf(b, sizeof b,
                "dash %s: rev @%X %s set %.2f was %.2f fix %+.2f clutch %.2f | speedo @%X %s set %.1f was %.1f",
                enhanced_ ? "Enh" : "Leg", rpmOff_, rpmBad_ ? "BAD" : "ok", wroteRpm_, sawRpm_, revFix_, sawClutch_,
                speedOff_, speedBad_ ? "BAD" : "ok", wroteSpeed_, sawSpeed_);
  // steering: share of the lock we set, what GTA's input and wheel angle were by the next frame (degrees)
  std::snprintf(st, sizeof st, "~n~steer @%X %s lock %.0f deg%s | set %.2f (%.1f deg) was %.2f (%.1f deg)", steerOff_,
                steerBad_ ? "BAD" : "ok", lock_ * 57.2958f, raisedHandling_ ? " (raised)" : "", wroteSteer_,
                wroteSteer_ * lock_ * 57.2958f, sawSteer_, sawAngle_ * 57.2958f);
  return std::string(b) + st;
}

// ---- the steering test -------------------------------------------------------------------------------------------

void VehicleMemory::findWheelLists(int vehicle) {
  if (vehicle == wheelsVehicle_) return;
  wheelsVehicle_ = vehicle;
  wheelLists_.clear();
  unsigned char* veh = address(vehicle);
  if (!veh) return;
  // a pointer to N wheel pointers, N right after it (Legacy mods: + 0xB40 / 0xB48; Enhanced: wherever it is)
  for (int o = 0x400; o <= 0x2000 && static_cast<int>(wheelLists_.size()) < SteerScan::kMaxLists; o += 8) {
    unsigned char* arr = nullptr;
    int32_t n = 0;
    if (!readPointer(veh + o, &arr) || !aligned8(arr) || !readInt(veh + o + 8, &n) || n < 2 || n > SteerScan::kMaxWheels)
      continue;
    std::vector<unsigned char*> w(static_cast<size_t>(n), nullptr);
    bool ok = true;
    for (int i = 0; i < n && ok; i++) {
      float f = 0;
      unsigned char*& wi = w[static_cast<size_t>(i)];
      ok = readPointer(arr + 8 * i, &wi) && aligned8(wi) && readFloat(wi, &f) &&
           readFloat(wi + 4 * (SteerScan::kSlots - 1), &f);
      for (int j = 0; j < i && ok; j++) ok = w[static_cast<size_t>(j)] != wi;
    }
    if (ok) wheelLists_.push_back({o, n});
  }
}

int VehicleMemory::wheelLists(int vehicle) {
  findWheelLists(vehicle);
  return static_cast<int>(wheelLists_.size());
}

int VehicleMemory::wheelCount(int vehicle, int list) {
  findWheelLists(vehicle);
  return list >= 0 && list < static_cast<int>(wheelLists_.size()) ? wheelLists_[static_cast<size_t>(list)].count : 0;
}

int VehicleMemory::wheelListOffset(int vehicle, int list) {
  findWheelLists(vehicle);
  return list >= 0 && list < static_cast<int>(wheelLists_.size()) ? wheelLists_[static_cast<size_t>(list)].offset : 0;
}

unsigned char* VehicleMemory::wheelAddress(int vehicle, int list, int wheel) {
  if (wheel < 0 || wheel >= wheelCount(vehicle, list)) return nullptr;
  unsigned char* veh = address(vehicle);
  unsigned char *arr = nullptr, *w = nullptr;
  if (!veh || !readPointer(veh + wheelLists_[static_cast<size_t>(list)].offset, &arr) || !aligned8(arr) ||
      !readPointer(arr + 8 * wheel, &w) || !aligned8(w))
    return nullptr;
  return w;
}

bool VehicleMemory::wheelFloat(int vehicle, int list, int wheel, int slot, float& out) {
  unsigned char* w = slot >= 0 && slot < SteerScan::kSlots ? wheelAddress(vehicle, list, wheel) : nullptr;
  return w && readFloat(w + 4 * slot, &out);
}

int VehicleMemory::wheelFloats(int vehicle, int list, int wheel, float* out, int n) {
  if (n <= 0 || n > SteerScan::kSlots) return 0;
  unsigned char* w = wheelAddress(vehicle, list, wheel);  // the wheel found once, then all its floats at once
  return w && readFloats(w, out, n) ? n : 0;
}

bool VehicleMemory::setWheelFloat(int vehicle, int list, int wheel, int slot, float v) {
  unsigned char* w = slot >= 0 && slot < SteerScan::kSlots ? wheelAddress(vehicle, list, wheel) : nullptr;
  return w && writeFloat(w + 4 * slot, v);
}

std::vector<std::string> VehicleMemory::scanWheels(int vehicle, float speedMs, double now, const std::string& model,
                                                   const std::string& file) {
  std::vector<std::string> out;
  if (!address(vehicle)) return {"STEERING TEST: no vehicle memory"};
  if (vehicle != scanVehicle_) {  // a new car: its wheel lists, a fresh scan
    scanVehicle_ = vehicle;
    int most = 0;
    for (int l = 0; l < wheelLists(vehicle); l++) most = std::max(most, wheelCount(vehicle, l));
    scan_.reset(wheelLists(vehicle), most);
  }
  bool moving = speedMs > 2.f;
  float asked = wroteSteer_ * lock_;  // the front wheels' angle we asked GTA for this frame (radians)
  for (int l = 0; l < wheelLists(vehicle); l++)
    for (int i = 0; i < wheelCount(vehicle, l); i++)
      for (int k = 0; k < SteerScan::kSlots; k++) {
        float v = 0;
        if (wheelFloat(vehicle, l, i, k, v)) scan_.add(l, i, k, asked, v, moving);
      }
  scan_.frameDone(moving);

  char b[200];
  std::snprintf(b, sizeof b, "STEERING TEST  %s  wheel lists: %zu  frames: %ld moving, %ld standing", model.c_str(),
                wheelLists_.size(), scan_.samples(true), scan_.samples(false));
  out.push_back(b);
  out.push_back("Steer left and right a few times standing still, then the same while driving slowly");
  auto describe = [&](const SteerScan::Hit& h) {
    char d[120];
    SteerScan::Hit still = scan_.at(h.list, h.wheel, h.slot, false);
    std::snprintf(d, sizeof d, "list +0x%X wheel %d slot +0x%X: follows %.2f x%.2f | standing still %.2f x%.2f",
                  wheelLists_[static_cast<size_t>(h.list)].offset, h.wheel, h.slot * 4, h.corr, h.slope, still.corr,
                  still.slope);
    return std::string(d);
  };
  auto moved = scan_.best(true, 0.9, 4);
  if (moved.empty()) out.push_back("moving: nothing follows the steering yet");
  for (auto& h : moved) out.push_back(describe(h));

  if (!file.empty() && now - scanSavedAt_ > 2.0) {  // the whole picture, for sending
    scanSavedAt_ = now;
    if (FILE* f = std::fopen(file.c_str(), "w")) {
      std::fprintf(f, "GTA %s, vehicle %s, steer field +0x%X, lock %.1f deg\n", enhanced_ ? "Enhanced" : "Legacy",
                   model.c_str(), steerOff_, lock_ * 57.2958f);
      for (auto& wl : wheelLists_) std::fprintf(f, "wheel list at +0x%X, %d wheels\n", wl.offset, wl.count);
      std::fprintf(f, "frames: %ld moving, %ld standing still\n", scan_.samples(true), scan_.samples(false));
      for (int moving2 = 1; moving2 >= 0; moving2--) {
        std::fprintf(f, "\n%s (follows = how closely it moves with the asked angle, x = how much of it):\n",
                     moving2 ? "MOVING" : "STANDING STILL");
        for (auto& h : scan_.best(moving2 == 1, 0.7, 24)) {
          SteerScan::Hit other = scan_.at(h.list, h.wheel, h.slot, moving2 != 1);
          std::fprintf(f, "  list +0x%X wheel %d slot +0x%03X  follows %.3f x%.3f  (%s: %.3f x%.3f)  n %ld\n",
                       wheelLists_[static_cast<size_t>(h.list)].offset, h.wheel, h.slot * 4, h.corr, h.slope,
                       moving2 ? "standing" : "moving", other.corr, other.slope, h.n);
        }
      }
      std::fclose(f);
    }
  }
  return out;
}
