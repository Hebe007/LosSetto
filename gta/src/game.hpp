// Everything the puppet needs from GTA, behind an interface so the logic is testable without the game.
// The real implementation (game_shv.cpp) calls ScriptHookV natives; tests use a fake.
#pragma once
#include "speed_fx.hpp"
#include <cmath>
#include <cstdint>
#include <string>
#include "link_math.hpp"

// How heavy and fast the AC car may be as a kind of GTA vehicle. By GET_VEHICLE_CLASS (cars stay x1, so an AC car
// keeps its own weight in any car), except a small vehicle in a heavy class (a lawnmower, golf cart or forklift among
// the utility trucks, under kLightVehicleKg in GTA's handling data): that counts as an ordinary car.
//   massFactor: x the AC car's weight (0.4..3, what the AC app's ballast allows); capKmh: top speed (0 = none);
//   hitMass: kg it counts as in a crash.
struct VehicleKind { float massFactor, capKmh, hitMass; };
// GTA's damage on your car: none (prepare()'s damage-proof car, kept like new), the looks only (dents, glass, parts
// coming off; it can't be wrecked or catch fire), or all of it (a 5-star chase: they can wreck you)
enum class CarDamage { kOff, kLooks, kFull };
// handlingKg: fMass (<= 0 unknown); gtaTopKmh: GTA's estimated top speed for it (<= 0 unknown).
VehicleKind vehicleKind(int vehicleClass, float handlingKg, float gtaTopKmh);  // in puppet.cpp
constexpr float kLightVehicleKg = 2000.f;  // lighter than this in a heavy class (utility, vans, ...): not a truck

class Game {
 public:
  virtual ~Game() = default;
  virtual bool playerDeadOrArrested() = 0;
  virtual int playerVehicle() = 0;  // 0 when on foot
  virtual bool playerOnFoot(Vec3& /*pos*/, float& /*headingDeg*/) { return false; }  // where you stand, if on foot
  virtual bool playerIndoors() { return false; }  // in a building (never spawn a car there: GTA crashed, round 20)
  virtual void movePlayer(Vec3 /*at*/, float /*headingDeg*/) {}  // you, on foot, put there (on the ground)
  // what linking is doing now (Documents\GtaAcLink\gta_link_steps.txt): if GTA crashes, the last line says where
  virtual void linkStep(const std::string& /*what*/, bool /*first*/ = false) {}
  virtual void setStage(const char* /*stage*/) {}  // the part of the frame running now (named if GTA crashes in it)
  // the nearest road within maxDist of a spot (where a car can stand, and which way the road goes)
  virtual bool roadNear(Vec3 /*near*/, float /*maxDist*/, Vec3& /*at*/, float& /*headingDeg*/) { return false; }
  virtual void leaveCar(int vehicle) { release(vehicle); }
  virtual bool spotFree(Vec3 /*at*/, float /*radius*/) { return true; }  // no car standing there
  virtual void drawLabel(float x, float y, const std::string& text) { drawText(x, y, text); }  // text on a box  // a car we spawned: left there as an ordinary GTA car
  // Spawns `model` at a GTA position/heading, returns the vehicle handle or 0 on failure.
  virtual int spawnVehicle(const std::string& model, Vec3 pos, float headingDeg) = 0;
  virtual void putPlayerIn(int vehicle) = 0;
  virtual bool exists(int vehicle) = 0;
  virtual void deleteVehicle(int vehicle) = 0;
  virtual Vec3 position(int vehicle) = 0;
  virtual void setPose(int vehicle, const Pose& pose) = 0;
  virtual void disableVehicleControls() = 0;  // call every frame while linked
  virtual bool groundZ(Vec3 above, float& z) = 0;  // false when GTA finds no ground
  virtual void drawText(float x, float y, const std::string& text) = 0;  // screen 0..1
  virtual bool linkKeyPressed() = 0;  // edge-triggered toggle key (F8)
  virtual bool linkMatchKeyPressed() { return false; }  // the same with Shift held: link the AC car's lookalike
  // Height of the vehicle's origin above its wheels' ground contact (measured right after spawning).
  virtual float originHeight(int vehicle) = 0;
  // Front wheel angle as GTA steer bias: -1 full right .. +1 full left. Call every frame.
  // asInput: also feed it in as the player's steering input (GTA animates its wheels from that too).
  // useBias: also GTA's steer bias (it adds to the input: false when the input alone has to be exact).
  virtual void setSteer(int vehicle, float bias, bool asInput = true, bool useBias = true) = 0;
  // Throttle and brake 0..1 as player input: GTA revs its engine (rev counter) and lights the brake lights.
  virtual void setPedals(int vehicle, float gas, float brake) = 0;
  virtual Quat rotation(int vehicle) = 0;
  virtual Vec3 forward(int vehicle) = 0;  // the way the car points, GTA space
  // Make an existing car (the one you're in) ready to follow AC / give it back afterwards.
  virtual void prepare(int vehicle) = 0;
  virtual void release(int vehicle) = 0;
  virtual void hold(int vehicle, bool on) = 0;  // freeze in place (so it doesn't fall while the ground loads)
  // F7 diagnostics: what GTA itself reports about the car (speed, engine) and the settings it runs with.
  virtual bool diagKeyPressed() = 0;
  virtual bool resetKeyPressed() = 0;  // F9: put the AC car back on its wheels right here
  virtual bool rewindKeyPressed() { return false; }  // F5: back a few seconds along the road you drove
  virtual std::string diagnostics(int vehicle) = 0;
  // Remember a spot where the car fell through the generated track (appended to gta_link_holes.txt).
  virtual void logHole(Vec3 gtaPos) = 0;
  virtual void logStuck(const std::string& line) = 0;
  // A GTA car or pedestrian hit our car since the last setPose: the velocity we gave it, the velocity GTA's
  // physics left it with, the other's velocity now, its rough mass, where they touched, the direction from the
  // other's centre to ours (all GTA space). False if no such hit.
  // point: where on our car's body it landed (for the spin); centre: our car's centre.
  // ownMass: a typical weight for the GTA vehicle you're in (by its class), 0 if unknown.
  // otherMass: a pedestrian's or object's weight, or the GTA car's typical weight for its class (the puppet makes
  // cars count heavier: tyres and brakes resist being shoved, traffic_weight)
  struct Hit {
    Vec3 vCommanded, vAfter, vOther, point, away, centre;
    float otherMass;
    float ownMass = 0;
    int other = 0;            // the GTA car (0 for a pedestrian: they ragdoll by themselves)
    Vec3 otherCentre{};
    Vec3 body{};              // passing side by side: passingNormal of the two cars' boxes (way they push apart), else zero
    // the other's velocity the frame before (GTA's physics has already worked the crash into vOther; head-on into a
    // bus, it had nearly stopped it: round 22); otherBefore false: not known (then worked out from GTA's push)
    Vec3 vOtherBefore{};
    bool otherBefore = false;
    Vec3 square{};            // driven into each other: squareNormal of the two cars' boxes, else zero
    float inward = 0;         // m/s: how much of GTA's push was changed because it pointed into the other car
  };
  virtual bool takeHit(int vehicle, Hit& out) = 0;
  // Give another GTA car its share of a crash: change of velocity (GTA space) and of yaw rate (rad/s).
  virtual void pushOther(int car, Vec3 dv, float spin) = 0;
  // How heavy this kind of GTA vehicle is compared with a normal car (truck 2.2, motorbike 0.55, ...).
  virtual float massFactor(int vehicle) = 0;
  // Tyres GTA has burst (spike strips, shots), as AC bits: 1 front left, 2 front right, 4 rear left, 8 rear right.
  virtual uint32_t burstTyres(int vehicle) = 0;
  // Leave the tyres in keepBurst burst (they're blown in AC too) and fix any other burst ones (AC was repaired).
  virtual void syncTyres(int vehicle, uint32_t keepBurst) = 0;
  // GTA's dashboard dials: rev needle 0..1 of GTA's scale (< 0: GTA's own) and speedometer in m/s (< 0: GTA's own).
  // Call every frame. False if this GTA version can't be set (then GTA keeps its own values).
  virtual bool setDashboard(int /*vehicle*/, float /*revShare*/, float /*speedMs*/) { return false; }
  // the dashboard's places in GTA's memory were found (this GTA version is one the patterns know)
  virtual bool dashboardFound() { return true; }
  // GTA's wheels in its memory (measured steering): lists of wheels the vehicle seems to have, each wheel a row of
  // floats (slot 0..255). Defaults: none known.
  virtual int wheelLists(int /*vehicle*/) { return 0; }
  virtual int wheelCount(int /*vehicle*/, int /*list*/) { return 0; }
  virtual int wheelListOffset(int /*vehicle*/, int /*list*/) { return 0; }  // where in the vehicle (for saving)
  virtual bool wheelFloat(int /*vehicle*/, int /*list*/, int /*wheel*/, int /*slot*/, float& /*out*/) { return false; }
  // the wheel's first n floats in one go (the measuring scan); how many could be read
  virtual int wheelFloats(int vehicle, int list, int wheel, float* out, int n) {
    int got = 0;
    while (got < n && wheelFloat(vehicle, list, wheel, got, out[got])) got++;
    return got;
  }
  virtual bool setWheelFloat(int /*vehicle*/, int /*list*/, int /*wheel*/, int /*slot*/, float /*v*/) { return false; }
  // GTA's largest front-wheel angle for this vehicle (its steering lock), radians; 0 if unknown.
  virtual float steerLock(int /*vehicle*/) { return 0; }
  // GTA's front wheels straight to `share` of that lock (-1..1, + = left), past GTA's own steering smoothing.
  virtual bool setSteerDirect(int /*vehicle*/, float /*share*/) { return false; }
  // speed effects this frame (motion blur, road shake); fx.on false = all off (GTA's own look)
  virtual void speedEffects(const SpeedFx& /*fx*/) {}
  virtual void setCarDamage(int /*vehicle*/, CarDamage /*level*/) {}  // GTA damage on your car from now on
  // an automatic reset happened (why, where): written to a log (Documents\GtaAcLink\gta_link_resets.txt)
  virtual void logHit(const std::string& /*line*/) {}  // a hit with a GTA car (gta_link_hits.txt)
  virtual void logReset(const std::string& /*why*/, Vec3 /*at*/) {}
  // a bump the AC car met (bump_log.hpp's line): Documents\GtaAcLink\gta_link_bumps.txt
  virtual void logBump(const std::string& /*line*/) {}
  // knocks this much off your car's engine health (GTA: 1000 like new, below 0 it burns, then it blows up)
  virtual void damageEngine(int /*vehicle*/, float /*amount*/) {}
  // How far GTA's front wheels are turned now, as a share of its lock (+ = left); NaN if unknown.
  virtual float steerNow(int /*vehicle*/) { return NAN; }
  // Let this car's front wheels turn up to `rad` (GTA's steering lock for its model, until release). False if not.
  virtual bool setSteerLock(int /*vehicle*/, float /*rad*/) { return false; }
  // The vehicle's model name (e.g. "ZR350"), for settings kept per car; empty if unknown.
  virtual std::string modelName(int /*vehicle*/) { return ""; }
  // By the name cars are spawned with (not always the name above): this GTA has it / this car is one.
  virtual bool hasModel(const std::string& /*model*/) { return true; }
  virtual bool isModel(int /*vehicle*/, const std::string& /*model*/) { return false; }
  // How fast this kind of GTA vehicle should go at most (km/h) when the AC car plays it (trucks, buses); 0 = no limit.
  virtual float speedCapKmh(int /*vehicle*/) { return 0; }  // one line per F9 press, to see why the car got stuck
};
