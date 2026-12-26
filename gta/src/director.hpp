// The race director (docs/superpowers/specs/2026-11-28-race-director-design.md): GTA keeps driving the opponents;
// once a second the director sets each one's speed from the corner ahead and your own pace, pulls the pack together
// (with the big-gap rule per level), and gives short fight targets for defending and attacking. Portable: the race
// (race.cpp) applies what it says through RaceWorld.
#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include <vector>
#include "link_math.hpp"

// Corner radius (m) at each path point: the path smoothed over ~10 m, then the circle through the points ~30 m
// before and after; straight (or unknown) = 1000.
std::vector<float> cornerRadius(const std::vector<Vec3>& path);
constexpr float kPaceFloor = 0.7f;  // your best run counts down to this share of what a car could do there
constexpr float kStraightRadius = 1000.f;

// Your pace on a course: your speed (m/s) as you passed each AI path point, and that run's time.
struct Pace {
  std::vector<float> speed;
  double total = -1;
};
std::string paceToText(const std::string& key, const Pace& p);  // one line: "key|total|v;v;v"
bool paceFromLine(const std::string& line, std::string& key, Pace& p);

// What a level means to the director: a factor on your pace, sideways grip (g) for the corner rule, how hard the
// pack holds together, how much of a big gap out of sight it closes (1 = waits for you, 0 = never), seconds between
// fights. (The user chose: easy waits, medium and hard partly, chaotic never.)
struct DirectorLevel {
  float pace, grip, pack, gapClose;
  double fightEvery;
};
DirectorLevel directorFor(int difficulty);  // 0 easy, 1 medium, 2 hard, 3 chaotic

struct OpponentView {  // one opponent this second
  size_t next;         // its index in the AI path
  float behind;        // metres further from the finish than you (> 0: behind you)
  float speed;         // m/s now
  bool visible;        // on your screen
};
struct Order {
  float targetSpeed;  // m/s (the drive task's cruise speed)
  float power;        // engine power multiplier
  float limit = 0;    // the corner/pace limit ahead, before the pack (for the info line)
  float factor = 1;   // the pack (and big-gap) factor
};
constexpr float kMaxTargetStep = 3.f;  // m/s an opponent's target may change per second
constexpr float kMinStraightCap = 25.f;  // m/s: the straight-line speed before you've shown yours

class Director {
 public:
  // yourBest: your best pace on this course (used only if it has a speed for every path point), or null
  void begin(const std::vector<Vec3>& aiPath, const Pace* yourBest, const DirectorLevel& lvl, float packScale,
             float basePower);
  void yourSpeed(size_t pathIndex, float speedMs);
  void seenSpeed(float speedMs) { yourTop_ = std::max(yourTop_, speedMs); }  // every frame: your top speed so far  // as you pass each path point (records this run's pace)
  Order order(const OpponentView& o, double now, float lastTarget) const;
  const Pace& thisRun() const { return run_; }

 private:
  float pointLimit(size_t i) const;
  std::vector<Vec3> path_;
  std::vector<float> radius_;
  Pace best_, run_;
  bool haveBest_ = false;
  DirectorLevel lvl_{1, 1, 0.5f, 0.5f, 8};
  float packScale_ = 1, basePower_ = 1, yourTop_ = 0;
};

// Police fights (races use their own calm race lines since round 18): a police car just ahead of you that you're
// closing on cuts across to your side (boxing in); one just behind you aims in beside you (ramming), on the side
// that is road.
struct Fight {
  bool on = false;
  Vec3 target{};
  double until = 0;
};
constexpr float kFightRange = 15.f;   // metres along the course: defending
constexpr float kAttackRange = 25.f;  // attacking from behind
constexpr float kDefendMinGap = 6.f;  // closer than this you're already there: no moving across (a last-moment cut)
constexpr float kFightClear = 4.f;    // a fight's point must have no car within this (m)
// pos/fwd/speed: the opponent; me/myFwd/mySpeed: you (or the opponent it's fighting); gapAhead > 0: it's that far
// ahead of you; lastFight: when it last fought (at most every lvl.fightEvery seconds); preferSide: an attack tries
// this side first (+1 your left, -1 your right; 0 = the side it's already on)
Fight fightFor(Vec3 pos, Vec3 fwd, float speed, Vec3 me, Vec3 myFwd, float mySpeed, float gapAhead,
               const DirectorLevel& lvl, double now, double lastFight, const std::function<bool(Vec3)>& onRoad,
               float preferSide = 0);
