// Police pursuit (the F10 chase): while it lasts, GTA's own police cars are kept away (they spawn ahead of you and can't keep
// up with an AC car) and the script sends its own pursuit cars instead. They come from behind, on the road you
// just drove, out of sight, about 55 m back; like race opponents they get more power the further behind they are,
// and one that drops over 80 m back is brought up behind you again (a few times a minute, so you can still get
// away). They have to see you (within 150 m, a clear line of sight): out of their sight they search where you were
// last seen; out of that circle and unseen for a while, you've lost them. Started standing still, you get a few
// seconds to get going first. GTA's helicopters join at 4 stars. Heat: a star more after 90 s in pursuit or 3 of their
// cars wrecked, up to 5; 5 stars builds up (3 cars, a 4th faster one, all faster, then a 5th from ahead).
// Lose them (every car far away for a while) and the stars go; stopped and boxed in for a few seconds: busted.
#pragma once
#include <string>
#include <vector>
#include "director.hpp"
#include "race.hpp"

struct PursuitOptions {
  bool enabled = true;   // our pursuit cars instead of GTA's own police cars
  bool busted = true;    // stopped with a police car right next to you for bustSeconds ends it: busted
  float power = 1.0f;    // their engine power, x the catch-up
  float catchUp = 2.0f;  // up to +200% power when far behind you
  float evadeMeters = 150.f;   // the search circle round where they last saw you ...
  float evadeSeconds = 10.f;   // ... out of it and unseen this long at 3 stars (+5 s a star): you lost them
  bool heat = true;            // the chase gets harder by itself: a star more after 90 s in pursuit or 3 cars wrecked
  bool info = false;           // F6: a line per police car (distance, sight, damage, what it is doing)
  float jumpsPerMinute = 7;  // cars left behind are brought up behind you again, this often (so you can still escape:
                             // keep it below 60 / evadeSeconds)
  float bustSeconds = 5.f;
};

// How much quicker than an ordinary car your AC car is (power to weight against the M1's, where the police felt
// right): their power is multiplied by it, 1..2.5. Unknown power or weight: 1.
float yourCarPower(float bhp, float kg);

class Pursuit {
 public:
  // your AC car's power and weight (from its ui_car.json; 0 = unknown), every frame while linked
  void yourCar(float bhp, float kg) { carPower_ = yourCarPower(bhp, kg); }
  explicit Pursuit(RaceWorld& w, PursuitOptions o = {}) : w_(w), opt_(o) {}
  // every frame; chaseStars: the police chase you started with F10 (0 = none: GTA's own police as usual)
  void tick(double now, int chaseStars);
  PursuitOptions& options() { return opt_; }
  bool active() const { return active_; }
  size_t cars() const { return units_.size(); }
  enum Phase { kPursuit, kSearch };
  Phase phase() const { return phase_; }
  int stars() const { return stars_; }
  // you hit one of the police cars this hard (the change of speed between you, m/s): damage, wrecked, on fire
  void crashed(int car, float dvMs);

 private:
  struct Unit {
    int car;
    double farSince = -1;  // dropped back since
    float power = 1;
    bool fast = false;     // 5 stars: one of the faster ones
    float damage = 0;      // 0..1: how badly you've hit it
    Fight fight;           // ramming / boxing you in right now (fightFor decides when and which side)
    bool fightAttack = false;  // in at your side (from behind) / across in front of you (from ahead)
    bool pitTurning = false;   // a PIT: lined up beside your rear, turning into it now
    float fightSide = 1;       // +1 your left, -1 your right
    double lastFight = -100, lastAim = -100, lastPush = -100;
    Vec3 lastPos{};        // a second ago (which way it's going)
    bool slowed = false;   // capped at a roadblock
    double blockStuckSince = -1;  // stopped at a roadblock since
    bool sees = true;      // could see you at the last check
    bool direct = false;   // driving straight at you (you're off the road), not GTA's own chase
  };
  struct Roadblock {
    int id;
    Vec3 at;
    bool spikes, spiked = false;
    double placed;
  };
  void roadblocks(double now, Vec3 me, int stars);
  void end(const std::string& why, double now);
  bool findBehind(Vec3 me, Vec3& at, float& heading);  // a spot on the road behind you, facing your way
  bool spawnBehind(Vec3 me);
  bool spawnAhead(Vec3 me);  // 5 stars, after a long while: one from where you're heading (an ambush)
  // a road node near the spot `ahead` m in front of you and `side` m to your right: really there (not just GTA's
  // nearest road), at least minAlong ahead of you, along your road if alongYours, out of your view if unseen
  bool roadAhead(Vec3 me, float ahead, float side, float minAlong, bool alongYours, bool unseen, Vec3& at,
                 float& nodeHeading);
  size_t wantCars(int stars, double now) const;
  void raiseStars(double now);

  RaceWorld& w_;
  PursuitOptions opt_;
  bool active_ = false;
  int stars_ = 0;
  std::vector<Unit> units_;
  std::vector<Vec3> trail_;  // where you drove, a point every 20 m, newest last (about the last kilometre)
  double lastSpawn_ = -100, lastTune_ = 0, lostSince_ = -1, stoppedSince_ = -1, lastTick_ = -1, startedAt_ = 0;
  bool slowStart_ = false, headStart_ = false;  // started standing still / still getting going
  bool seenOnce_ = false;                       // one of them has seen you (before that: on the way)
  Phase phase_ = kPursuit;
  double lastSeen_ = 0, hiddenSince_ = -1, pursuitTime_ = 0, fiveSince_ = -1, roofSince_ = -1;
  Vec3 lastSeenPos_{};
  int lastChase_ = 0, wrecked_ = 0;
  int replace_ = 0;          // wrecked cars still to be replaced (also while they search)
  std::vector<Roadblock> blocks_;
  double lastBlock_ = 0, replaceAt_ = 0;  // when the last roadblock was placed / a wrecked car may be replaced
  float jumps_ = 0;          // catch-up jumps left (refills at jumpsPerMinute)
  float carPower_ = 1;       // yourCarPower of the AC car you drive
  float edge_ = 0;           // 0..1: you've been pulling away from the nearest one that sees you (more power)
  float nearestSeen_ = 1e9f, nearestAtTune_ = 1e9f;  // last frame / at the last tune
  std::string msg_;
  double msgUntil_ = 0;
};
