// The GTA car that follows AC. Owns linking, unlinking, freezing and the on-screen text.
#pragma once
#include "bump_log.hpp"
#include "car_match.hpp"
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include "game.hpp"
#include "link_client.hpp"
#include "measured_steering.hpp"

constexpr double kVersionSayAfter = 3.0;  // linked this long with the dashboard not found: say why
constexpr float kSweepHandsOnDeg = 15.f;  // AC's steering wheel turned more than this: you're steering (no measuring)
constexpr double kSweepWaitSeconds = 3.5;  // steering all along: after this long, learn from your driving instead
constexpr float kSpawnHereMeters = 30.f;  // F8 on foot further than this from the AC car: the car comes to you
constexpr float kRoadNear = 40.f, kRoadNearIndoors = 120.f;  // ... on a road this close (in a building: outside)
constexpr float kBesideYou = 4.f;          // ... or (no road near, outdoors) this far to your right
constexpr float kSpawnClear = 3.f;         // ... where no car stands within this
constexpr float kRoadEdge = 4.f;           // ... (the road node taken: this far from it towards you)
constexpr double kOutsideWait = 1.5;       // in a building: you're put out at the road first, the car after this long
constexpr float kTeleportUnlinkMeters = 20.f;  // GTA moved the car this far by itself in one frame
constexpr float kStandingKmh = 10.f;   // AC's car put back at its start stands (slower than this)
constexpr double kRoofSeconds = 3.0;   // on its roof or side, (nearly) stopped this long: back on its wheels
constexpr double kMessageSeconds = 4.0;
constexpr double kHeightSeconds = 5.0;        // after linking: the AC car's height above the road is looked at this long,
constexpr double kHeightSteadySeconds = 0.3;  // ... until it has stayed the same this long
constexpr float kHeightSteady = 0.01f;        // ... (within 1 cm)
constexpr double kRewindSeconds = 5.0;   // F5 goes back this far (again: further)
constexpr float kMaxGtaSteerLock = 1.22f;  // radians (70 degrees): as far as GTA's wheels are ever let turn
constexpr float kGtaSteerShare = 0.75f;    // GTA's wheels turn about 3/4 of its steering input (measured in game)
constexpr float kSoftEndSharpness = 4.f;   // soft end: how long GTA's steering stays even before it eases off
constexpr double kAheadMost = 0.3;       // s: a hit's new speed shown ahead of AC at most this long ...
constexpr float kAheadArrived = 0.6f;     // ... or until AC's velocity has changed by this much of it
constexpr float kMostSpin = 6.f;          // rad/s: the most one hit turns you (MAX_SPIN in the AC app)
// rad/s (200 deg/s): a hit never leaves you turning faster than this (26 Dec: "sometimes also it just spins you a lot,
// a lot"; the big ones came to 230-360). Already turning faster: it adds nothing.
constexpr float kMostHitSpin = 3.5f;
constexpr float kPushedSpare = 2.f;        // m/s: a car you push may end up this much faster than you at most
constexpr float kIntoGround = 0.5f;      // m: GTA's ground this far above the car's middle is inside the car ...
constexpr double kIntoGroundFor = 0.03;  // ... for this long (two frames): it's going into the ground - put back
constexpr float kHillRise = 1.f;          // m: the ground risen this much over where the car last stood: a mountainside
constexpr double kIntoHillWithin = 0.5;   // s: ... and it stood there at most this long ago
constexpr double kHillStop = 0.5;         // s: and held still there this long
constexpr float kHillBack = 6.f;          // m: put back this far before where it went in
constexpr float kSlowPush = 3.f;           // m/s: touching a car slower than this is pushing it, not crashing
constexpr float kPushWeight = 0.75f;       // ... and it counts this x its weight (it rolls; a crash doesn't)
// a 5-star chase: a hit harder than this (m/s between you) knocks off engine health, this much per m/s more (at most
// this much a hit): 20 m/s ~430, so three of those and it burns
constexpr float kEngineHitFrom = 8.f, kEnginePerMs = 36.f, kEngineHitMost = 900.f;
constexpr float kMaxPushedSpin = 2.f;      // rad/s: the most a hit makes a GTA car spin
// Soft end of the steering: x = GTA's steering input asked for (0..), atFull = what's asked at AC's full lock. Even
// (x) for small steering, then easing off smoothly so 1 (GTA's full lock) comes at atFull, not before. atFull <= 1:
// no change (only cut at 1).
float softSteerEnd(float x, float atFull);
// The change of velocity for a car you hit, cut so it doesn't end up faster than max(its speed, yours) + spare.
Vec3 capPushed(Vec3 vOther, Vec3 dv, Vec3 vMine);

// Tuning from gta_link.ini.
struct PuppetOptions {
  float heightTrim = 0;     // extra metres to lift the GTA car, on top of the automatic match
  std::string gameVersion;  // GTA's version (its exe's file version), for messages
  bool steerInvert = false;  // flip steering if GTA's wheels turn the wrong way
  float steerScale = 1;     // GTA wheel angle per AC wheel angle (lower if GTA hits full lock too early)
  bool steerMatch = true;   // GTA's front wheels at AC's real wheel angle, against GTA's own lock (steerScale unused)
  bool steerFullLock = false;  // ... and GTA's lock raised (while linked) when AC's wheels turn further (off: raising
                               // it made GTA turn its wheels less, not more)
  float wheelTurn = 1.5f;     // GTA's wheels turn this x AC's real angle (to taste: at 1 they looked far too small)
  bool steerSoftEnd = true;   // GTA's full lock comes with AC's full lock (the steering eases off towards the end)
  float wheelTurnSeen = 1.f;  // once GTA's wheels are measured: they show this x AC's real angle
  int knownWheelList = 0, knownWheelSlot = -1;  // where GTA keeps the wheels' angle, found before (0 / -1: unknown)
  std::map<std::string, std::string> steerByModel;  // each GTA model's measured steering (slotToText), from before
  float steerOffset = 0;    // added to the centre (-1..1, + = left) if GTA's wheels aren't straight
  bool pedals = true;       // pass AC's throttle/brake to GTA (rev counter, brake lights)
  float steerLead = 0.06f;  // seconds to steer ahead of AC, hiding GTA's own steering smoothing (0 = off)
  bool steerInput = true;   // also steer GTA's wheels through its steering input (off: the steer bias alone)
  bool autoReset = true;    // under the map for over a second: put the car back on its wheels right there
  float hitStrength = 1;    // how hard GTA traffic and pedestrians push your AC car (0 = not at all)
  float hitSideways = 1.0f;  // extra for the sideways part of a hit (AC's tyres soak up sideways shoves at once)
  float hitSpin = 0.6f;       // how much off-centre hits spin your car (0 = never; 1 = the real lever)
  bool hitUsesGtaWeight = true;  // hits act on the GTA vehicle's weight (bike, truck) rather than the AC car's
  float trafficPush = 1;      // how much the GTA cars you hit get shoved and spun (0 = only GTA's own physics)
  float trafficWeight = 1.2f;  // GTA cars count this x their weight in a hit (tyres and brakes resist a shove; 2 until
                              // 2 Dec: a car then acted like a van, and a truck pushed little harder than a car)
  bool warmTyres = false;      // the AC app keeps the tyres at their working temperature
  bool gtaDamage = true;        // GTA dents your car (the looks only: it can't be wrecked; F6 "car_damage")
  bool carDamage = false;      // GTA's full damage for now (main: during a 5-star chase)
  bool holdCar = false;        // the AC app holds the car still (a race's countdown: no going before GO)
  float speedEffects = 1.f;    // motion blur and road shake growing with speed (0 = off; speed_fx.hpp)
  bool matchCar = false;       // F8 links the GTA lookalike of the AC car (Shift+F8 does it once)
  std::vector<MatchRule> matchList;  // the player's own lookalikes (car_match.txt), before the built-in list
  float fpView = 2;            // first-person speed view: 0 off, 1 normal, 2 strong (speed_fx.hpp fpViewDegrees)
  float speedBoostFrom = 0;    // GTA's speed-boost screen effect from this speed (km/h; 0 = off)
  bool speedFxPaused = false;  // a menu is open: no speed effects
  bool vehicleWeight = true;  // the AC car gets heavier/lighter by the kind of GTA vehicle (truck, motorbike)
  bool vehicleTopSpeed = true;  // ... and no faster than that kind of vehicle goes (vans, trucks, buses)
  bool hudLine = true;        // the small speed/gear/rpm line (off while the telemetry panel shows)
  bool dashRpm = true;        // GTA's rev needle shows AC's rpm (AC's rev limiter = the end of GTA's scale)
  float dashRpmScale = 1;     // rev needle x this (to match the numbers on a GTA car's dial)
  bool dashRpmReal = true;    // the needle at the real rpm (dashRpmDialEnd); off: AC's limiter at the end x scale
  float dashRpmDialEnd = 7000;  // the number at the end of this GTA car's rev dial (kept per car by the menu)
  float dashNeedleAtEnd = -1;   // GTA's needle value at that number (this car); <= 0: from the dial (pattern.hpp)
  bool needleTest = false;    // hold GTA's rev needle at fixed values in turn (to read the dial and work out the rule)
  float needleHold = -1;      // >= 0: hold GTA's rev needle at this value (the rev dial prompt shows its last number)
  bool dashSpeed = true;      // GTA's speedometer shows AC's speed
  float dashSpeedScale = 1;   // speedometer x this (GTA's dials differ per car; kept per car by the settings menu)
  float hitFriction = 0.5f;   // cars scraping along each other drag and turn each other (0 = only the push apart;
                              // 0.3 until round 26: "glides past opponent cars too much")
  std::string linkKey = "F8", resetKey = "F9", rewindKey = "F5";  // key names for on-screen messages
};

class Puppet {
 public:
  // Both cars onto this spot (GTA position, GTA heading in degrees), upright, the AC car moved too - also from a few
  // metres away (a race's start: round 23, a small move by the GTA car alone was undone the next frame). False if
  // not linked or AC can't be asked.
  bool placeAt(Vec3 pos, float headingDeg, double now);
  // heightTrim: extra metres to lift the GTA car (gta_link.ini height_trim), on top of the automatic match.
  Puppet(Game& game, std::string model, PuppetOptions opt = {})
      : g_(game), ms_(game), model_(std::move(model)), opt_(opt) {}
  // measured steering found where GTA keeps the wheels' angle (once, to save it): its place in the vehicle
  // measured steering found something new: where (for every car) and this model's own result (to save)
  bool wheelSlotFound(int& listOffset, int& slot, std::string& model, std::string& modelResult);
  // the last GTA car you hit and the speed between you then (m/s); true once per hit
  bool takeCarHit(int& car, float& speedMs);
  // shmStatus: why the shared memory isn't open (shown when F8 can't link), empty if unknown.
  // cmd: requests to the AC app (teleport), null if unavailable.
  // hits: where GTA traffic hits go to the AC app, null if unavailable.
  void tick(double nowSec, const volatile LinkState* raw, const std::string& shmStatus = "",
            volatile LinkCommand* cmd = nullptr, volatile HitBlock* hits = nullptr);
  int hitsSent() const { return hitsSent_; }
  bool linked() const { return veh_ != 0; }
  // busy bringing the AC car to where GTA's car was moved (a teleport), so not ready to race yet
  bool moving() const { return followVeh_ != 0 || pendingVeh_ != 0; }
  PuppetOptions& options() { return opt_; }
  void setModel(const std::string& m) { model_ = m; }  // the GTA car F8 links (F6's car chooser), from the next link  // the settings menu changes these while you drive
  const LinkFrame& frame() const { return frame_; }  // what AC sent this frame (telemetry, drift, fuel)
  int vehicle() const { return veh_; }
  void requestFuel(float litres);  // ask the AC app to add fuel (refuelling at a GTA pump)
  void requestMass(float factor);  // ask the AC app to make the car factor x its own weight
  const std::string& message() const { return msg_; }

 private:
  void link(const LinkFrame& f, double now, const std::string& shmStatus, bool lookalike);
  void unlink(const std::string& why, double now);
  bool swapToLookalike(const LinkFrame& f, double now, volatile LinkCommand* cmd, bool shift);
  void relink(const LinkFrame& f, int in, double now, volatile LinkCommand* cmd, bool lookalike);
  CarMatch lookalikeOf(const LinkFrame& f) const;
  std::string alreadyLookalike(const LinkFrame& f);
  bool calibrate(const LinkFrame& f, double now);
  bool acHeight(const LinkFrame& f, float& acH);
  void settleHeight(const LinkFrame& f, double now);
  bool offMap(Vec3 carPos);
  void requestTeleport(int vehicle, volatile LinkCommand* cmd, double now, float knownGround = NAN);
  void followTeleport(const LinkFrame& f, double now);  // a trainer moved the car: wait for ground, move AC there
  void finishTeleport(const LinkFrame& f, double now);
  void adopt(const LinkFrame& f, double now, const std::string& why);
  void resetHere(double now, bool off);  // send the AC car upright onto GTA's ground at the current spot
  void rewind(double now);
  void backToRoad(double now);  // AC put the car back at its start by itself: to the newest place you drove fine
  bool putAt(Vec3 pos, Vec3 fwd, double now);  // AC car upright onto GTA's ground there, facing fwd  // back kRewindSeconds along the trail of places you drove fine, standing still
  bool sendTeleport(Vec3 acPos, Vec3 acFwd);  // take over the car you're in  // car well below GTA's ground with nothing right under it  // sets lift_ from both cars' heights; false = try again
  void feedHit(const LinkFrame& f, double now);
  Pose shownPose(const LinkFrame& f, double now);  // last_, with a hit AC hasn't answered yet already in it
  void feedTyres(const LinkFrame& f, double now);  // GTA burst a tyre: ask the AC app to blow it too
  void writeCommand();  // GTA car/pedestrian hit our car: tell the AC app
  void say(const std::string& m, double now) { msg_ = m; msgUntil_ = now + kMessageSeconds; }

  Game& g_;
  MeasuredSteering ms_;
  int msVehicle_ = 0;          // the car ms_ measures
  bool dashOk_ = false;  // GTA's dials take AC's values (so GTA's own engine needn't rev)
  bool steerMatched_ = false;  // this frame's steering came from AC's wheel angle and GTA's lock
  float steerSeen_ = NAN;      // where GTA's wheels were (share of its lock) last frame, for F7
  float askNow_ = 0;           // GTA's steering input asked for this frame (after the soft end), for F7
  float acLockRad_ = 0;        // AC's front-wheel angle at full lock (from its steering ratio), 0 = not known yet
  std::string model_;
  PuppetOptions opt_;
  float lift_ = 0;
  bool showDiag_ = false;
  bool wasOffMap_ = false;
  bool onGround_ = false;   // offMap: GTA's ground right under the car's middle this frame
  bool intoGround_ = false; // offMap: GTA's ground kIntoGround or more above the middle (inside the car)
  float intoDepth_ = 0;
  bool intoHill_ = false;   // offMap: inside a mountainside (nothing under the car, the ground over it risen steeply)
  double intoHillSince_ = -1;
  bool backFromHill(double now);
  double intoSince_ = -1;
  struct { Vec3 pos{}; float heading = 0, kmh = 0; bool known = false; Vec3 vel{}; double t = 0; } lastOnGround_;  // for the resets log
  double offSince_ = -1, lastReset_ = -10, sunkSince_ = -1;
  double roofSince_ = -1;
  double measureSince_ = -1;
  CarDamage damageOn_ = CarDamage::kOff;  // what setCarDamage last put in force on veh_ (prepare(): off)
  bool versionSaid_ = false;   // "this GTA version isn't known" said already (once a session)
  double dashOffSince_ = -1;   // linked with the dashboard not found since   // the steering sweep (and the car held) since      // lying on its roof (or side), slow, since
  double troubleAt_ = -100;    // last frame the car was off the map or on its roof
  Vec3 acPrev_{};              // AC's position last frame, to see AC move the car by itself
  double acPrevAt_ = 0;        // ... when that was
  float acPrevKmh_ = 0;        // ... and how fast it went
  bool haveAcPrev_ = false;
  float prevBias_ = 0;
  double prevBiasAt_ = -1;
  float steerRate_ = 0;        // how fast the steering moves (per second), from AC's own updates only
  float acRad_ = NAN;          // AC's front-wheel angle, lightly smoothed
  double acRadAt_ = -1;
  volatile LinkCommand* cmd_ = nullptr;
  volatile HitBlock* hits_ = nullptr;
  int carHit_ = 0;       // the last GTA car you hit (for the police chase), until taken
  bool fxOn_ = false;
  bool boostOn_ = false;  // the speed-boost effect is on (it goes off kSpeedBoostOffBelow under its speed)    // speed effects were on last frame
  std::string matchLine_;  // F7: what car matching picked and why (empty: the usual car)
  bool lookalike_ = false;  // linked to a lookalike: no GTA-vehicle weight or top speed for the AC car
  float carHitSpeed_ = 0;
  LinkFrame frame_{};
  LinkCommand cmdOut_{};      // what we last wrote to the command block (teleport and tyre requests together)
  bool cmdStarted_ = false;
  uint32_t blowPending_ = 0;
  uint32_t knownBurst_ = 0;
  float sentMass_ = 1;          // weight factor last asked of the AC app
  float sentCap_ = 0;          // LinkCommand.speedCapKmh last written
  uint32_t sentOptions_ = 0;    // LinkCommand.options last written   // GTA tyres already handled (asked AC / kept burst to match AC)  // tyres asked to blow that AC doesn't report blown yet
  double blowSentAt_ = 0;
  double hitQuietUntil_ = 0;
  // a hit's change of speed, shown on the GTA car at once until AC's car has it too (round 25: meanwhile the GTA car
  // rammed on at the old speed, shoving an oncoming car again every frame)
  Vec3 aheadDv_{};
  Vec3 aheadAcVel_{};          // AC's velocity when it was sent (GTA space)
  double aheadSince_ = -1;     // < 0: none
  float aheadSpin_ = 0;        // rad/s: the turning it gave, the same (26 Dec: a swinging tail kept ramming the other car)
  int hitsSent_ = 0;
  int snags_ = 0;  // hits whose direction came from the car bodies, not GTA's push (wheels clipping)
  bool adopted_ = false;       // the car you were in, not one we spawned
  int madeVeh_ = 0;            // the last car we spawned for you (Shift+F8 swaps it; your own cars stay)
  int pendingVeh_ = 0;         // waiting for the AC app to move the AC car here
  bool pendingSpawned_ = false;  // ... and it's a car we spawned where you stood (deleted on unlink)
  double outsideAt_ = 0;       // F8 in a building: you were put out at the road, the car comes at this time
  bool outsideLookalike_ = false;  // ... the lookalike (Shift+F8)
  bool cameOut_ = false;       // linking right after that: you go in the car
  double stepsFineAt_ = 0;     // then "linked and fine" goes in the link steps file
  std::vector<const char*> stagesNoted_;  // ... meanwhile each part of the frame noted the first time it runs
  int linkedFrames_ = 0;       // ... and a few frame counts
  void stage(const char* s);
  void watchSteps(double now);
  struct Crumb { Vec3 pos, fwd; double t; };
  std::vector<Crumb> crumbs_;  // places you drove fine (every 0.5 s, last ~75 s)
  BumpWatch bumps_;            // jolts the AC car meets, for gta_link_bumps.txt
  double lastCrumb_ = 0, lastFallAt_ = -100, stopUntil_ = -1;
  Vec3 lastFall_{};
  int followVeh_ = 0;          // held after a trainer teleport, until GTA's ground there has loaded
  double followSince_ = 0;
  Vec3 followPos_{};
  uint32_t teleportId_ = 0;
  double pendingSince_ = 0;
  float gtaH_ = 0;
  bool calPending_ = false;
  double calUntil_ = 0;        // the height is measured until then, or until it has settled
  float acH_ = 0;              // the AC car's height the lift was worked out with
  float steadyH_ = 0;          // ... and the one measured since steadySince_ (-1: none yet)
  double steadySince_ = -1;
  std::string heightMsg_;      // the link message with it
  LinkClient client_;
  int veh_ = 0;
  bool haveLast_ = false;
  Pose last_{};
  std::string msg_;
  double msgUntil_ = 0;
};
