// Shared-memory blocks between the CSP car script (AC) and the GTA .asi.
// Layout must match csp/link_layout.lua field for field (tools/tests/test_layout_match.py checks it).
// All vectors are AC world space (Y-up, metres). Writers use the seqlock in seqlock.hpp.
#pragma once
#include <cstdint>

constexpr uint32_t LINK_MAGIC = 0x47544143;  // "GTAC"
constexpr uint32_t LINK_VERSION = 14;

// Names of the memory-mapped files, opened by CSP's ac.writeMemoryMappedFile. CSP's own examples use the
// "AcTools.CSP." prefix, so we do too. tools/linkpeek.py shows whether the GTA side sees the data under this name;
// the GTA side can override it with shm_name in gta_link.ini.
constexpr const char* LINK_STATE_NAME = "AcTools.CSP.GtaAcLink.State.v1";
constexpr const char* LINK_HITS_NAME = "AcTools.CSP.GtaAcLink.Hits.v1";
constexpr const char* LINK_CMD_NAME = "AcTools.CSP.GtaAcLink.Cmd.v1";

// Written by AC (CSP car script) every physics step.
struct LinkState {
  uint32_t magic;
  uint32_t version;
  uint32_t seq;
  uint32_t resetCounter;
  float pos[3];
  float fwd[3];
  float up[3];
  float vel[3];
  float angVel[3];
  float wheelSpin[4];
  float steerDeg;
  float rpm;
  float speedKmh;
  float massKg;
  int32_t gear;  // CSP numbering: -1 reverse, 0 neutral, 1 first
  float rideHeight;  // metres from pos down to the tyre contact plane, along up (0 = unknown)
  float steerLockDeg;  // steering wheel angle at full lock (0 = unknown); steerDeg / steerLockDeg = -1..1
  float gas;    // throttle pedal 0..1
  float brake;  // brake pedal 0..1
  uint32_t teleportAck;    // last LinkCommand.teleportId the AC app handled
  int32_t teleportStatus;  // for that id: 1 = moved, -1 = CSP refused
  uint32_t tyresBlown;     // AC's blown tyres: 1 front left, 2 front right, 4 rear left, 8 rear right
  // telemetry (GTA's on-screen overlay) and fuel (GTA gas stations)
  float fuel;              // litres left
  float maxFuel;           // tank size, litres
  float rpmLimiter;        // rev limit (0 = unknown)
  float turboBoost;        // bar
  float tyreTempC[4];      // core temperature: front left, front right, rear left, rear right
  float tyrePsi[4];        // pressure
  float tyreWear[4];       // 0 = new .. 1 = worn out (CSP's own scale)
  uint32_t flags;          // 1 = ABS working now, 2 = traction control working now
  float wheelAngleDeg;     // the front wheels' real steering angle (+ = right, as steerDeg); <= -900 = unknown
  uint32_t carName[8];     // the AC car's folder name (e.g. ks_bmw_m1): 4 characters per number, first in the
                           // lowest byte, 0 after the end (race best times are kept per AC car)
  float surfaceGrip[4];    // the ground under each wheel (FL, FR, RL, RR): its grip (surfaces.ini FRICTION), 0 = unknown
  uint32_t surfaceTypes;   // ... and what it is, wheel i in byte i: LinkSurface codes
  // the AC car, for car matching (its ui_car.json): packed like carName
  uint32_t carTitle[12];   // its shown name (e.g. "BMW M3 E30"), 48 characters
  uint32_t carBrand[6];    // brand, 24 characters
  uint32_t carTags[16];    // its class then its tags, lowercase, comma-separated (e.g. "street,drift,rwd"), 64
  float carBhp;            // power (0 = unknown)
  float carKg;             // weight (0 = unknown)
  uint32_t carYear;        // (0 = unknown)
};
// what's under a wheel (LinkState.surfaceTypes)
enum LinkSurface : uint8_t {
  kSurfaceUnknown = 0, kSurfaceRoad, kSurfaceKerb, kSurfaceGrass, kSurfaceGravel, kSurfaceSand, kSurfaceSnow,
  kSurfaceIce, kSurfaceOther
};
constexpr int kCarNameChars = 32;

// Written by the GTA .asi: requests for the AC app (AC space).
struct LinkCommand {
  uint32_t magic;
  uint32_t version;
  uint32_t seq;
  uint32_t teleportId;  // new id = please move the AC car
  float pos[3];
  float fwd[3];
  uint32_t blowId;    // new id = please blow the tyres in blowMask (spike strips, shot tyres in GTA)
  uint32_t blowMask;  // same bits as LinkState.tyresBlown
  uint32_t fuelId;    // new id = please add fuelAdd litres (refuelling at a GTA gas station)
  float fuelAdd;
  uint32_t massId;    // new id = please make the AC car massFactor x its own weight (ballast), e.g. 2 for a truck
  float massFactor;   // 1 = its own weight
  uint32_t options;   // switches for the AC app: 1 = keep the tyres at their working temperature, 2 = hold the car
                      // still (a race's countdown; the AC app lets go after a few seconds anyway)
  float speedCapKmh;  // the AC car's top speed while shown as a heavy GTA vehicle (truck, bus); 0 = none
};

// GTA -> AC: hits from GTA traffic and pedestrians on your car (AC space; impulse in N*s, point in world).
// Created by the AC app, written by the GTA .asi. Ring of 16: count only ever grows, hit i lives at
// point/impulse[(i % 16) * 3 .. + 2]. Flat arrays so CSP Lua can map it.
constexpr uint32_t kHitRing = 16;
struct HitBlock {
  uint32_t seq;
  uint32_t count;
  float point[48];
  float impulse[48];
};
