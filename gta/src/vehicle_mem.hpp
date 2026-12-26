// What GTA has no natives for, written straight into the GTA vehicle's memory every frame:
// - the dashboard dials you see in first person: GTA works the rev needle out from its own engine and the
//   speedometer from its own wheels;
// - the front wheels' steering: GTA's own steering input and angle, and its steering lock (largest wheel angle) for
//   the car, so GTA's wheels can turn as far as AC's.
//
// Where in the vehicle GTA keeps them differs between game builds, so it is looked up in GTA's code once, by byte
// patterns from Script Hook V .NET Enhanced (zlib licence, (C) 2015 crosire, kagikn; (C) 2025 Chiheb-Bacha), which
// keeps them current for GTA V Legacy and Enhanced. If a pattern isn't found, or the values read there don't look
// like an rpm, a speed or a steering angle, nothing is written there. Every read and write is guarded, so a wrong
// guess can't crash GTA.
#pragma once
#include <string>
#include <vector>
#include "steer_scan.hpp"

class VehicleMemory {
 public:
  // revShare: 0..1 of GTA's rev scale (< 0: leave GTA's own); speedMs: what the speedometer shows (< 0: leave it).
  // Also lets the GTA engine's clutch out while the rev needle is ours, so GTA's engine doesn't drag its wheels.
  // While driving GTA pulls the rpm towards its own engine's before the dial is drawn: what it made of last frame's
  // value is checked and made up for (revFixStep), so the dial shows revShare.
  // True if the rev needle or the speedometer was written.
  bool write(int vehicle, float revShare, float speedMs);
  // GTA's largest front-wheel angle for this vehicle (its handling's steering lock), radians; 0 if unknown.
  float steerLock(int vehicle);
  // The vehicle's weight in GTA's handling data (fMass), kg; 0 if unknown. Any vehicle, not only the linked one.
  float handlingMass(int vehicle);
  // GTA's front wheels to `share` of its steering lock (-1..1, + = left): its steering input and angle both.
  bool writeSteer(int vehicle, float share);
  // How far GTA's front wheels are turned now, as a share of the lock (+ = left); NaN if unknown.
  float steerShare(int vehicle);
  // This car model's steering lock (radians) until restoreSteerLock (the handling's own value is kept to restore).
  bool setSteerLock(int vehicle, float rad);
  void restoreSteerLock();
  std::string status() const;  // for F7
  bool placesFound() const { return !found_ || rpmOff_ || speedOff_; }  // (not looked yet: not known to be missing)
  // This vehicle's wheels (measured steering): lists of wheel pointers found in it (cached per vehicle), and the
  // floats of each wheel (slot = float index 0..255). All guarded.
  int wheelLists(int vehicle);
  int wheelCount(int vehicle, int list);
  int wheelListOffset(int vehicle, int list);
  bool wheelFloat(int vehicle, int list, int wheel, int slot, float& out);
  int wheelFloats(int vehicle, int list, int wheel, float* out, int n);  // the first n floats in one read
  bool setWheelFloat(int vehicle, int list, int wheel, int slot, float v);
  // The steering test (steer_scan.hpp): looks through this vehicle's wheels for each wheel's own steering angle.
  // Only reads. Returns lines to show; the findings go to `file` every few seconds.
  std::vector<std::string> scanWheels(int vehicle, float speedMs, double now, const std::string& model,
                                      const std::string& file);

 private:
  void find();
  unsigned char* address(int vehicle);
  bool found_ = false;
  bool enhanced_ = false;
  int rpmOff_ = 0, speedOff_ = 0, steerOff_ = 0, handlingOff_ = 0;
  bool rpmBad_ = false, speedBad_ = false, steerBad_ = false;
  int badVehicle_ = 0;  // the car rpmBad_ / speedBad_ were found on (another car is tried afresh)
  unsigned char* (*base_)(int) = nullptr;  // ScriptHookV's getScriptHandleBaseAddress
  std::string why_;
  float wroteRpm_ = -1, sawRpm_ = -1, sawClutch_ = -1, wroteSpeed_ = -1, sawSpeed_ = -1;
  float revFix_ = 0, lastWanted_ = -1;  // made up for GTA's pull on the rpm; what the dial was to show last frame
  int revVehicle_ = 0;
  float lock_ = 0, wroteSteer_ = 0, sawSteer_ = 0, sawAngle_ = 0;
  void findWheelLists(int vehicle);
  unsigned char* wheelAddress(int vehicle, int list, int wheel);
  int wheelsVehicle_ = 0;  // the vehicle wheelLists_ belongs to
  SteerScan scan_;
  int scanVehicle_ = 0;
  struct WheelList { int offset, count; };
  std::vector<WheelList> wheelLists_;  // where in the vehicle a list of its wheels seems to be
  double scanSavedAt_ = 0;
  unsigned char* raisedHandling_ = nullptr;  // handling whose steering lock we changed, and its own values
  float ownLock_ = 0, ownRatio_ = 0;
  bool ratioToo_ = false;
};
