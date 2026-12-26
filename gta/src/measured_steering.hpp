// Measured steering: where GTA keeps each front wheel's own angle, and how much of what it's asked this GTA car
// really shows. On linking a standing car the script sweeps GTA's steering itself (full left, full right, centre:
// like a wheel calibrating at start-up) and watches every float of every wheel (SteerScan); the angle is the slot
// that follows on the front wheels while the rear ones stay still. If GTA doesn't update its wheels standing still,
// the slot is found from your own steering in the first seconds of driving, and then standing still the script
// writes the angle there itself (only while reading it back shows GTA keeps it).
#pragma once
#include <string>
#include <vector>
#include "game.hpp"
#include "steer_scan.hpp"

struct WheelSlot {
  int list = -1, slot = -1;
  std::vector<int> front;  // the wheels that steer (follow the slot)
  float share = 0;         // drawn / asked (its sign: the slot's sign against our steering input)
  bool valid() const { return list >= 0 && slot >= 0 && !front.empty(); }
};
// The angle slot in a scan: the same slot following on the steered wheels (|corr| >= 0.97, same sign, |slope| in
// 0.1..3; at least 2 of them on a vehicle with 4 or more wheels) while it stays still on at least one other wheel.
WheelSlot findWheelAngle(const SteerScan& scan, bool moving);
// a car's result, saved per GTA model ([steer] in settings.ini): "list,slot,share,front;front"
std::string slotToText(const WheelSlot& s);
bool slotFromText(const std::string& text, WheelSlot& s);

constexpr double kSweepSeconds = 2.0;   // the calibration sweep on linking (1.0 to confirm a saved slot)
constexpr float kStandingMs = 1.f;      // slower than this: standing still
constexpr long kGiveUpFrames = 7200;    // frames of driving (~2 min) without finding anything: stop looking

class MeasuredSteering {
 public:
  explicit MeasuredSteering(Game& g) : g_(g) {}
  // on linking: standing = slower than kStandingMs (a sweep only then); known = a slot saved earlier (0 / -1: none);
  // saved = this car model's own result from before (same slot): used straight away, no sweep (round 20)
  void start(int vehicle, double now, bool standing, int knownListOffset, int knownSlot,
             const WheelSlot* saved = nullptr);
  void stop();
  bool sweeping(double now) const { return phase_ == kSweep && now < sweepUntil_; }
  float sweepInput(double now) const;  // -1..1 (+ = left): 0 -> +1 -> -1 -> 0 over the sweep
  // every frame after steering: input = the steering input sent (-1..1, + left), lock = GTA's lock (rad),
  // wantedRad = the angle GTA's wheels should show (signed like input)
  void tick(int vehicle, double now, float input, float lock, float speedMs, float wantedRad);
  bool found() const { return phase_ == kFound; }
  float share() const { return share_; }        // |drawn| / |input x lock| for this car
  bool standingWrite() const { return writing_; }
  const WheelSlot& slot() const { return slot_; }
  bool slotChanged() { bool c = changed_; changed_ = false; return c; }  // newly found (worth saving)
  std::string status() const;                   // for F7

 private:
  enum Phase { kIdle, kSweep, kLearn, kFound };
  void accept(const WheelSlot& s);
  Game& g_;
  Phase phase_ = kIdle;
  int veh_ = 0;
  SteerScan scan_;
  double sweepStart_ = 0, sweepUntil_ = 0, sweepLen_ = kSweepSeconds, lastFind_ = 0, lastT_ = -1;
  float inMin_[2] = {0, 0}, inMax_[2] = {0, 0};  // the input range seen standing [0] and moving [1]
  WheelSlot slot_;
  float share_ = 0;
  bool standingStuck_ = false;  // GTA doesn't update the slot standing still
  bool writing_ = false, writeOff_ = false, wrote_ = false;
  float wroteValue_ = 0;
  int badReads_ = 0;
  bool changed_ = false;
  bool gaveUp_ = false;
};
