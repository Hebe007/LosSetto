// Drift scoring from the AC car's real slide: points for angle and speed, a combo multiplier that grows while you
// keep drifting (and with each change of direction), banked when the drift ends, lost on a crash or a spin.
#pragma once
#include <string>
#include <vector>
#include "link_math.hpp"

struct DriftOptions {
  float minSpeedKmh = 25.f;
  float startAngleDeg = 20.f;    // a drift starts at this angle ...
  float minAngleDeg = 10.f;      // ... and keeps going down to this (less is just cornering)
  float spinAngleDeg = 110.f;    // more than this for spinSeconds is a spin: combo lost (a scrape flicking the car
  double spinSeconds = 0.4;      // round for a moment, caught again, isn't)
  float maxScoredAngle = 60.f;   // angles beyond this score like this
  double holdSeconds = 2.0;      // a pause this long ends (banks) the combo (also the time to swing into the next corner)
  double stepSeconds = 2.5;      // multiplier +1 for each this long of drifting
  int maxMultiplier = 5;
  // a crash: most of the speed gone at once - at least crashShare of the fastest of the last half second and at
  // least crashMs (along the ground: kerbs, bumps and landings jolt up and down). Scraping past a wall or a car,
  // or braking hard, keeps the combo.
  float crashShare = 0.4f;
  float crashMs = 6.f;
};

class Drift {
 public:
  explicit Drift(DriftOptions o = {}) : opt_(o) {}
  // velocity, forward and up of the car (any one space, e.g. AC's); call every frame
  void update(double now, Vec3 vel, Vec3 fwd, Vec3 up);
  // after a teleport or reset (no crash), or when scoring pauses (a race, unlinking): a running combo is banked
  void reset(double now);
  // Lines for the screen (empty when there is nothing to show).
  std::vector<std::string> hud(double now) const;
  double best() const { return best_; }
  void setBest(double b) { best_ = b; }
  double total() const { return total_; }
  void setTotal(double t) { total_ = t; }
  void clearScores() { total_ = best_ = 0; totalChanged_ = bestChanged_ = true; }  // F6: start the counting again
  bool totalChanged() { bool c = totalChanged_; totalChanged_ = false; return c; }
  bool bestChanged() { bool c = bestChanged_; bestChanged_ = false; return c; }
  float angle() const { return angle_; }  // current signed slide angle, degrees
  double combo() const { return active_ ? combo_ : 0; }  // the running combo (not banked yet)
  void setBonus(double m) { bonus_ = m; }  // the points from now on x m (a drift track's zone: 2)

  DriftOptions& options() { return opt_; }

 private:
  void bank(double now);
  void lose(double now, const std::string& why);
  DriftOptions opt_;
  bool active_ = false;         // a combo is running
  double combo_ = 0, total_ = 0, best_ = 0;
  int mult_ = 1;
  double bonus_ = 1;
  double driftingSince_ = 0, lastDrift_ = -1e9, lastStep_ = 0, lastT_ = -1;
  int side_ = 0;                // sign of the angle in the current drift
  float angle_ = 0;
  std::vector<std::pair<double, float>> speeds_;  // (time, speed along the ground) about every 0.1 s, last 0.5 s
  double overSince_ = -1;       // past the spin angle since
  std::string flash_;
  double flashUntil_ = 0;
  bool bestChanged_ = false, totalChanged_ = false;
};

std::string thousands(double points);  // 12345 -> "12,345"
