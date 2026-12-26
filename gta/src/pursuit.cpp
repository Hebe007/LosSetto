#include "pursuit.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
float flatDist(Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.y - b.y); }
constexpr float kTrailStep = 20.f;       // metres between the points of your trail
constexpr size_t kTrailPoints = 60;      // ~1.2 km of it
constexpr float kSpawnBack = 55.f;       // a new car starts this far back along your trail ...
constexpr float kSpawnMinAway = 35.f;    // ... and at least this far from you in a straight line (out of sight: in
                                         // first person you only look ahead)
constexpr double kSpawnEvery = 2.0;      // seconds between new cars
constexpr float kLeapMeters = 80.f;      // a car this far behind for kLeapSeconds is brought up behind you again
constexpr double kLeapSeconds = 1.2;
constexpr double kHeadStart = 8.0;       // a chase started standing still: this long to get going first ...
constexpr float kHeadStartBack = 110.f;  // ... (its cars come from further back, none brought up, no busted)
constexpr float kHeadStartMinAway = 80.f;
constexpr float kRampFrom = 15.f, kRampTo = 100.f;
constexpr double kSightMemory = 2.0;     // seconds since one saw you: still in pursuit
constexpr double kGraceSeconds = 15.0;   // a new chase: they know where you are this long (no search yet)
constexpr float kPaceFrom = 30.f;        // out of your sight behind you, further back than this: kept at your pace ...
constexpr float kPaceExtra = 0.08f;      // ... and up to this much quicker from far back (closing in slowly)
constexpr float kPaceAlign = 0.94f;      // ... only going your way (within ~20 degrees): not mid-corner
constexpr double kPushEvery = 0.25;
constexpr double kArriveSeconds = 15.0;  // a new chase: pursuit until one has seen you (they come out of sight), up to this
constexpr double kHeatSeconds = 90.0;    // heat: a star more after this long in pursuit ...
constexpr int kHeatWrecks = 3;           // ... or this many of their cars wrecked
constexpr double kFourthAt = 45.0, kAllFastAt = 90.0, kFifthAt = 180.0;  // the 5-star build-up
constexpr float kFastPower = 1.15f;      // the faster ones
constexpr float kAmbushAhead = 250.f;    // the 5th comes from this far ahead of you (or a side street) ...
constexpr float kAmbushSide = 100.f, kAmbushMinAlong = 150.f;
constexpr float kNodeNear = 40.f;        // GTA's nearest road node must be this close to the spot asked about
constexpr float kBlockMinAlong = 300.f;  // a roadblock at least this far ahead of you
// your hits (m/s between you): damage from 36 km/h, wrecked at once from ~100, on fire from ~137 (2 Dec: 18 and 25
// m/s made every hard ram blow them up); in between each hit adds up, 2-3 hard rams wreck one
constexpr float kDamageFrom = 10.f, kWreckFrom = 28.f, kFireFrom = 38.f;
constexpr double kReplaceAfter = 5.0;    // a wrecked car is replaced this long after
constexpr float kBlockAhead = 500.f;     // roadblocks this far ahead of you on your road ...
// ... police cars on their way into one, this close, go this slow (round 21: 40 m / 8 m/s got them stuck)
constexpr float kBlockSlow = 20.f, kBlockSlowSpeed = 12.f;
constexpr double kBlockStuckSeconds = 2.0;  // stuck at one this long: put back on the road behind you ...
constexpr float kBlockYouNear = 40.f;       // ... unless you're this close to it (or stopped)
constexpr float kSpikeRadius = 3.f;      // over the spike strip
constexpr double kBlockLife = 120.0;     // a roadblock is taken away after this long, or once far behind you
constexpr float kBlockBehind = 250.f;
constexpr int kChaseStyle = 787004;      // GTA driving style for fights and the search
constexpr double kAimEvery = 0.5;        // a fight's point is aimed again this often
constexpr float kFightMinSpeed = 5.f;    // you slower than this (crashed, stopped): no ramming or boxing in
// a PIT (round 21: they bumped from behind and steered round you): first alongside your rear quarter (its nose by
// your rear wheel), then it turns in - aiming ahead of your rear, on your line - with GTA's swerving round cars off
constexpr float kPitBack = 1.5f, kPitSide = 2.2f;   // lining up: this far behind your centre, this far over
constexpr float kPitTurnAhead = 3.f;                // turning in: at this point on your line
constexpr float kPitLinedUp = 2.f;                  // within this of the lining-up spot: turn in
constexpr double kPitTurnSeconds = 1.2;             // the turn-in lasts this long
constexpr int kRamStyle = 512 | 262144;             // into oncoming lanes allowed, shortcuts; no swerving round cars
constexpr float kCutAhead = 20.f;        // boxing in: across your line this far ahead of it
// police fights (ramming in from behind, cutting across in front): more often with more stars
static DirectorLevel policeLevel(int stars) {
  return {1.f, 1.f, 0.f, 0.f, stars >= 5 ? 2.5 : stars >= 4 ? 4.0 : 6.0};
}
static double blockEvery(int stars) { return stars >= 5 ? 40.0 : 60.0; }  // catch-up power: from this far behind, all of it from that far
constexpr float kBasePower = 1.3f;       // pursuit cars' power (and so top speed) at the least: GTA's are slow
constexpr float kBustMeters = 15.f;      // busted: a police car this close ... (round 20: they stand round you)
constexpr float kBustSpeed = 1.5f;       // ... while you're (nearly) stopped (m/s)
constexpr float kRoofBustMeters = 40.f;  // on your roof or side with a police car this close ...
constexpr double kRoofBustSeconds = 1.5; // ... this long: busted
constexpr float kSlowStart = 20.f / 3.6f;  // m/s: slower than this when the chase starts = from standing still
}  // namespace

constexpr float kRefHpPerKg = 277.f / 1300.f;  // the M1: the police were right for it
constexpr float kMaxCarPower = 2.5f;
constexpr float kEdgePower = 0.6f;              // pulling away from them: up to this much more power ...
constexpr float kEdgeUp = 0.25f, kEdgeDown = 0.15f;  // ... rising / falling by this every second

float yourCarPower(float bhp, float kg) {
  if (!(bhp > 0) || !(kg >= 300)) return 1.f;
  return std::clamp(bhp / kg / kRefHpPerKg, 1.f, kMaxCarPower);
}

bool Pursuit::findBehind(Vec3 me, Vec3& out, float& outHeading) {
  Vec3 at{}, toward{};
  bool found = false;
  float backBy = headStart_ ? kHeadStartBack : kSpawnBack, minAway = headStart_ ? kHeadStartMinAway : kSpawnMinAway;
  // back along your trail: on the road you just drove, out of sight behind you
  float along = 0;
  for (size_t i = trail_.size(); i-- > 1;) {
    along += flatDist(trail_[i], trail_[i - 1]);
    if (along >= backBy && flatDist(trail_[i - 1], me) >= minAway) {
      at = trail_[i - 1];
      toward = trail_[i];
      found = true;
      break;
    }
  }
  float heading;
  if (found) {
    heading = gtaHeadingDeg({toward.x - at.x, toward.y - at.y, 0});  // the way you drove there
  } else {  // no trail that long yet (the chase just began): the road straight behind you
    float h = w_.playerHeadingDeg() * 3.14159265f / 180.f;
    Vec3 back{me.x + std::sin(h) * backBy, me.y - std::cos(h) * backBy, me.z};  // GTA forward = (-sin, cos)
    float nodeHeading;
    if (!w_.roadNode(back, at, nodeHeading)) return false;
    heading = w_.playerHeadingDeg();
  }
  out = {at.x, at.y, at.z + 0.5f};
  outHeading = heading;
  return true;
}

bool Pursuit::spawnBehind(Vec3 me) {
  Vec3 at;
  float heading;
  if (!findBehind(me, at, heading)) return false;
  int car = w_.spawnCop(at, heading);
  if (!car) return false;
  w_.chasePlayer(car);
  Unit u{car};
  u.power = opt_.power * (kBasePower + opt_.catchUp);  // it starts behind: full catch-up
  w_.setRacerPower(car, u.power);
  units_.push_back(u);
  return true;
}

bool Pursuit::roadAhead(Vec3 me, float ahead, float side, float minAlong, bool alongYours, bool unseen, Vec3& at,
                        float& nodeHeading) {
  float h = w_.playerHeadingDeg() * 3.14159265f / 180.f;
  Vec3 fw{-std::sin(h), std::cos(h), 0}, right{std::cos(h), std::sin(h), 0};  // GTA forward = (-sin, cos)
  Vec3 probe{me.x + fw.x * ahead + right.x * side, me.y + fw.y * ahead + right.y * side, me.z};
  if (!w_.roadNode(probe, at, nodeHeading)) return false;
  // GTA gives the nearest road however far away: it must really be there, ahead of you
  if (flatDist(at, probe) > kNodeNear) return false;
  if ((at.x - me.x) * fw.x + (at.y - me.y) * fw.y < minAlong) return false;
  if (alongYours) {  // a road running your way (either direction), not one crossing it
    float d = std::fmod(std::fabs(nodeHeading - w_.playerHeadingDeg()), 180.f);
    if (std::min(d, 180.f - d) > 45.f) return false;
  }
  return !(unseen && w_.pointOnScreen(at));
}

bool Pursuit::spawnAhead(Vec3 me) {
  // the 5th: on your road some 250 m ahead, or out of a side street 200 m ahead - never where you can see it
  static const float kTries[][2] = {{kAmbushAhead, 0}, {200, kAmbushSide}, {200, -kAmbushSide}, {300, 0}};
  Vec3 at{};
  float nodeHeading = 0;
  bool found = false;
  for (auto& tr : kTries)
    if ((found = roadAhead(me, tr[0], tr[1], kAmbushMinAlong, false, true, at, nodeHeading))) break;
  if (!found) return false;
  int car = w_.spawnCop({at.x, at.y, at.z + 0.5f}, gtaHeadingDeg({me.x - at.x, me.y - at.y, 0}));  // facing you
  if (!car) return false;
  w_.chasePlayer(car);
  Unit u{car};
  u.fast = true;
  u.power = opt_.power * (kBasePower + opt_.catchUp) * kFastPower;
  w_.setRacerPower(car, u.power);
  units_.push_back(u);
  return true;
}

size_t Pursuit::wantCars(int stars, double now) const {
  if (stars < 5) return stars == 4 ? 3 : stars == 3 ? 2 : 1;
  double t = fiveSince_ < 0 ? 0 : now - fiveSince_;  // 5 stars builds up: 3, a 4th at 45 s, a 5th at 180 s
  return 3 + (t >= kFourthAt ? 1 : 0) + (t >= kFifthAt ? 1 : 0);
}

void Pursuit::raiseStars(double now) {
  if (stars_ >= 5) return;
  stars_++;
  w_.setWanted(stars_);
  w_.gtaPolice(false, stars_ >= 4);
  if (stars_ >= 5 && fiveSince_ < 0) fiveSince_ = now;
  pursuitTime_ = 0;
  wrecked_ = 0;
  lastBlock_ = now - blockEvery(stars_) / 2;  // the first roadblock half an interval from now
  msg_ = "Heat rising: " + std::to_string(stars_) + " stars";
  msgUntil_ = now + 3;
}

void Pursuit::crashed(int car, float dv) {
  if (!active_ || dv < kDamageFrom) return;  // a light tap
  for (size_t i = 0; i < units_.size(); i++) {
    Unit& u = units_[i];
    if (u.car != car) continue;
    float level;
    if (dv >= kFireFrom) level = 1.5f;       // on fire: it'll go up
    else if (dv >= kWreckFrom) level = 1.f;  // wrecked
    else level = u.damage = std::min(1.f, u.damage + 0.15f + 0.45f * (dv - kDamageFrom) / (kWreckFrom - kDamageFrom));
    w_.damageRacer(car, level);
    if (level >= 1.f) {
      w_.releaseRacer(car, false);
      units_.erase(units_.begin() + static_cast<long>(i));
      wrecked_++;
      replace_++;
      replaceAt_ = lastTick_ + kReplaceAfter;
      msg_ = level > 1.f ? "Police car on fire!" : "Police car wrecked!";
      msgUntil_ = lastTick_ + 2;
    }
    return;
  }
}

void Pursuit::roadblocks(double now, Vec3 me, int stars) {
  float h = w_.playerHeadingDeg() * 3.14159265f / 180.f;
  Vec3 fw{-std::sin(h), std::cos(h), 0};
  for (size_t i = 0; i < blocks_.size();) {
    Roadblock& b = blocks_[i];
    float along = (b.at.x - me.x) * fw.x + (b.at.y - me.y) * fw.y;
    if (b.spikes && !b.spiked && flatDist(me, b.at) < kSpikeRadius) { b.spiked = true; w_.spikePlayer(); }
    if (now - b.placed > kBlockLife || (along < -kBlockBehind && flatDist(me, b.at) > kBlockBehind)) {
      w_.removeRoadblock(b.id);
      blocks_.erase(blocks_.begin() + static_cast<long>(i));
      continue;
    }
    i++;
  }
  if (stars < 4 || phase_ != kPursuit || headStart_ || now - lastBlock_ < blockEvery(stars)) return;
  lastBlock_ = now;
  Vec3 at;
  float roadHeading = 0;
  bool found = false;  // on the road you're on, some 500 m ahead (beyond what GTA draws)
  for (float ahead : {kBlockAhead, kBlockAhead - 100.f, kBlockAhead + 100.f})
    if ((found = roadAhead(me, ahead, 0, kBlockMinAlong, true, false, at, roadHeading))) break;
  if (!found) {
    lastBlock_ = now - blockEvery(stars) + 10;  // no road there: try again in a bit
    return;
  }
  int id = w_.spawnRoadblock(at, roadHeading, stars >= 5);
  if (id) blocks_.push_back({id, at, stars >= 5, false, now});
}

void Pursuit::end(const std::string& why, double now) {
  for (auto& u : units_) w_.releaseRacer(u.car, false);  // they drive off, GTA tidies them away later
  units_.clear();
  trail_.clear();
  for (auto& b : blocks_) w_.removeRoadblock(b.id);
  blocks_.clear();
  active_ = false;
  stars_ = 0;
  lastChase_ = 0;
  lostSince_ = stoppedSince_ = hiddenSince_ = fiveSince_ = roofSince_ = -1;
  seenOnce_ = false;
  pursuitTime_ = 0;
  wrecked_ = 0;
  edge_ = 0;
  replace_ = 0;
  nearestSeen_ = nearestAtTune_ = 1e9f;
  if (phase_ == kSearch) w_.searchArea(lastSeenPos_, opt_.evadeMeters, false);
  phase_ = kPursuit;
  w_.gtaPolice(true, true);  // GTA's own police back to normal
  if (!why.empty()) { msg_ = why; msgUntil_ = now + 4; }
}

void Pursuit::tick(double now, int chaseStars) {
  if (now < msgUntil_) w_.text(0.5f, 0.06f, msg_, 0.6f);
  // only a chase you started with F10 (chaseStars); when GTA makes you wanted, its own police come as usual.
  // Wasted or busted: the chase is over (else the stars would be put back after the hospital)
  if (active_ && w_.playerDeadOrArrested()) {
    end("", now);
    w_.setWanted(0);
    return;
  }
  // During it, GTA mustn't end it by itself (its own "search" or roadblock cops): only getting away from our cars
  // (or busted) ends it.
  if (active_ && chaseStars > 0 && opt_.enabled && w_.wanted() < stars_) w_.setWanted(stars_);
  if (!opt_.enabled || chaseStars <= 0 || w_.wanted() <= 0) {  // F10 off, or not started yet (GTA's stars set first)
    if (active_) end("", now);
    return;
  }
  Vec3 me = w_.playerPos();
  float mySpeed = w_.playerSpeed();
  if (!active_) {
    active_ = true;
    lastSpawn_ = now - kSpawnEvery;  // the first car straight away
    jumps_ = opt_.jumpsPerMinute;
    lastTick_ = now;
    startedAt_ = now;
    slowStart_ = mySpeed < kSlowStart;  // standing (nearly) still: a head start to get going
    lastSeen_ = now;                    // they know where you are when it starts
    lastSeenPos_ = me;
    phase_ = kPursuit;
  }
  if (chaseStars != lastChase_) {  // F10: the stars you picked (heat starts again from there)
    lastChase_ = chaseStars;
    stars_ = chaseStars;
    pursuitTime_ = 0;
    wrecked_ = 0;
    fiveSince_ = stars_ >= 5 ? now : -1;
    lastBlock_ = now - blockEvery(stars_) / 2;
    w_.gtaPolice(false, stars_ >= 4);  // GTA's own police cars stay away; its helicopters only at 4 stars or more
  }
  if (w_.wanted() < stars_) w_.setWanted(stars_);
  int stars = stars_;
  headStart_ = slowStart_ && now - startedAt_ < kHeadStart;
  double dt = std::max(0.0, now - lastTick_);
  jumps_ = std::min(opt_.jumpsPerMinute, jumps_ + static_cast<float>(dt) * opt_.jumpsPerMinute / 60.f);
  lastTick_ = now;
  if (trail_.empty() || flatDist(trail_.back(), me) >= kTrailStep) {
    trail_.push_back(me);
    if (trail_.size() > kTrailPoints) trail_.erase(trail_.begin());
  }

  bool tune = now - lastTune_ > 1.0;
  float hd = w_.playerHeadingDeg() * 3.14159265f / 180.f;
  Vec3 heading{-std::sin(hd), std::cos(hd), 0};
  // the way you're going (your trail), not the way your car points: spun after a crash it can point backwards
  Vec3 myFwd = heading;
  if (trail_.size() >= 2) {
    Vec3 a = trail_[trail_.size() - 2], b = trail_.back();
    float l = flatDist(a, b);
    if (l > 1.f) myFwd = {(b.x - a.x) / l, (b.y - a.y) / l, 0};
  }
  bool youDriving = mySpeed > kFightMinSpeed && heading.x * myFwd.x + heading.y * myFwd.y > 0.5f;
  bool offRoad = !w_.onRoad(me);  // off the road GTA's own chase sticks to roads: they come straight at you
  if (tune) {
    lastTune_ = now;
    // the nearest one that sees you dropping back (you're quicker on this bit): more power until it's closing in
    if (phase_ == kPursuit && nearestSeen_ < 1e8f && nearestAtTune_ < 1e8f) {
      float gain = nearestSeen_ - nearestAtTune_;
      if (gain > 1.f && nearestSeen_ > kRampFrom) edge_ = std::min(1.f, edge_ + kEdgeUp);
      else if (gain < -1.f) edge_ = std::max(0.f, edge_ - kEdgeDown);
    }
    nearestAtTune_ = nearestSeen_;
  }
  float nearest = 1e9f, seenNearest = 1e9f;
  bool allFast = stars >= 5 && fiveSince_ >= 0 && now - fiveSince_ >= kAllFastAt;
  for (size_t i = 0; i < units_.size();) {
    Unit& u = units_[i];
    if (!w_.racerOk(u.car)) {  // wrecked: a new one comes
      w_.releaseRacer(u.car, false);
      units_.erase(units_.begin() + static_cast<long>(i));
      wrecked_++;
      replace_++;
      replaceAt_ = now + kReplaceAfter;
      continue;
    }
    if (tune) {
      u.sees = w_.copSeesYou(u.car);
      if (u.sees) { lastSeen_ = now; lastSeenPos_ = me; seenOnce_ = true; }
    }
    Vec3 pos = w_.racerPos(u.car);
    float d = flatDist(pos, me);
    if (u.sees) seenNearest = std::min(seenNearest, d);
    nearest = std::min(nearest, d);
    // brought up behind you only while they can see you (radioing where you are), not while they search
    if (d < kLeapMeters || headStart_ || phase_ == kSearch) {
      u.farSince = -1;
    } else if (u.farSince < 0) {
      u.farSince = now;
    } else if (now - u.farSince > kLeapSeconds && jumps_ >= 1.f) {  // dropped back: up behind you again
      Vec3 at;
      float heading;
      if (findBehind(me, at, heading)) {
        w_.moveRacer(u.car, at, heading);
        w_.chasePlayer(u.car);
        jumps_ -= 1.f;
      }
      u.farSince = -1;
    }
    // out of your sight behind you and going your way: it keeps your pace (a bit more from further back), so one
    // straight alone doesn't lose them (round 17), nor a field (round 18: GTA's cars are slow off the road). What
    // you see them do is GTA's own driving.
    if (phase_ == kPursuit && !headStart_ && youDriving && !u.fight.on && !u.slowed && d > kPaceFrom &&
        now - u.lastPush >= kPushEvery) {
      Vec3 cf = w_.racerForward(u.car);
      bool behind = (pos.x - me.x) * myFwd.x + (pos.y - me.y) * myFwd.y < 0;
      bool yourWay = cf.x * myFwd.x + cf.y * myFwd.y > kPaceAlign;
      if (behind && yourWay && !w_.racerVisible(u.car)) {
        float want = mySpeed * (1.f + kPaceExtra * std::clamp((d - kPaceFrom) / (kRampTo - kPaceFrom), 0.f, 1.f));
        if (w_.racerSpeed(u.car) < want) { w_.pushRacer(u.car, want); u.lastPush = now; }
      }
    }
    if (tune) {  // more power the further behind: from 15 m, all of it from 100 m; and faster than you
      float starsBoost = stars >= 4 ? 1.15f : 1.f;
      if (u.fast || allFast) starsBoost *= kFastPower;
      float behind = std::clamp((d - kRampFrom) / (kRampTo - kRampFrom), 0.f, 1.f);
      float p = opt_.power * starsBoost * (kBasePower + behind * opt_.catchUp) * carPower_ * (1 + kEdgePower * edge_);
      if (std::fabs(p - u.power) > 0.03f) { u.power = p; w_.setRacerPower(u.car, p); }
      w_.setCopSpeed(u.car, std::max(mySpeed * (1.3f + 0.2f * behind) + 8.f + 7.f * behind, 30.f));
    }
    // ramming and boxing in: one right behind you aims in beside you, one just ahead cuts across in front of you
    Vec3 myLeft{-myFwd.y, myFwd.x, 0};
    Vec3 copFwd{pos.x - u.lastPos.x, pos.y - u.lastPos.y, 0};  // which way it's going
    if (std::hypot(copFwd.x, copFwd.y) < 1.f) copFwd = myFwd;
    int style = offRoad ? kChaseStyle | kIgnoreRoads : kChaseStyle;
    if (u.fight.on) {
      if (now >= u.fight.until || phase_ != kPursuit || !youDriving) {
        u.fight.on = false;
        u.direct = false;
        w_.chasePlayer(u.car);
      } else if (now - u.lastAim >= (u.fightAttack ? kAimEvery / 2 : kAimEvery)) {  // the point moves with you
        u.lastAim = now;
        float gapNow = (pos.x - me.x) * myFwd.x + (pos.y - me.y) * myFwd.y;
        float sideNow = (pos.x - me.x) * myLeft.x + (pos.y - me.y) * myLeft.y;
        Vec3 t;
        float speedTo = std::max(mySpeed * 1.3f + 8.f, 30.f);
        int fightStyle = style;
        if (u.fightAttack) {  // the PIT
          if (!u.pitTurning && std::hypot(gapNow + kPitBack, sideNow - kPitSide * u.fightSide) < kPitLinedUp) {
            u.pitTurning = true;  // lined up beside your rear quarter: turn in now
            u.fight.until = std::min(u.fight.until, now + kPitTurnSeconds);
          }
          // (where you'll be by the next aim: the point would trail you otherwise)
          auto spot = [&] {
            float ahead = (u.pitTurning ? kPitTurnAhead : -kPitBack) + mySpeed * static_cast<float>(kAimEvery / 2);
            float side = u.pitTurning ? 0.f : kPitSide * u.fightSide;
            return Vec3{me.x + myFwd.x * ahead + myLeft.x * side, me.y + myFwd.y * ahead + myLeft.y * side, me.z};
          };
          t = spot();
          // got past the lining-up spot (you braked): beside you on its side, turn in now; else it's no PIT any more
          // (review 2 Dec: it was sent to a point behind itself at full speed)
          if (!u.pitTurning && (t.x - pos.x) * copFwd.x + (t.y - pos.y) * copFwd.y <= 0 && gapNow < 4.f &&
              sideNow * u.fightSide > 0.5f) {
            u.pitTurning = true;
            u.fight.until = std::min(u.fight.until, now + kPitTurnSeconds);
            t = spot();
          }
          if (u.pitTurning) speedTo = mySpeed + 3.f;  // a push, not a missile
          fightStyle = offRoad ? kRamStyle | kIgnoreRoads : kRamStyle;
        } else {  // boxing in: across your line ahead of you
          float ahead = std::max(gapNow, 5.f) + kCutAhead;
          t = {me.x + myFwd.x * ahead, me.y + myFwd.y * ahead, me.z};
        }
        if ((t.x - pos.x) * copFwd.x + (t.y - pos.y) * copFwd.y <= 0) {  // never back behind itself
          u.fight.on = false;
          w_.chasePlayer(u.car);
        } else {
          w_.driveRacer(u.car, t, speedTo, fightStyle);
        }
      }
    } else if (phase_ == kPursuit && offRoad) {  // across country: straight at where you're going, twice a second
      if (now - u.lastAim >= kAimEvery) {
        u.lastAim = now;
        u.direct = true;
        float lead = std::max(mySpeed, 5.f);
        w_.driveRacer(u.car, {me.x + myFwd.x * lead, me.y + myFwd.y * lead, me.z},
                      std::max(mySpeed * 1.3f + 8.f, 30.f), style);
      }
    } else if (u.direct && phase_ == kPursuit) {  // back on the road: GTA's own chase again
      u.direct = false;
      w_.chasePlayer(u.car);
    } else if (tune && phase_ == kPursuit && !headStart_ && youDriving) {
      Vec3 rel{pos.x - me.x, pos.y - me.y, 0};
      float gap = rel.x * myFwd.x + rel.y * myFwd.y, side = rel.x * myFwd.y - rel.y * myFwd.x;
      Vec3 fwd{pos.x - u.lastPos.x, pos.y - u.lastPos.y, 0};
      if (std::hypot(fwd.x, fwd.y) < 1.f) fwd = myFwd;
      if (std::fabs(side) < 8.f) {
        Fight f = fightFor(pos, fwd, w_.racerSpeed(u.car), me, myFwd, mySpeed, gap, policeLevel(stars), now,
                           u.lastFight, [this](Vec3 p) { return w_.onRoad(p); });
        if (f.on && (f.target.x - pos.x) * fwd.x + (f.target.y - pos.y) * fwd.y <= 0) f.on = false;  // never back
        if (f.on) {
          u.fight = f;
          u.lastFight = now;
          u.lastAim = -100;  // aimed at once (below, next frame)
          u.fightAttack = gap < 0;
          u.pitTurning = false;
          u.fightSide = (f.target.x - me.x) * myLeft.x + (f.target.y - me.y) * myLeft.y >= 0 ? 1.f : -1.f;
        }
      }
    }
    if (tune) u.lastPos = pos;
    // at a roadblock they slow down to get through (dodging one gains you distance) - only on the way into it
    bool atBlock = false, nearBlock = false;
    for (auto& b : blocks_) {
      float db = flatDist(pos, b.at);
      bool before = (b.at.x - pos.x) * copFwd.x + (b.at.y - pos.y) * copFwd.y > 0;
      atBlock = atBlock || (db < kBlockSlow && before);
      nearBlock = nearBlock || db < kBlockSlow;
    }
    if (atBlock) { w_.setCopSpeed(u.car, kBlockSlowSpeed); u.slowed = true; }
    else if (u.slowed) { u.slowed = false; lastTune_ = 0; }  // back up to speed at the next tune
    // stuck in it (another car, the barrier): back on the road behind you, out of sight - not while you're there
    // too, stopped or close by (review 2 Dec: that's where they box you in and bust you)
    bool youThere = flatDist(pos, me) < kBlockYouNear || mySpeed < kBustSpeed * 2;
    if (!nearBlock || youThere || w_.racerSpeed(u.car) > 3.f) u.blockStuckSince = -1;
    else if (u.blockStuckSince < 0) u.blockStuckSince = now;
    else if (now - u.blockStuckSince > kBlockStuckSeconds && phase_ == kPursuit) {
      Vec3 at;
      float heading;
      if (findBehind(me, at, heading)) { w_.moveRacer(u.car, at, heading); w_.chasePlayer(u.car); }
      u.blockStuckSince = -1;
    }
    i++;
  }
  nearestSeen_ = seenNearest;
  roadblocks(now, me, stars);
  // new cars only while they can see you (during the search nobody new comes from behind you); a wrecked one is
  // replaced a few seconds later either way (round 18)
  if ((phase_ == kPursuit || replace_ > 0) && units_.size() < wantCars(stars, now) && now - lastSpawn_ >= kSpawnEvery &&
      now >= replaceAt_) {
    lastSpawn_ = now;
    bool ambush = stars >= 5 && units_.size() >= 4;  // the 5th: from ahead of you
    if (ambush ? spawnAhead(me) : spawnBehind(me)) {
      if (replace_ > 0) replace_--;
      if (stars >= 5 && units_.size() == 4 && !ambush) units_.back().fast = true;  // the 4th: a faster one
    }
  }

  // pursuit while one of them saw you in the last 2 s (or the first ones are still on the way); else they search
  // where you were last seen
  if (now - startedAt_ < kGraceSeconds || (!seenOnce_ && now - startedAt_ < kArriveSeconds)) {
    lastSeen_ = now;
    lastSeenPos_ = me;
  }
  Phase was = phase_;
  phase_ = now - lastSeen_ < kSightMemory ? kPursuit : kSearch;
  if (phase_ != was) {
    w_.searchArea(lastSeenPos_, opt_.evadeMeters, phase_ == kSearch);
    for (auto& u : units_) {
      u.fight.on = false;
      if (phase_ == kSearch) w_.driveRacer(u.car, lastSeenPos_, 30.f, kChaseStyle);  // to where they lost you
      else w_.chasePlayer(u.car);
    }
    hiddenSince_ = -1;
  }
  if (phase_ == kPursuit) {
    if (tune) w_.policeSeeYou();  // GTA's own stars stay solid
    if (opt_.heat) {
      pursuitTime_ += dt;
      if (pursuitTime_ >= kHeatSeconds || wrecked_ >= kHeatWrecks) raiseStars(now);
    }
  }
  // getting away: unseen and out of the search circle for a while (longer with more stars)
  double needHidden = opt_.evadeSeconds + 5.0 * (stars - 3);
  if (phase_ == kSearch && flatDist(me, lastSeenPos_) > opt_.evadeMeters) {
    if (hiddenSince_ < 0) hiddenSince_ = now;
    else if (now - hiddenSince_ > needHidden) {
      w_.setWanted(0);
      end("You lost them!", now);
      return;
    }
  } else {
    hiddenSince_ = -1;
  }
  // busted: on your roof with them near (round 20) ...
  if (opt_.busted && !headStart_ && nearest < kRoofBustMeters && w_.playerUpsideDown()) {
    if (roofSince_ < 0) roofSince_ = now;
    else if (now - roofSince_ > kRoofBustSeconds) {
      w_.setWanted(0);
      end("BUSTED!", now);
      return;
    }
  } else {
    roofSince_ = -1;
  }
  // ... or stopped with a police car right next to you
  if (opt_.busted && !headStart_ && nearest < kBustMeters && mySpeed < kBustSpeed) {
    if (stoppedSince_ < 0) stoppedSince_ = now;
    else if (now - stoppedSince_ > opt_.bustSeconds) {
      w_.setWanted(0);
      end("BUSTED!", now);
      return;
    }
  } else {
    stoppedSince_ = -1;
  }

  char b[120];
  if (stoppedSince_ >= 0)
    std::snprintf(b, sizeof b, "Boxed in - get going or you're busted (%.0f s)", opt_.bustSeconds - (now - stoppedSince_));
  else if (phase_ == kSearch && hiddenSince_ >= 0)
    std::snprintf(b, sizeof b, "SEARCHING - %d stars - lost in %.0f s", stars, needHidden - (now - hiddenSince_));
  else if (phase_ == kSearch)
    std::snprintf(b, sizeof b, "SEARCHING - %d stars - get out of the circle", stars);
  else if (units_.empty())
    std::snprintf(b, sizeof b, "PURSUIT - %d stars - police on the way", stars);
  else
    std::snprintf(b, sizeof b, "PURSUIT - %d stars - %zu %s, nearest %.0f m", stars, units_.size(),
                  units_.size() == 1 ? "car" : "cars", nearest);
  if (now >= msgUntil_) w_.text(0.5f, 0.06f, b, 0.4f);
  if (opt_.info) {  // F6 "Police info": a line per car, to tune from
    for (size_t i = 0; i < units_.size(); i++) {
      const Unit& u = units_[i];
      const char* doing = phase_ == kSearch ? "searching"
                          : u.slowed        ? "slowed at a roadblock"
                          : u.fight.on      ? (u.fightAttack ? "ramming" : "boxing you in")
                                            : "chasing";
      std::snprintf(b, sizeof b, "police %zu: %.0f m, %s, damage %.0f%%, %s%s", i + 1,
                    flatDist(w_.racerPos(u.car), me), u.sees ? "sees you" : "lost sight", u.damage * 100.f, doing,
                    u.fast || allFast ? " (fast)" : "");
      w_.text(0.5f, 0.09f + 0.022f * static_cast<float>(i), b, 0.3f);
    }
    std::snprintf(b, sizeof b, "police power x%.2f for your car, +%.0f%% for pulling away", carPower_,
                  kEdgePower * edge_ * 100.f);
    w_.text(0.5f, 0.09f + 0.022f * static_cast<float>(units_.size()), b, 0.3f);
  }
}
