// Reads AC's LinkState from shared memory and turns it into a GTA-space pose for this frame.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include "link_math.hpp"
#include "link_protocol.h"
#include "seqlock.hpp"

struct LinkFrame {
  bool connected = false;  // shared memory present, magic/version right, sane data
  bool fresh = false;      // AC updated it within the last 0.25 s
  Pose pose{};             // GTA space, predicted to "now"
  float headingDeg = 0;    // GTA heading of the car
  float speedKmh = 0, rpm = 0, massKg = 0;
  int gear = 0;
  uint32_t resetCounter = 0;
  float rideHeight = 0;
  float steerDeg = 0, steerLockDeg = 0;
  float gas = 0, brake = 0;
  uint32_t teleportAck = 0;
  int32_t teleportStatus = 0;
  uint32_t tyresBlown = 0;  // AC bits: 1 FL, 2 FR, 4 RL, 8 RR
  // telemetry and fuel (see LinkState)
  float fuel = 0, maxFuel = 0, rpmLimiter = 0, turboBoost = 0;
  float tyreTempC[4] = {}, tyrePsi[4] = {}, tyreWear[4] = {};
  bool absActive = false, tcActive = false;
  float wheelAngleDeg = NAN;  // front wheels' real angle (+ = right), NaN if the AC app can't tell
  std::string carName;        // the AC car's folder name (e.g. ks_bmw_m1), empty if unknown
  std::string carTitle, carBrand, carTags;  // the AC car for car matching (printable characters only)
  float carBhp = 0, carKg = 0;
  int carYear = 0;
  float surfaceGrip[4] = {};  // the ground under each wheel (FL, FR, RL, RR): its grip, 0 = unknown
  uint8_t surfaceType[4] = {};  // ... and what it is (LinkSurface)
  Vec3 velAc{}, fwdAc{}, upAc{};  // AC space, as AC sent them (slip angle for drift scoring)
  std::string problem;  // why connected is false although shared memory exists
};

class LinkClient {
 public:
  // `raw` may be null when the shared memory isn't open (AC not running).
  LinkFrame update(const volatile LinkState* raw, double nowSec);

 private:
  StalenessTracker stale_;
  bool have_ = false;
  LinkState last_{};
  double changedAt_ = 0;
  Quat rot_{0, 0, 0, 1};
  Vec3 angVel_{0, 0, 0};
};
