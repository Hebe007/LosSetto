#pragma once
#include <string>
#include "vehicle_mem.hpp"
#include <vector>
#include "game.hpp"

struct ShvOptions {
  bool tyresBurst = true;
  int keyLink = 0x77, keyDiag = 0x76, keyReset = 0x78;  // F8, F7, F9 (key_link, key_diag, key_reset)
  int keyRewind = 0x74;  // F5 (key_rewind): back a few seconds along the road you drove  // GTA may burst the tyres (spike strips, shots); the AC app blows the same ones  // let GTA damage the car (off: AC is in charge; GTA-only objects can't wreck it)
  bool frozen = false;     // true: GTA physics never moves the car (no flips or pushes), but wheels/speedo don't move
  // Engine sound of this GTA car model, so the engine can run (dashboard, speedometer) almost silently.
  // "off" = engine off as before (no dashboard).
  std::string engineAudio = "voltic";
  std::string iniPath;     // shown by F7 so you can see which file the script reads
  bool iniFound = false;
};

class ShvGame : public Game {
 public:
  explicit ShvGame(ShvOptions o = {}) : opt_(o) {}
  ShvOptions& options() { return opt_; }  // the keys can change while playing (the settings menu)
  bool keysPaused = false;                // a new key is being chosen: no key does its own thing
  bool playerDeadOrArrested() override;
  int playerVehicle() override;
  bool playerOnFoot(Vec3& pos, float& headingDeg) override;
  bool playerIndoors() override;
  bool roadNear(Vec3 near, float maxDist, Vec3& at, float& headingDeg) override;
  void leaveCar(int v) override;
  void drawLabel(float x, float y, const std::string& text) override;
  bool spotFree(Vec3 at, float radius) override;
  int spawnVehicle(const std::string& model, Vec3 pos, float headingDeg) override;
  void putPlayerIn(int vehicle) override;
  bool exists(int vehicle) override;
  void deleteVehicle(int vehicle) override;
  Vec3 position(int vehicle) override;
  void setPose(int vehicle, const Pose& pose) override;
  void disableVehicleControls() override;
  bool groundZ(Vec3 above, float& z) override;
  void drawText(float x, float y, const std::string& text) override;
  bool linkKeyPressed() override;
  bool linkMatchKeyPressed() override { bool m = matchPressed_; matchPressed_ = false; return m; }
  float originHeight(int vehicle) override;
  void setSteer(int vehicle, float bias, bool asInput = true, bool useBias = true) override;
  void setPedals(int vehicle, float gas, float brake) override;
  Quat rotation(int vehicle) override;
  Vec3 forward(int vehicle) override;
  void prepare(int vehicle) override;
  void release(int vehicle) override;
  bool diagKeyPressed() override;
  bool resetKeyPressed() override;
  bool rewindKeyPressed() override;
  std::string diagnostics(int vehicle) override;
  void logHole(Vec3 gtaPos) override;
  void logStuck(const std::string& line) override;
  bool takeHit(int vehicle, Hit& out) override;
  void hold(int vehicle, bool on) override;
  void pushOther(int car, Vec3 dv, float spin) override;
  float massFactor(int vehicle) override;
  VehicleKind kind(int vehicle);  // weight and top speed by class (and handling mass for small ones)
  uint32_t burstTyres(int vehicle) override;
  void syncTyres(int vehicle, uint32_t keepBurst) override;
  bool setDashboard(int vehicle, float revShare, float speedMs) override { return mem_.write(vehicle, revShare, speedMs); }
  bool dashboardFound() override { return mem_.placesFound(); }
  float steerLock(int vehicle) override { return mem_.steerLock(vehicle); }
  bool setSteerDirect(int vehicle, float share) override { return mem_.writeSteer(vehicle, share); }
  void speedEffects(const SpeedFx& fx) override;
  void setCarDamage(int v, CarDamage level) override;
  void damageEngine(int v, float amount) override;
  void logHit(const std::string& line) override;
  void logReset(const std::string& why, Vec3 at) override;
  void logBump(const std::string& line) override;
  void linkStep(const std::string& what, bool first) override;
  void setStage(const char* stage) override;
  void movePlayer(Vec3 at, float headingDeg) override;
  float steerNow(int vehicle) override { return mem_.steerShare(vehicle); }
  int wheelLists(int vehicle) override { return mem_.wheelLists(vehicle); }
  int wheelCount(int vehicle, int list) override { return mem_.wheelCount(vehicle, list); }
  int wheelListOffset(int vehicle, int list) override { return mem_.wheelListOffset(vehicle, list); }
  bool wheelFloat(int vehicle, int list, int wheel, int slot, float& out) override {
    return mem_.wheelFloat(vehicle, list, wheel, slot, out);
  }
  int wheelFloats(int vehicle, int list, int wheel, float* out, int n) override {
    return mem_.wheelFloats(vehicle, list, wheel, out, n);
  }
  bool setWheelFloat(int vehicle, int list, int wheel, int slot, float v) override {
    return mem_.setWheelFloat(vehicle, list, wheel, slot, v);
  }
  // the steering test (F6): searches GTA's wheels for their own steering angle, only reading
  std::vector<std::string> steerScan(int vehicle, float speedMs, double now, const std::string& file) {
    return mem_.scanWheels(vehicle, speedMs, now, modelName(vehicle), file);
  }
  bool setSteerLock(int vehicle, float rad) override { return mem_.setSteerLock(vehicle, rad); }
  std::string modelName(int vehicle) override;
  bool hasModel(const std::string& model) override;
  bool isModel(int vehicle, const std::string& model) override;
  float speedCapKmh(int vehicle) override;
  std::string holesFile;  // set by main: next to the .asi
  std::string stuckFile;
  std::string stepsFile;   // set by main: Documents\GtaAcLink\gta_link_steps.txt (what linking did, last line last)
  std::string hitsFile;    // set by main: Documents\GtaAcLink\gta_link_hits.txt (hits with GTA cars, for tuning)
  std::string resetsFile;  // set by main: Documents\GtaAcLink\gta_link_resets.txt (every automatic reset, and why)
  std::string bumpsFile;   // set by main: Documents\GtaAcLink\gta_link_bumps.txt (bumps the AC car met)

 private:
  ShvOptions opt_;
  bool keyWasDown_ = false;
  bool boostFx_ = false;
  // the first-person speed view: our camera (0 = none) and where GTA's first-person camera sits in the car
  int fpCam_ = 0;
  bool haveFpPlace_ = false;
  Vec3 fpOff_{};
  float fpPitch_ = 0, fpYaw_ = 0, fpFov_ = 50;
  int fpQuiet_ = 0;  // frames since you last looked around (mouse/stick, C, R): GTA's own camera meanwhile
  FpPlace fpPlace_;    // when GTA's first-person camera is home, so its place can be taken
  int fpVeh_ = 0;      // the car fpOff_ belongs to
  int audioSet_ = 0;   // the car given the electric sound last (once per car)
  int hidPlayer_ = 0;  // the player ped hidden while our first-person camera is on (shown again by dropFpCam)
  void dropFpCam();    // GTA's speed-boost screen effect is playing (ours)
  bool gameShake_ = false, cineShake_ = false;  // a road shake we started on GTA's gameplay / cinematic camera
  bool matchPressed_ = false;  // the link key was pressed with Shift held (linkMatchKeyPressed)
  bool diagWasDown_ = false;
  bool resetWasDown_ = false, rewindWasDown_ = false;
  int repairCountdown_ = 0;
  std::vector<std::pair<int, Vec3>> nowVel_, lastVel_;  // the cars around you: their velocity this frame and the last
  CarDamage damage_ = CarDamage::kOff;  // setCarDamage: GTA damage on the linked car
  int blockedFrames_ = 0;   // > 0: GTA is pushing the car back from something; place it directly, frozen
  bool heldFrozen_ = false;
  uint32_t keepTyres_ = 0;  // tyres to leave burst (blown in AC): the once-a-second repair waits
  bool dynamicHit_ = false;  // this frame's contact is a GTA car or pedestrian (handled as a hit, not frozen)
  bool breakable_ = false;   // touching a light movable object (gate, fence): no frozen hold, let GTA break it
  bool bumpsStarted_ = false;  // the bumps file got this session's heading line
  bool hitChecked_ = false;  // takeHit ran since the last setPose (its flags are this frame's)
  int hitFrame_ = 0, breakableEnt_ = 0, breakableFrom_ = 0;  // how long we've been pushing the same object
  bool haveCmd_ = false;
  bool calm_ = false;        // rubbed along a car: catching up with AC's car calmly (calmCatchUp)
  bool scrapeNow_ = false;   // this frame's contact is a scrape along a car going your way (scrapeSameWay) ...
  bool scraped_ = false;     // ... and so was the last one before catching up (calmer still)
  Vec3 cmdVel_{};            // velocity setPose gave the car last frame
  VehicleMemory mem_;
  float acSpeed_ = 0;        // AC car's speed (m/s, flat) at the last setPose
  std::string contact_;      // the last movable object touched and what was done (F7)
};
