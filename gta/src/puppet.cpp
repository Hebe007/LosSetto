#include "puppet.hpp"
#include "pattern.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

// A car you push can't be sent off faster than you're going (plus a little): pushing it along slowly, the hits add
// up, and without this it can be shot away.
Vec3 capPushed(Vec3 vOther, Vec3 dv, Vec3 vMine) {
  Vec3 after{vOther.x + dv.x, vOther.y + dv.y, 0};
  float now = std::hypot(after.x, after.y);
  // up to a little faster than you; one already faster than you (it ran into you, or an earlier push got it there)
  // no faster than it is (round 22: with its own speed + 2 every push, pushes stacked up and shot cars off)
  float its = std::hypot(vOther.x, vOther.y), yours = std::hypot(vMine.x, vMine.y);
  float most = its >= yours ? its : yours + kPushedSpare;
  if (now <= most || now < 1e-3f) return {dv.x, dv.y, 0};
  float k = most / now;
  return {after.x * k - vOther.x, after.y * k - vOther.y, 0};
}

VehicleKind vehicleKind(int c, float handlingKg, float gtaTopKmh) {
  // compacts, sedans, SUVs, coupes, muscle, sports classics, sports, super, motorcycles, off-road, industrial,
  // utility, vans, cycles, boats, helicopters, planes, service, emergency, military, commercial, trains, open wheel
  static const float factor[] = {1, 1, 1, 1, 1, 1, 1, 1, 0.55f, 1, 3.f, 2.2f, 1.8f, 0.45f, 1, 1, 1,
                                 3.f, 1, 3.f, 2.8f, 3.f, 1};
  // industrial 95, utility 140, vans 160, service (buses) 115, military 140, commercial 115, trains 130
  static const float cap[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 95, 140, 160, 0, 0, 0, 0, 115, 0, 140, 115, 130, 0};
  static const float kg[] = {1200, 1500, 2200, 1500, 1600, 1300, 1400, 1350, 250, 2000, 9000, 5000,
                             3000, 90, 2000, 4000, 8000, 6000, 2000, 10000, 9000, 50000, 750};
  constexpr int n = static_cast<int>(sizeof factor / sizeof factor[0]);
  if (c < 0 || c >= n) return {1, 0, handlingKg > 0 ? handlingKg : 1500.f};
  VehicleKind k{factor[c], cap[c], kg[c]};
  // a light one in a heavy class (lawnmower, golf cart): like an ordinary car. Lighter than that made the AC car a
  // spinning top (and holding a strong car back at a lawnmower's top speed spins its wheels).
  (void)gtaTopKmh;
  if (k.massFactor > 1.f && c != 21 && handlingKg > 0 && handlingKg < kLightVehicleKg) k = {1.f, 0.f, 1400.f};
  return k;
}

// x / (1 + c x^n)^(1/n): x for small x, then easing off; c makes it reach exactly 1 at atFull.
float softSteerEnd(float x, float atFull) {
  if (!(x > 0)) return 0;
  if (!(atFull > 1.f)) return std::fmin(1.f, x);
  float n = kSoftEndSharpness;
  float c = 1.f - std::pow(atFull, -n);
  return std::fmin(1.f, x / std::pow(1.f + c * std::pow(x, n), 1.f / n));
}

namespace {
constexpr float kWheelSmoothing = 0.03f;  // s: AC's front-wheel angle smoothed over about this long
constexpr float kLeadSmoothing = 0.05f;   // s: the steering's speed (for the lead) smoothed over about this long
constexpr double kSteerStill = 0.04;      // s: no change from AC for this long = the steering is held still
float dist(Vec3 a, Vec3 b) {
  float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}
// Protocol gear uses CSP numbering: -1 = reverse, 0 = neutral, 1 = first...
std::string gearName(int g) { return g < 0 ? "R" : g == 0 ? "N" : std::to_string(g); }
}  // namespace

// F7: the ground under each wheel, as the AC app reports it (to tune the off-road surfaces by)
static std::string groundLine(const LinkFrame& f) {
  static const char* kNames[] = {"?", "road", "kerb", "grass", "gravel", "sand", "snow", "ice", "other"};
  static const char* kWheels[] = {"FL", "FR", "RL", "RR"};
  bool known = false;
  for (int i = 0; i < 4; i++) known = known || f.surfaceType[i] != 0 || f.surfaceGrip[i] > 0;
  if (!known) return "ground: unknown";
  std::string out = "ground";
  for (int i = 0; i < 4; i++) {
    char b[32];
    int t = f.surfaceType[i] < 9 ? f.surfaceType[i] : 8;
    std::snprintf(b, sizeof b, "%s%s %s x%.2f", i ? "  " : " ", kWheels[i], kNames[t], f.surfaceGrip[i]);
    out += b;
  }
  return out;
}

void Puppet::tick(double now, const volatile LinkState* raw, const std::string& shmStatus,
                  volatile LinkCommand* cmd, volatile HitBlock* hits) {
  hits_ = hits;
  LinkFrame f = client_.update(raw, now);
  frame_ = f;
  cmd_ = cmd;

  bool plainKey = g_.linkKeyPressed(), matchKey = g_.linkMatchKeyPressed();  // F8 / Shift+F8
  if (plainKey || matchKey) {
    if (swapToLookalike(f, now, cmd, matchKey)) {}  // in a car already: another one in its place
    else if (linked()) unlink("GTA link off" + (matchKey ? alreadyLookalike(f) : ""), now);
    else if (outsideAt_ > 0) {
      outsideAt_ = 0;
      say("GTA link: cancelled", now);
    } else if (pendingVeh_) {
      if (pendingSpawned_ && g_.exists(pendingVeh_)) g_.leaveCar(pendingVeh_);  // it stays as a GTA car
      pendingVeh_ = 0;
      pendingSpawned_ = false;
      say("GTA link: cancelled", now);
    }
    else if (cmd && f.connected && f.fresh && g_.playerVehicle()) relink(f, g_.playerVehicle(), now, cmd, matchKey);
    else link(f, now, raw ? "data rejected: " + f.problem : shmStatus, matchKey || opt_.matchCar);
  }
  if (outsideAt_ > 0 && now >= outsideAt_) {  // out of the building a moment ago: now the car (you in it)
    outsideAt_ = 0;
    cameOut_ = true;  // (got into a car or died meanwhile: no car comes)
    if (!g_.playerVehicle() && !g_.playerDeadOrArrested())
      link(f, now, raw ? "data rejected: " + f.problem : shmStatus, outsideLookalike_);
    cameOut_ = false;
  }
  if (followVeh_) followTeleport(f, now);
  if (pendingVeh_) finishTeleport(f, now);
  if (g_.diagKeyPressed()) showDiag_ = !showDiag_;

  bool driving = false;  // the car followed fresh AC data this frame
  if (linked()) {
    int inCar = g_.playerVehicle();  // getting out keeps the link: you drive the empty car from AC (round 20)
    if (!g_.exists(veh_) || g_.playerDeadOrArrested() || (inCar != 0 && inCar != veh_)) {
      unlink(inCar ? "GTA link off: you got into another car" : "GTA link off", now);
    } else {
      g_.disableVehicleControls();
      if (stepsFineAt_ > 0 && now >= stepsFineAt_) {
        g_.linkStep("linked and fine for 5 s");
        stepsFineAt_ = 0;
      }
      if (stepsFineAt_ > 0) {  // (frame 1 = the first one after linking)
        int n = ++linkedFrames_ - 1;
        if (n == 1 || n == 2 || n == 3 || n == 10 || n == 60 || n == 120) g_.linkStep("frame " + std::to_string(n) + " fine");
      }
      Vec3 cur = g_.position(veh_);
      if (haveLast_ && dist(cur, last_.pos) > kTeleportUnlinkMeters) {
        if (cmd_) {
          // a trainer moved the car: hold it there until GTA has loaded the ground, then bring the AC car over
          followVeh_ = veh_;
          followSince_ = now;
          followPos_ = cur;
          veh_ = 0;
          dashOk_ = false;
          haveLast_ = false;
          g_.hold(followVeh_, true);
          say("Teleported - waiting for the ground here, then moving the Assetto Corsa car...", now);
        } else {
          unlink("GTA link off: the car was teleported (press " + opt_.linkKey + " to link again)", now);
        }
      } else if (f.connected && f.fresh) {
        if (calPending_) calPending_ = now < calUntil_ && !calibrate(f, now);
        else if (now < calUntil_) settleHeight(f, now);
        // AC moved its car far by itself just after it fell through or rolled onto its roof: that's AC putting it
        // back at the track's start (somewhere you never drove). Bring it back to the road instead.
        // (sideways: a car put back up through the hole moves only up). Only a jump its speed can't explain, to a
        // car standing still (round 24: tumbling fast after a crash, AC's data a moment late, it was taken for that)
        float jump = std::hypot(f.pose.pos.x - acPrev_.x, f.pose.pos.y - acPrev_.y);
        float couldGo = std::max(acPrevKmh_, std::fabs(f.speedKmh)) / 3.6f * static_cast<float>(now - acPrevAt_);
        bool acJumped = haveAcPrev_ && jump > kTeleportUnlinkMeters + couldGo && std::fabs(f.speedKmh) < kStandingKmh;
        acPrev_ = f.pose.pos;
        acPrevAt_ = now;
        acPrevKmh_ = std::fabs(f.speedKmh);
        haveAcPrev_ = true;
        if (acJumped && opt_.autoReset && now - troubleAt_ < 5.0 && now - lastReset_ > 1.5) backToRoad(now);
        last_ = f.pose;
        Vec3 up = rotate(last_.rot, {0, 0, 1});
        last_.pos = {last_.pos.x + up.x * lift_, last_.pos.y + up.y * lift_, last_.pos.z + up.z * lift_};
        haveLast_ = true;
        CarDamage wantDamage = opt_.carDamage ? CarDamage::kFull : opt_.gtaDamage ? CarDamage::kLooks : CarDamage::kOff;
        stage("damage");
        if (wantDamage != damageOn_) { g_.setCarDamage(veh_, wantDamage); damageOn_ = wantDamage; }
        stage("hits");
        feedHit(f, now);  // before setPose: GTA's physics since last frame
        stage("tyres");
        feedTyres(f, now);
        // optional: the AC car as heavy as the kind of GTA vehicle it's shown as
        // (not for a lookalike: that's only the look, AC does the driving)
        float wantMass = opt_.vehicleWeight && !lookalike_ ? g_.massFactor(veh_) : 1.f;
        if (std::fabs(wantMass - sentMass_) > 0.01f) requestMass(wantMass);
        // held still too while GTA's steering is measured (moving would spoil the sweep)
        bool measuring = ms_.sweeping(now);
        // steering yourself meanwhile spoils it (GTA may read your wheel too): it waits and starts over once you let go
        bool handsOn = std::fabs(f.steerDeg) > kSweepHandsOnDeg;
        if (!measuring) measureSince_ = -1;
        else if (measureSince_ < 0) measureSince_ = now;
        if (measuring && handsOn) {
          // not for ever: the AC app holds the car at most 6 s, and a sweep takes 2 s after letting go
          bool giveUp = now - measureSince_ > kSweepWaitSeconds;
          ms_.start(veh_, now, !giveUp, opt_.knownWheelList, opt_.knownWheelSlot);  // giving up: from your driving
          measuring = ms_.sweeping(now);
          if (!measuring) measureSince_ = -1;
        }
        if (measuring) g_.drawText(0.5f, 0.12f, handsOn ? "Measuring the steering - let go of the wheel for a moment"
                                                        : "Measuring the steering - one moment...");
        uint32_t wantOptions = (opt_.warmTyres ? 1u : 0u) | (opt_.holdCar || measuring || now < stopUntil_ ? 2u : 0u);
        float wantCap = opt_.vehicleTopSpeed && !lookalike_ ? g_.speedCapKmh(veh_) : 0.f;
        if (cmd_ && (wantOptions != sentOptions_ || cmd_->options != wantOptions || wantCap != sentCap_)) {
          if (!cmdStarted_) {
            cmdOut_.blowId = cmd_->blowId;
            cmdOut_.teleportId = teleportId_ = cmd_->teleportId;
            cmdOut_.fuelId = cmd_->fuelId;
            cmdOut_.massId = cmd_->massId;
            cmdStarted_ = true;
          }
          cmdOut_.options = wantOptions;
          cmdOut_.speedCapKmh = wantCap;
          writeCommand();
          sentOptions_ = wantOptions;
          sentCap_ = wantCap;
        }
        stage("pose");
        g_.setPose(veh_, shownPose(f, now));
        stage("steering");
        float lock = f.steerLockDeg > 1.f ? f.steerLockDeg : 450.f;  // AC: + = right; GTA: + = left
        float inv = opt_.steerInvert ? -1.f : 1.f;
        // AC's real front-wheel angle against GTA's own steering lock for this car: GTA's wheels turn exactly as far
        // as AC's (up to GTA's lock); otherwise the steering wheel's share of its lock, times steer_scale
        float gtaLock = opt_.steerMatch && !std::isnan(f.wheelAngleDeg) ? g_.steerLock(veh_) : 0.f;
        steerMatched_ = gtaLock > 0.05f;
        float speedMs = std::fabs(f.speedKmh) / 3.6f;
        if (veh_ != msVehicle_) {  // a newly linked car: measure GTA's wheels (a calibration sweep if standing)
          msVehicle_ = veh_;
          WheelSlot saved;  // this model measured before: no sweep
          auto it = opt_.steerByModel.find(g_.modelName(veh_));
          bool have = it != opt_.steerByModel.end() && slotFromText(it->second, saved);
          g_.linkStep(have ? "steering known for this car" : "measuring the steering");
          ms_.start(veh_, now, speedMs < kStandingMs, opt_.knownWheelList, opt_.knownWheelSlot, have ? &saved : nullptr);
        }
        // measured: this car's own share of what it's asked, and Wheel turn against what GTA really shows
        float gShare = ms_.found() ? ms_.share() : kGtaSteerShare;
        float turn = ms_.found() ? opt_.wheelTurnSeen : opt_.wheelTurn;
        float wantedShown = 0;  // the angle GTA's wheels should show (+ = left), for the measuring
        float bias, target = 0;
        if (steerMatched_) {
          // AC's angle, lightly smoothed: the wheels' direction moves a little with the suspension all the time
          float acNow = f.wheelAngleDeg * 0.0174533f;
          if (std::isnan(acRad_) || acRadAt_ < 0 || now - acRadAt_ > 0.2) acRad_ = acNow;
          else acRad_ += std::clamp(static_cast<float>(now - acRadAt_) / kWheelSmoothing, 0.f, 1.f) * (acNow - acRad_);
          acRadAt_ = now;
          float acRad = acRad_;
          // GTA's wheels as far as AC's (times the "wheel turn" setting, to taste: real wheels turn little), through
          // one way only: GTA's steering input. GTA's steer bias would add on top of it, so it stays 0. GTA turns its
          // wheels only about 3/4 of that input (seen in game), so it's asked for a third more. Learning that share
          // from GTA's own angle went wrong (that value doesn't match what you see), so it's fixed.
          steerSeen_ = g_.steerNow(veh_);
          float wantRad = acRad * turn;
          float want = std::fmin(std::fabs(wantRad), kMaxGtaSteerLock);  // drift cars, if switched on
          if (opt_.steerFullLock && want > gtaLock + 0.005f && g_.setSteerLock(veh_, want)) gtaLock = want;
          // AC's front wheels at full lock: from the car's steering ratio (wheel angle per steering-wheel degree)
          if (std::fabs(f.steerDeg) > 30.f && std::fabs(f.wheelAngleDeg) > 2.f && f.steerLockDeg > 1.f) {
            float lockNow = std::fabs(acRad / f.steerDeg) * f.steerLockDeg;
            acLockRad_ = acLockRad_ > 0 ? acLockRad_ + 0.05f * (lockNow - acLockRad_) : lockNow;
          }
          // what GTA's steering input is asked for: AC's angle x wheel turn, plus a third (GTA gives ~3/4). A big
          // wheel turn would reach GTA's end long before AC's wheels are at full lock: with the soft end GTA's
          // steering eases off smoothly towards its end, so GTA's full lock comes with AC's.
          float ask = std::fabs(wantRad) / gtaLock / gShare;
          float atFullLock = acLockRad_ * turn / gtaLock / gShare;
          ask = opt_.steerSoftEnd ? softSteerEnd(ask, atFullLock) : std::fmin(1.f, ask);
          askNow_ = ask;
          ask *= wantRad < 0 ? -1.f : 1.f;  // AC: + = right
          bias = std::fmax(-1.f, std::fmin(1.f, -ask * inv + opt_.steerOffset / gShare));
          // measured: the same value both ways, so what GTA draws over what it was asked is this car's own share
          // whichever of the two its wheels follow (else the share would feed on itself and shrink)
          target = std::fmax(-1.f, std::fmin(1.f, ms_.found() ? bias : bias * gShare));
          wantedShown = bias * gShare * gtaLock;  // what GTA can show of it (not past its lock)
        } else {
          bias = -f.steerDeg / lock * opt_.steerScale * inv + opt_.steerOffset;
        }
        // the lead: how fast the steering moves, from AC's own updates. GTA often draws two frames per AC update; a
        // rate taken every frame jumps between 0 and double, and the wheels shake.
        if (prevBiasAt_ < 0 || bias != prevBias_) {
          if (prevBiasAt_ >= 0 && now > prevBiasAt_) {
            float dt = static_cast<float>(now - prevBiasAt_);
            steerRate_ += std::clamp(dt / kLeadSmoothing, 0.f, 1.f) * ((bias - prevBias_) / dt - steerRate_);
          }
          prevBias_ = bias;
          prevBiasAt_ = now;
        } else if (now - prevBiasAt_ > kSteerStill) {
          steerRate_ = 0;  // the steering held still
        }
        float ahead = opt_.steerLead > 0 ? bias + steerRate_ * opt_.steerLead : bias;
        bool sweep = ms_.sweeping(now);
        if (sweep) ahead = target = ms_.sweepInput(now);  // calibrating: GTA steers by itself for a moment
        float sent = std::fmax(-1.f, std::fmin(1.f, ahead));
        stage("steering written");
        g_.setSteer(veh_, sent, steerMatched_ || sweep ? true : opt_.steerInput, !(steerMatched_ || sweep));
        if (steerMatched_ || sweep) g_.setSteerDirect(veh_, target);  // where the wheels should be, no lead
        float lockNow = gtaLock > 0.05f ? gtaLock : g_.steerLock(veh_);
        if (lockNow > 0.05f) ms_.tick(veh_, now, sent, lockNow, speedMs, wantedShown);
        // GTA's throttle only revs GTA's engine for its rev counter: not needed once the needle shows AC's rpm
        stage("pedals");
        if (opt_.pedals) g_.setPedals(veh_, dashOk_ && opt_.dashRpm ? 0.f : f.gas, f.brake);
        float rev = opt_.dashRpm ? gtaRevShare(f.rpm, f.rpmLimiter, opt_.dashRpmReal ? 1.f : opt_.dashRpmScale,
                                               opt_.dashRpmReal, opt_.dashRpmDialEnd, opt_.dashNeedleAtEnd)
                                 : -1.f;
        if (opt_.dashRpm && opt_.needleHold >= 0) rev = opt_.needleHold;  // the rev dial prompt: at its last number
        if (opt_.needleTest) {  // hold GTA's needle at fixed values in turn, to read the dial by eye
          int n = static_cast<int>(sizeof kNeedleTestValues / sizeof kNeedleTestValues[0]);
          int step = static_cast<int>(now / kNeedleTestSeconds) % n;
          rev = kNeedleTestValues[step];
          char b[120];
          std::snprintf(b, sizeof b, "REV NEEDLE TEST  step %d of %d (value %.1f) - note what the dial shows", step + 1, n,
                        rev);
          g_.drawText(0.5f, 0.06f, b);
        }
        stage("dashboard");
        dashOk_ = g_.setDashboard(veh_, rev,
                                  opt_.dashSpeed ? f.speedKmh / 3.6f * opt_.dashSpeedScale : -1.f);
        // the dashboard's place in GTA's memory not found (a GTA update moved it): say so once, plainly (not for one
        // car whose values there look odd: that's not the GTA version)
        if (dashOk_ || !(opt_.dashRpm || opt_.dashSpeed) || versionSaid_ || g_.dashboardFound()) dashOffSince_ = -1;
        else if (dashOffSince_ < 0) dashOffSince_ = now;
        else if (now - dashOffSince_ > kVersionSayAfter) {
          versionSaid_ = true;
          say("This GTA version" + (opt_.gameVersion.empty() ? std::string() : " (" + opt_.gameVersion + ")") +
                  " isn't known to Los Setto yet: GTA's own rev needle and speedometer show until a Los Setto update."
                  " Everything else works.", now);
        }
        stage("map checks");
        bool off = offMap(last_.pos);
        if (onGround_) lastOnGround_ = {last_.pos, gtaHeadingDeg(rotate(last_.rot, {0, 1, 0})), f.speedKmh, true, f.pose.vel, now};
        if (off) g_.drawText(0.5f, 0.12f, "Off the map - reset the car in Assetto Corsa (spot saved to gta_link_holes.txt)");
        if (off && !wasOffMap_) g_.logHole(last_.pos);
        wasOffMap_ = off;
        if (!off) offSince_ = -1;
        else if (offSince_ < 0) offSince_ = now;
        // before AC puts the car back at the start; soon again if it was back up and drops straight through
        // (resetHere goes back along the road then), else not more than every 2 s
        else if (opt_.autoReset && now - offSince_ > 0.4 && now - lastReset_ > (offSince_ > lastReset_ ? 0.5 : 2.0)) {
          std::string why = "fell through the map (no ground under the car, GTA's ground above it)";
          if (lastOnGround_.known) {  // where it went in (it's found further on, metres under)
            char m[128];
            std::snprintf(m, sizeof m, "; last on the ground at %.1f, %.1f, %.1f heading %.0f, %.0f km/h",
                          lastOnGround_.pos.x, lastOnGround_.pos.y, lastOnGround_.pos.z,
                          std::fmod(lastOnGround_.heading + 360.f, 360.f),
                          lastOnGround_.kmh);
            why += m;
          }
          g_.logReset(why, last_.pos);
          resetHere(now, true);
        }
        // Going into the ground (round 26: "crashing into them can cause you to fall through. Hitting them with the
        // wheels is fine though" - AC's body went into a hillside and dropped through, and was only caught 3 m under
        // and put back further on): GTA's ground well above the car's middle, inside the car, for two frames - put
        // back on top right there, before it falls
        if (!intoGround_) intoSince_ = -1;
        else if (intoSince_ < 0) intoSince_ = now;
        else if (opt_.autoReset && now - intoSince_ >= kIntoGroundFor && now - lastReset_ > 1.0) {
          char why[128];
          std::snprintf(why, sizeof why, "into the ground (crashed into a slope?): GTA's ground %.2f m above the car's middle",
                        intoDepth_);
          resetHere(now, false);
          g_.logReset(why, last_.pos);
          say("Into the ground - put back on top here", now);
          intoSince_ = -1;
        }
        // Full speed into a mountainside (25 Dec: "you still drive through them"): the car is through the zone above
        // within a frame, and was next noticed 5 m under. Stopped in front of it instead.
        if (!intoHill_ || now - lastOnGround_.t > kIntoHillWithin) intoHillSince_ = -1;
        else if (intoHillSince_ < 0) intoHillSince_ = now;
        if (intoHillSince_ >= 0 && opt_.autoReset && now - lastReset_ > 1.0 && now > intoHillSince_) {
          Vec3 at = last_.pos;
          if (backFromHill(now)) {
            g_.logReset("drove into a mountainside: put back in front of it", at);
            say("Into the mountain - put back in front of it", now);
            off = false;
          }
          intoHillSince_ = -1;
        }
        // on its roof or side and (nearly) stopped for 3 s: back on its wheels right there (round 24: time for F9
        // yourself first)
        bool roof = rotate(last_.rot, {0, 0, 1}).z < 0.3f;
        if (off || roof) troubleAt_ = now;
        if (!roof || f.speedKmh > 5.f) roofSince_ = -1;
        else if (roofSince_ < 0) roofSince_ = now;
        else if (opt_.autoReset && now - roofSince_ > kRoofSeconds && now - lastReset_ > 2.0) {
          resetHere(now, false);
          g_.logReset("on its roof or side, stopped, for 3 s", last_.pos);
          say("On the roof - put back on the wheels here", now);
          roofSince_ = -1;
        }
        // Sunk into the road (after a big landing or a crash) and not moving: GTA's ground is above the car's centre.
        bool sunk = false;
        float sz;
        if (!off && f.speedKmh < 10.f && g_.groundZ({last_.pos.x, last_.pos.y, last_.pos.z + 1.f}, sz))
          sunk = sz > last_.pos.z + 0.15f && sz <= last_.pos.z + 1.f;
        if (!sunk) sunkSince_ = -1;
        else if (sunkSince_ < 0) sunkSince_ = now;
        else if (opt_.autoReset && now - sunkSince_ > 1.0 && now - lastReset_ > 2.0) {
          char why[96];
          std::snprintf(why, sizeof why, "sunk: GTA's ground %.2f m above the car's centre for 1 s", sz - last_.pos.z);
          resetHere(now, false);
          g_.logReset(why, last_.pos);
          say("Stuck in the ground - put back on the road here", now);
          sunkSince_ = -1;
        }
        // a trail of places you drove fine, to go back to if a hole keeps swallowing the car at the same spot
        if (!off && !sunk && !roof && f.speedKmh > 5.f && now - lastCrumb_ > 0.5) {
          Vec3 fw = rotate(last_.rot, {0, 1, 0});
          crumbs_.push_back({last_.pos, fw, now});
          if (crumbs_.size() > 150) crumbs_.erase(crumbs_.begin());
          lastCrumb_ = now;
        }
        // bumps the AC car meets, written down where they happen (gta_link_bumps.txt; round 26)
        if (off) bumps_.reset();
        else if (auto b = bumps_.feed(now, f.pose, f.speedKmh, f.rideHeight, f.surfaceType)) {
          float gz = 0;
          bool have = g_.groundZ({b->pos.x, b->pos.y, b->pos.z + 1.f}, gz);
          g_.logBump(bumpText(*b, have, gz));
        }
        if (g_.rewindKeyPressed()) rewind(now);
        if (g_.resetKeyPressed()) {
          // what the stuck car looked like: where GTA's ground is around the car's centre, and how fast AC says it goes
          auto probe = [&](float above) {
            float z;
            char b[16];
            if (!g_.groundZ({last_.pos.x, last_.pos.y, last_.pos.z + above}, z)) return std::string("none");
            std::snprintf(b, sizeof b, "%+.2f", z - last_.pos.z);
            return std::string(b);
          };
          char line[200];
          std::snprintf(line, sizeof line, "%.1f,%.1f,%.1f  speed %.0f km/h  gas %.2f  ground from +1m: %s  +2m: %s  +4m: %s",
                        last_.pos.x, last_.pos.y, last_.pos.z, f.speedKmh, f.gas, probe(1.f).c_str(),
                        probe(2.f).c_str(), probe(4.f).c_str());
          g_.logStuck(line);
          resetHere(now, off);
        }
        if (showDiag_) {
          char d[240], wheels[80];
          if (std::isnan(f.wheelAngleDeg)) std::snprintf(wheels, sizeof wheels, "unknown");
          else  // AC's angle, AC's full lock (worked out), what GTA's input is asked for, GTA's lock
            std::snprintf(wheels, sizeof wheels, "%.1f of %.0f deg -> GTA input %.2f of lock %.0f", f.wheelAngleDeg,
                          acLockRad_ * 57.2958f, askNow_, g_.steerLock(veh_) * 57.2958f);
          std::snprintf(d, sizeof d,
                        "AC gas %.2f brake %.2f steer %.0f  front wheels %s (%s, x%.2f%s, %.0f km/h)  hits sent %d (%d snags)%s",
                        f.gas, f.brake, f.steerDeg, wheels, steerMatched_ ? "matched" : "steer_scale",
                        ms_.found() ? opt_.wheelTurnSeen : opt_.wheelTurn,
                        opt_.steerSoftEnd ? " soft end" : "", f.speedKmh, hitsSent_, snags_,
                        hits_ ? "" : " (no hits memory)");
          g_.drawText(0.5f, 0.74f, d);  // the GTA lines below run to 4 rows (dashboard, steering)
          g_.drawText(0.5f, 0.71f, ms_.status());
          char at[48];  // GTA's map position: to look up the ground there (surfacegen.probe --at X,Y)
          std::snprintf(at, sizeof at, "  at %.0f, %.0f", last_.pos.x, last_.pos.y);
          g_.drawText(0.5f, 0.68f, groundLine(f) + at);
          if (!matchLine_.empty()) g_.drawText(0.5f, 0.65f, matchLine_);
          g_.drawText(0.5f, 0.78f, g_.diagnostics(veh_));
        }
        char hud[96];
        std::snprintf(hud, sizeof hud, "%.0f km/h   gear %s   %.0f rpm", f.speedKmh, gearName(f.gear).c_str(), f.rpm);
        if (opt_.hudLine) g_.drawLabel(0.85f, 0.92f, hud);
        driving = inCar == veh_;  // speed effects this frame (below); not on foot (remote control)
        stage("the rest of the frame");
      } else {
        Pose frozen = last_;
        frozen.vel = {0, 0, 0};
        frozen.angVel = {0, 0, 0};
        g_.setPose(veh_, frozen);
        g_.drawText(0.5f, 0.12f, "GTA link: waiting for Assetto Corsa");
      }
    }
  }

  // speed effects (motion blur, road shake) from AC's speed, only while driving and no menu is open; one "all off"
  // when they stop, whatever stopped them (unlinked, AC paused, a trainer teleport)
  {
    bool fxNow = driving && !opt_.speedFxPaused;
    SpeedFx fx = fxNow ? speedFx(opt_.speedEffects, f.speedKmh, fpViewDegrees(opt_.fpView)) : SpeedFx{};
    float kmh = std::fabs(f.speedKmh);
    if (!fxNow || opt_.speedBoostFrom <= 0) boostOn_ = false;
    else if (kmh >= opt_.speedBoostFrom) boostOn_ = true;
    else if (kmh < opt_.speedBoostFrom - kSpeedBoostOffBelow) boostOn_ = false;
    fx.boost = boostOn_;
    fx.on = fx.on || fx.boost;
    if (fx.on || fxOn_) { stage("speed effects"); g_.speedEffects(fx); }
    fxOn_ = fx.on;
  }
  if (now < msgUntil_) g_.drawText(0.5f, 0.05f, msg_);
}

void Puppet::feedHit(const LinkFrame& f, double now) {
  Game::Hit h;
  if (!g_.takeHit(veh_, h) || !hits_ || opt_.hitStrength <= 0) return;  // (always asked: it also tells GTA's side
                                                                         // not to hold the car frozen for this contact)
  // Once per contact: the AC car's new speed takes a couple of frames to reach GTA; until then GTA still sees
  // the old speed pressing into the other car, which is not a new hit.
  if (now < hitQuietUntil_) return;
  float mass = f.massKg > 100.f ? f.massKg : 1300.f;
  // whose weight takes the hit: the GTA vehicle's (a bike is knocked about, a truck shoves cars aside) or the AC car's
  float mine = opt_.hitUsesGtaWeight && h.ownMass > 0 ? h.ownMass : mass;
  // lever arms: from each car's centre to where they touched (no arm for pedestrians and objects: no turning known)
  Vec3 r1{h.point.x - h.centre.x, h.point.y - h.centre.y, 0};
  Vec3 r2 = h.other ? Vec3{h.point.x - h.otherCentre.x, h.point.y - h.otherCentre.y, 0} : Vec3{0, 0, 0};
  bool snag = false, turned = false;
  // a GTA car's tyres and brakes resist being shoved, so in a short hit it acts heavier than it is
  // ... but pushing one along slowly is a push, not a crash: its own weight, no bounce (else it feels like a brick)
  // the other's velocity before the crash: from the frame before when GTA's side knows it
  Vec3 vO = h.otherBefore ? h.vOtherBefore : h.vOther;
  Vec3 relV{h.vCommanded.x - vO.x, h.vCommanded.y - vO.y, 0};
  float rel = std::hypot(relV.x, relV.y);
  // how fast our car goes right where they touch: turning counts too (26 Dec: a handbrake turn, your tail swinging into
  // an oncoming car's nose, stopped the swing but never threw it back)
  float yaw = h.other ? std::fmax(-kMostSpin, std::fmin(kMostSpin, last_.angVel.z)) : 0.f;
  Vec3 swing{-yaw * r1.y, yaw * r1.x, 0};
  Vec3 before{h.vCommanded.x + swing.x, h.vCommanded.y + swing.y, h.vCommanded.z};
  Vec3 after{h.vAfter.x + swing.x, h.vAfter.y + swing.y, h.vAfter.z};
  if (h.other) { carHit_ = h.other; carHitSpeed_ = rel; }  // for the police chase: damage to its cars
  // a 5-star chase (GTA's full damage on your car): hard hits wreck your engine too - GTA's own damage from a
  // police car ramming you hardly touches it (round 22: your car never caught fire); three hard ones and it burns
  if (opt_.carDamage && h.other && rel > kEngineHitFrom)
    g_.damageEngine(veh_, std::fmin(kEngineHitMost, (rel - kEngineHitFrom) * kEnginePerMs));
  bool push = rel < kSlowPush && std::hypot(before.x - vO.x, before.y - vO.y) < kSlowPush;
  float other = h.other ? h.otherMass * (push ? kPushWeight : opt_.trafficWeight) : h.otherMass;
  float mu = h.other ? scrapeFriction(opt_.hitFriction, h.centre, h.otherCentre, relV, h.square) : 0.f;
  Vec3 dv = collisionDv(before, after, vO, mine, other, h.away, push ? 0.f : kHitRestitution, r1, r2, mu, h.body, &snag,
                        h.otherBefore, h.square, &turned);
  if (snag) snags_++;
  float size = std::sqrt(dv.x * dv.x + dv.y * dv.y);
  if (size < kHitMinDv) return;
  if (size > kHitMaxDv) dv = {dv.x * kHitMaxDv / size, dv.y * kHitMaxDv / size, 0};
  // the GTA car gets its share too (GTA's own push on it is small: our car is pressed back to AC's speed at once)
  if (h.other && opt_.trafficPush > 0) {
    OtherPush op = otherResponse(dv, {h.vAfter.x - h.vCommanded.x, h.vAfter.y - h.vCommanded.y, 0}, mine, other,
                                 h.otherMass, h.point, h.otherCentre, opt_.trafficPush);
    op.dv = capPushed(h.vOther, op.dv, h.vCommanded);
    op.spin = std::fmax(-kMaxPushedSpin, std::fmin(kMaxPushedSpin, op.spin));
    g_.pushOther(h.other, op.dv, op.spin);
  }
  // AC's tyres grip at once and soak up a sideways shove: give the sideways part of the hit extra
  Vec3 fw = rotate(last_.rot, {0, 1, 0});
  float fl = std::sqrt(fw.x * fw.x + fw.y * fw.y);
  if (fl > 1e-3f && opt_.hitSideways != 1.f) {
    fw = {fw.x / fl, fw.y / fl, 0};
    float along = dv.x * fw.x + dv.y * fw.y;
    Vec3 side = {dv.x - along * fw.x, dv.y - along * fw.y, 0};
    dv = {along * fw.x + side.x * opt_.hitSideways, along * fw.y + side.y * opt_.hitSideways, 0};
  }
  hitQuietUntil_ = now + 0.2;
  // hit_spin scales how far off-centre the hit counts (0 = through the centre: no spin)
  float arm = opt_.hitSpin;
  // ... and never leaves you turning faster than kMostHitSpin (what you were turning already counts too)
  float turns = arm * (r1.x * dv.y - r1.y * dv.x) * opt_.hitStrength / kYawInertiaPerKg;
  float most = std::fmax(kMostHitSpin, std::fabs(yaw));
  if (std::fabs(yaw + turns) > most) arm *= std::fmax(0.f, (std::copysign(most, turns) - yaw) / turns);
  Vec3 at{h.centre.x + (h.point.x - h.centre.x) * arm, h.centre.y + (h.point.y - h.centre.y) * arm,
          h.centre.z + (h.point.z - h.centre.z) * arm};
  Impulse imp0{gtaToAc(at), gtaToAc({dv.x * mass, dv.y * mass, dv.z * mass})};
  const Impulse* imp = &imp0;
  HitBlock b{};
  bool read = false;
  for (int i = 0; i < 4 && !(read = seqRead(hits_, b)); i++) {}
  // still mid-write: a GTA that died while writing it (we're its only writer). Start a clean block: the AC app
  // takes a count lower than it has seen as GTA having restarted.
  if (!read) b = HitBlock{};
  uint32_t slot = (b.count % kHitRing) * 3;
  b.point[slot] = imp->point.x; b.point[slot + 1] = imp->point.y; b.point[slot + 2] = imp->point.z;
  b.impulse[slot] = imp->impulse.x * opt_.hitStrength;
  b.impulse[slot + 1] = imp->impulse.y * opt_.hitStrength;
  b.impulse[slot + 2] = imp->impulse.z * opt_.hitStrength;
  b.count++;
  seqWrite(hits_, b);
  hitsSent_++;
  Vec3 sent{dv.x * opt_.hitStrength, dv.y * opt_.hitStrength, 0};
  float turn = h.other ? ((at.x - h.centre.x) * sent.y - (at.y - h.centre.y) * sent.x) / kYawInertiaPerKg : 0.f;
  if (h.other) {  // where on our car, how fast, what it did (25 Dec: corner hits gave speed)
    Quat inv{-last_.rot.x, -last_.rot.y, -last_.rot.z, last_.rot.w};
    Vec3 on = rotate(inv, {h.point.x - h.centre.x, h.point.y - h.centre.y, 0});
    float was = std::hypot(h.vCommanded.x, h.vCommanded.y), is = std::hypot(h.vCommanded.x + dv.x, h.vCommanded.y + dv.y);
    // GTA's own push (its way: 0 = straight back, 90 = to your left) and the other's weight, to see why a hit is weak
    Vec3 pushed = rotate(inv, {h.vAfter.x - h.vCommanded.x, h.vAfter.y - h.vCommanded.y, 0});
    Vec3 its = rotate(inv, {h.otherCentre.x - h.centre.x, h.otherCentre.y - h.centre.y, 0});  // (turning: + = right)
    char line[340];
    std::snprintf(line, sizeof line, "touched %.1f m right, %.1f m ahead of the middle  %.0f km/h -> %.0f km/h  "
                  "%.0f km/h between you  GTA's push %.1f m/s at %.0f deg  %.0f kg  its middle %.1f m right, %.1f m "
                  "ahead  turning %.0f, the hit %+.0f deg/s%s%s%s", on.x, on.y, was * 3.6f,
                  is * 3.6f, rel * 3.6f, std::hypot(pushed.x, pushed.y),
                  std::atan2(-pushed.x, -pushed.y) * 57.29578f, other, its.x, its.y, -yaw * 57.29578f, -turn * 57.29578f,
                  h.inward > 0.05f ? "  (GTA pushed inwards: put right)" : "",
                  turned ? "  (straight into it: counted as that)" : "", is > was + 0.5f ? "  FASTER" : "");
    g_.logHit(line);
  }
  // AC's answer takes a few frames to come back: the GTA car goes at the new speed meanwhile (no ram)
  if (aheadSince_ < 0) { aheadSince_ = now; aheadAcVel_ = f.pose.vel; aheadDv_ = sent; aheadSpin_ = turn; }
  else { aheadDv_ = {aheadDv_.x + sent.x, aheadDv_.y + sent.y, 0}; aheadSpin_ += turn; }
  aheadSpin_ = std::fmax(-kMostSpin, std::fmin(kMostSpin, aheadSpin_));
}

Pose Puppet::shownPose(const LinkFrame& f, double now) {
  Pose shown = last_;
  if (aheadSince_ < 0) return shown;
  float need = std::hypot(aheadDv_.x, aheadDv_.y);
  float got = need > 1e-3f ? ((f.pose.vel.x - aheadAcVel_.x) * aheadDv_.x + (f.pose.vel.y - aheadAcVel_.y) * aheadDv_.y) / need
                           : need;
  if (need < 1e-3f || got >= kAheadArrived * need || now - aheadSince_ > kAheadMost) {  // AC has it (or never will)
    aheadSince_ = -1;
    return shown;
  }
  float t = static_cast<float>(now - aheadSince_);
  shown.vel = {shown.vel.x + aheadDv_.x, shown.vel.y + aheadDv_.y, shown.vel.z};
  shown.pos = {shown.pos.x + aheadDv_.x * t, shown.pos.y + aheadDv_.y * t, shown.pos.z};
  shown.angVel.z += aheadSpin_;  // (only how fast it turns: turning the car itself ahead would jump back when AC answers)
  return shown;
}

// Tyres: GTA bursts one (spike strip, a cop shooting it) -> ask AC to blow it; while AC has it blown, GTA's stays
// burst too; once AC no longer has it blown (repaired, F9 repair), GTA's is fixed.
void Puppet::feedTyres(const LinkFrame& f, double now) {
  uint32_t gta = g_.burstTyres(veh_);
  if (blowPending_ && (f.tyresBlown & blowPending_) == blowPending_) blowPending_ = 0;  // AC did it
  if (blowPending_ && now - blowSentAt_ > 2.0) blowPending_ = 0;                        // AC didn't: give up
  uint32_t fresh = gta & ~knownBurst_ & ~f.tyresBlown;  // burst since we last looked
  if (fresh && cmd_ && now >= hitQuietUntil_) {
    if (!cmdStarted_) {
      cmdOut_.blowId = cmd_->blowId;
      cmdOut_.teleportId = teleportId_ = cmd_->teleportId;  // keep the teleport id as it is: no new teleport
      cmdOut_.fuelId = cmd_->fuelId;
      cmdOut_.massId = cmd_->massId;
      cmdStarted_ = true;
    }
    blowPending_ |= fresh;
    knownBurst_ |= fresh;
    blowSentAt_ = now;
    cmdOut_.blowId++;
    cmdOut_.blowMask = blowPending_;
    writeCommand();
    say(std::string("Tyre burst: ") + ((fresh & 3) ? "front" : "rear"), now);
  }
  // just after a hit or a move: not asked yet, but left burst (asked for once the quiet moment is over)
  uint32_t keep = f.tyresBlown | blowPending_ | (now < hitQuietUntil_ ? fresh : 0u);
  g_.syncTyres(veh_, keep);
  knownBurst_ = (knownBurst_ | (gta & f.tyresBlown)) & keep;  // the rest GTA has just fixed
}

void Puppet::requestMass(float factor) {
  if (!cmd_) return;
  if (!cmdStarted_) {
    cmdOut_.blowId = cmd_->blowId;
    cmdOut_.teleportId = teleportId_ = cmd_->teleportId;
    cmdOut_.fuelId = cmd_->fuelId;
    cmdOut_.massId = cmd_->massId;
    cmdStarted_ = true;
  }
  cmdOut_.massId++;
  cmdOut_.massFactor = factor;
  writeCommand();
  sentMass_ = factor;
}

void Puppet::requestFuel(float litres) {
  if (!cmd_ || litres <= 0) return;
  if (!cmdStarted_) {
    cmdOut_.blowId = cmd_->blowId;
    cmdOut_.teleportId = teleportId_ = cmd_->teleportId;
    cmdOut_.fuelId = cmd_->fuelId;
    cmdOut_.massId = cmd_->massId;
    cmdStarted_ = true;
  }
  cmdOut_.fuelId++;
  cmdOut_.fuelAdd = litres;
  writeCommand();
}

void Puppet::writeCommand() {
  cmdOut_.magic = LINK_MAGIC;
  cmdOut_.version = LINK_VERSION;
  cmdOut_.seq = cmd_->seq;
  seqWrite(cmd_, cmdOut_);
}

bool Puppet::sendTeleport(Vec3 acPos, Vec3 acFwd) {
  if (!cmd_) return false;
  if (!cmdStarted_) {  // continue the ids already in the block (the AC app ignores ids it has seen)
    teleportId_ = cmd_->teleportId;
    cmdOut_.blowId = cmd_->blowId;
    cmdOut_.fuelId = cmd_->fuelId;
    cmdOut_.massId = cmd_->massId;
    cmdStarted_ = true;
  }
  cmdOut_.teleportId = ++teleportId_;
  cmdOut_.pos[0] = acPos.x; cmdOut_.pos[1] = acPos.y; cmdOut_.pos[2] = acPos.z;
  cmdOut_.fwd[0] = acFwd.x; cmdOut_.fwd[1] = acFwd.y; cmdOut_.fwd[2] = acFwd.z;
  writeCommand();
  return true;
}

void Puppet::resetHere(double now, bool off) {
  bumps_.reset();  // the car is put somewhere: no bump from that
  lastOnGround_.known = false;
  Vec3 p = last_.pos;
  Vec3 fwd = rotate(last_.rot, {0, 1, 0});
  // Fell through again at the same hole: putting the car back on top would drop it again. Go back along the trail
  // to a place at least 40 m before it, facing the way you drove there.
  bool again = off && now - lastFallAt_ < 30.0 && std::hypot(p.x - lastFall_.x, p.y - lastFall_.y) < 25.f;
  if (off) { lastFall_ = p; lastFallAt_ = now; }
  bool back = false;
  if (again) {
    for (size_t i = crumbs_.size(); i-- > 0;) {
      if (std::hypot(crumbs_[i].pos.x - p.x, crumbs_[i].pos.y - p.y) > 40.f) {
        p = crumbs_[i].pos;
        fwd = crumbs_[i].fwd;
        back = true;
        break;
      }
    }
  }
  float gz = p.z;
  bool found = back  ? g_.groundZ({p.x, p.y, p.z + 3.f}, gz) && gz > p.z - 5.f
               : off ? g_.groundZ({p.x, p.y, p.z + 50.f}, gz)  // fell through: the ground is above us
                     : g_.groundZ({p.x, p.y, p.z + 1.5f}, gz) && gz <= p.z + 1.5f && gz > p.z - 3.f;  // also sunk in
  if (!found) gz = back ? p.z - 0.5f : p.z;
  fwd.z = 0;  // level, wheels down
  float len = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y);
  fwd = len > 1e-3f ? Vec3{fwd.x / len, fwd.y / len, 0} : Vec3{0, 1, 0};
  if (sendTeleport(gtaToAc({p.x, p.y, gz + 1.f}), gtaToAc(fwd))) {
    lastReset_ = now;
    hitQuietUntil_ = now + 1.0;
    say(back  ? "Fell through here again - put back a bit before the hole (spot saved to gta_link_holes.txt)"
        : off ? "Fell through - put back on the road here"
              : "Car reset here (" + opt_.resetKey + ")", now);
  }
}

// In front of the mountainside you drove into: kHillBack metres back the way you came from where you last were on the
// ground, facing as you did.
bool Puppet::backFromHill(double now) {
  auto g = lastOnGround_;
  Vec3 fwd = rotate(last_.rot, {0, 1, 0}), way{g.vel.x, g.vel.y, 0};
  float v = std::hypot(way.x, way.y);
  if (v < 2.f) { way = {fwd.x, fwd.y, 0}; v = std::hypot(way.x, way.y); }
  if (v < 1e-3f) return false;
  Vec3 p{g.pos.x - way.x / v * kHillBack, g.pos.y - way.y / v * kHillBack, g.pos.z};
  float gz;
  if (!g_.groundZ({p.x, p.y, p.z + 1.f}, gz) || gz < p.z - 10.f) p = g.pos;  // nothing to stand on there
  else p.z = gz + 0.5f;
  // AC gives the car its speed back after a reset near where it was: at 138 km/h it was in the mountain again a second
  // later (25 Dec). Held still for a moment, with the same message.
  stopUntil_ = now + kHillStop;
  cmdOut_.options |= 2u;
  if (!putAt(p, fwd, now)) { stopUntil_ = -1; return false; }
  sentOptions_ = cmdOut_.options;
  lastFall_ = last_.pos;  // in there again soon: back along the road (resetHere), not on top of the same spot
  lastFallAt_ = now;
  bumps_.reset();
  lastOnGround_.known = false;
  return true;
}

void Puppet::rewind(double now) {
  bumps_.reset();  // the car is put somewhere: no bump from that
  lastOnGround_.known = false;
  if (crumbs_.empty()) { say("Nothing to go back to yet (" + opt_.rewindKey + ")", now); return; }
  // the newest place at least kRewindSeconds old (else the oldest there is); the places after it are dropped, so
  // pressing again goes further back
  size_t k = 0;
  for (size_t i = crumbs_.size(); i-- > 0;)
    if (crumbs_[i].t <= now - kRewindSeconds) { k = i; break; }
  Crumb c = crumbs_[k];
  crumbs_.resize(k);
  if (putAt(c.pos, c.fwd, now)) {
    lastCrumb_ = now;  // no new place until you drive on
    char b[80];
    std::snprintf(b, sizeof b, "Back %.0f s (%s again: further)", now - c.t, opt_.rewindKey.c_str());
    say(b, now);
  }
}

bool Puppet::placeAt(Vec3 pos, float headingDeg, double now) {
  if (!linked()) return false;
  float h = headingDeg * 3.14159265f / 180.f;
  return putAt(pos, {-std::sin(h), std::cos(h), 0}, now);  // GTA forward = (-sin h, cos h)
}

bool Puppet::putAt(Vec3 pos, Vec3 dir, double now) {
  float gz = pos.z;
  if (!g_.groundZ({pos.x, pos.y, pos.z + 3.f}, gz) || gz < pos.z - 5.f) gz = pos.z - 0.5f;
  Vec3 fwd{dir.x, dir.y, 0};
  float len = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y);
  fwd = len > 1e-3f ? Vec3{fwd.x / len, fwd.y / len, 0} : Vec3{0, 1, 0};
  if (!sendTeleport(gtaToAc({pos.x, pos.y, gz + 1.f}), gtaToAc(fwd))) return false;
  lastReset_ = now;
  hitQuietUntil_ = now + 1.0;
  return true;
}

void Puppet::backToRoad(double now) {
  bumps_.reset();  // the car is put somewhere: no bump from that
  lastOnGround_.known = false;
  if (crumbs_.empty()) return;
  Crumb c = crumbs_.back();
  if (putAt(c.pos, c.fwd, now)) {
    lastCrumb_ = now;
    g_.logReset("Assetto Corsa moved the car by itself (to its start) just after trouble", c.pos);
    say("Put back on the road you drove (Assetto Corsa had sent the car to its start)", now);
  }
}

void Puppet::followTeleport(const LinkFrame& f, double now) {
  int v = followVeh_;
  if (!g_.exists(v) || g_.playerVehicle() != v || g_.playerDeadOrArrested()) {
    if (g_.exists(v)) g_.hold(v, false);
    followVeh_ = 0;
    veh_ = v;  // the link's own cleanup: AC car back to its weight and speed, our spawned car gone
    unlink("GTA link off: you left the car", now);
    return;
  }
  Vec3 p = g_.position(v);
  float gz = 0;
  // the ground where the trainer put the car: near its height first, from high up once it has had time to load
  bool near = g_.groundZ({p.x, p.y, p.z + 3.f}, gz) && gz > p.z - 10.f && gz <= p.z + 3.f;
  bool found = near || (now - followSince_ > 1.5 && g_.groundZ({p.x, p.y, 1500.f}, gz));
  bool giveUp = now - followSince_ > 6.0;
  if (!found && !giveUp) { g_.drawText(0.5f, 0.12f, "Loading the ground here..."); return; }
  if (!found) gz = p.z - 0.5f;
  followVeh_ = 0;
  g_.hold(v, false);
  if (cmd_ && f.connected && f.fresh) {
    requestTeleport(v, cmd_, now, gz);
  } else {  // AC isn't answering: you keep this car as an ordinary GTA car, the AC car gets its own weight back
    veh_ = v;
    adopted_ = true;
    unlink("Teleported - press " + opt_.linkKey + " to link again", now);
  }
}

void Puppet::requestTeleport(int veh, volatile LinkCommand* cmd, double now, float knownGround) {
  Vec3 p = g_.position(veh);
  float gz;
  float z = !std::isnan(knownGround) ? knownGround
            : g_.groundZ({p.x, p.y, p.z + 1.f}, gz) && gz <= p.z + 1.f && gz > p.z - 3.f ? gz : p.z - 0.5f;
  Vec3 acPos = gtaToAc({p.x, p.y, z + 1.f});  // drop it from 1 m above GTA's ground
  Vec3 f = g_.forward(veh);
  float len = std::sqrt(f.x * f.x + f.y * f.y);
  Vec3 level = len > 1e-3f ? Vec3{f.x / len, f.y / len, 0} : Vec3{0, 1, 0};  // wheels down
  Vec3 acFwd = gtaToAc(level);
  cmd_ = cmd;
  sendTeleport(acPos, acFwd);
  pendingVeh_ = veh;
  pendingSince_ = now;
  say("GTA link: moving the Assetto Corsa car to this car...", now);
}

void Puppet::finishTeleport(const LinkFrame& f, double now) {
  bool answered = f.connected && f.teleportAck == teleportId_;
  if (answered && f.teleportStatus < 0) {
    adopt(f, now, "Assetto Corsa can't move the car (CSP refused) - your car was brought to the AC car instead");
    return;
  }
  Vec3 target = g_.position(pendingVeh_);
  float dx = f.pose.pos.x - target.x, dy = f.pose.pos.y - target.y, dz = f.pose.pos.z - target.z;
  bool arrived = answered && f.teleportStatus > 0 && f.fresh && dx * dx + dy * dy + dz * dz < 3.f * 3.f;
  if (arrived) {
    adopt(f, now, "");
  } else if (now - pendingSince_ > 3.0) {
    adopt(f, now, answered ? "Assetto Corsa said it moved the car but it didn't move (CSP ignores teleports from apps?)"
                             " - your car was brought to the AC car instead"
                           : "Assetto Corsa didn't answer (is the GTA Link app up to date?) - your car was brought to"
                             " the AC car instead");
  }
}

void Puppet::adopt(const LinkFrame& f, double now, const std::string& why) {
  veh_ = pendingVeh_;
  pendingVeh_ = 0;
  adopted_ = !pendingSpawned_;  // a car we made for you goes again on unlink; your own stays
  pendingSpawned_ = false;
  g_.linkStep("the AC car is here: linking", adopted_);
  watchSteps(now);
  g_.prepare(veh_);
  damageOn_ = CarDamage::kOff;  // prepare() made it damage-proof
  gtaH_ = g_.originHeight(veh_);
  last_ = f.pose;
  haveLast_ = false;  // the car is about to jump to AC's position; don't mistake that for a trainer teleport
  lift_ = opt_.heightTrim;
  hitQuietUntil_ = now + 1.0;  // the car jumping to AC's position is not a hit
  aheadSince_ = -1;
  bumps_.reset();
  lastOnGround_.known = false;
  calPending_ = !calibrate(f, now);
  calUntil_ = now + kHeightSeconds;
  steadySince_ = -1;
  if (calPending_) say("GTA link on (" + opt_.linkKey + " to turn off) - measuring height...", now);
  if (!why.empty()) say(why + ". " + msg_, now);
}

CarMatch Puppet::lookalikeOf(const LinkFrame& f) const {
  CarInfo car{f.carName, f.carTitle, f.carBrand, f.carTags, f.carBhp, f.carKg, f.carYear};
  return matchCar(car, opt_.matchList);
}

static std::string acCarName(const LinkFrame& f) { return f.carTitle.empty() ? f.carName : f.carTitle; }

// " (this GTA car already looks most like your ...)" if it does: else Shift+F8 seems to do nothing
std::string Puppet::alreadyLookalike(const LinkFrame& f) {
  int in = g_.playerVehicle();
  if (!in || !f.connected || !g_.isModel(in, lookalikeOf(f).model)) return "";
  return " (this GTA car already looks most like your " + acCarName(f) + ")";
}

// the GTA car you're in, linked (the AC car is moved to it)
void Puppet::relink(const LinkFrame& f, int in, double now, volatile LinkCommand* cmd, bool lookalike) {
  CarMatch m = lookalikeOf(f);
  lookalike_ = lookalike && g_.isModel(in, m.model);  // only the look, as when it was spawned
  matchLine_ = lookalike_ ? "car: " + acCarName(f) + " -> " + m.model + " (" + m.why + ")" : "";
  bool missing = lookalike && !g_.hasModel(m.model);
  requestTeleport(in, cmd, now);
  if (missing) say("GTA link: No " + m.model + " in this GTA - keeping this car. " + msg_, now);
}

// Shift+F8 in a car (28 Dec: it linked that same car again, or only switched the link off: no difference to see). A car
// we made for you becomes the lookalike where it stands; one of your own stays and the lookalike comes next to it. With
// F6 "GTA car like the AC car" on, F8 does the same to a car we made. False: nothing to swap, the key does its usual.
bool Puppet::swapToLookalike(const LinkFrame& f, double now, volatile LinkCommand* cmd, bool shift) {
  int in = g_.playerVehicle();
  if (!in || !cmd || !f.connected || !f.fresh || pendingVeh_ || followVeh_ || outsideAt_ > 0) return false;
  if (g_.playerDeadOrArrested() || (linked() && in != veh_)) return false;
  bool ours = in == madeVeh_;
  if (!shift && !(opt_.matchCar && ours && !linked())) return false;
  CarMatch m = lookalikeOf(f);
  if (g_.isModel(in, m.model)) return false;
  if (!g_.hasModel(m.model)) {
    if (linked()) say("GTA link: No " + m.model + " in this GTA - keeping this car", now);
    return linked();
  }
  Vec3 at = g_.position(in), fwd = g_.forward(in);
  float len = std::hypot(fwd.x, fwd.y);
  if (len > 1e-3f) { fwd.x /= len; fwd.y /= len; } else { fwd = {0, 1, 0}; }
  float heading = std::atan2(-fwd.x, fwd.y) * 180.f / 3.14159265f;  // GTA forward = (-sin h, cos h)
  if (!ours) {  // next to it: the road's side first
    Vec3 road;
    float roadHeading = 0, side = 1;  // 1 = right (fwd.y, -fwd.x)
    if (g_.roadNear(at, kRoadNear, road, roadHeading) && (road.x - at.x) * fwd.y - (road.y - at.y) * fwd.x < 0) side = -1;
    Vec3 one{at.x + side * fwd.y * kBesideYou, at.y - side * fwd.x * kBesideYou, at.z};
    Vec3 other{at.x - side * fwd.y * kBesideYou, at.y + side * fwd.x * kBesideYou, at.z};
    if (g_.spotFree(one, kSpawnClear)) at = one;
    else if (g_.spotFree(other, kSpawnClear)) at = other;
    else {
      say("GTA link: no room next to your car for the " + m.model + " - drive on a bit and try again", now);
      return true;
    }
  }
  g_.linkStep("Shift+F8 in a car: spawning the lookalike", true);
  cmd_ = cmd;
  if (linked()) unlink("GTA link off", now);  // the AC car's own weight and speed back, the old car an ordinary one
  int v = g_.spawnVehicle(m.model, at, heading);
  if (!v) {
    say("GTA link: could not spawn " + m.model, now);
    return true;
  }
  g_.linkStep("spawned " + g_.modelName(v));
  g_.putPlayerIn(v);
  g_.linkStep("you in it");
  if (ours && g_.exists(in)) g_.deleteVehicle(in);  // (same frame as the new one came: they never push each other)
  madeVeh_ = v;
  lookalike_ = true;
  matchLine_ = "car: " + acCarName(f) + " -> " + m.model + " (" + m.why + ")";
  requestTeleport(v, cmd, now);
  pendingSpawned_ = true;
  return true;
}

void Puppet::link(const LinkFrame& f, double now, const std::string& shmStatus, bool lookalike) {
  if (!f.connected) {
    say("GTA link: can't see Assetto Corsa's GTA Link data - is the app running?" +
            (shmStatus.empty() ? std::string() : " (" + shmStatus + ")"), now);
    return;
  }
  if (!f.fresh) {
    say("GTA link: Assetto Corsa's data is not updating - is AC paused or asleep in the background?", now);
    return;
  }
  matchLine_.clear();
  lookalike_ = false;
  std::string note;
  // on foot away from the AC car (where you left the last one, say): the car comes on the road next to you and the
  // AC car is moved to it; you stay on foot (get in, or drive it from AC). Never inside a building (GTA crashed,
  // round 20): you're put out at the road's edge first and the car comes a moment later, you in it (round 23:
  // spawning it outside while you were still in Trevor's house crashed GTA too; 2 Dec: indoors you couldn't see
  // it), else at the AC car as before. Right by the AC car: at the AC car.
  Vec3 at = f.pose.pos, foot;
  float heading = f.headingDeg, footHeading = 0;
  bool here = false, inside = false;
  if (cmd_ && g_.playerOnFoot(foot, footHeading) &&
      std::hypot(foot.x - f.pose.pos.x, foot.y - f.pose.pos.y) > kSpawnHereMeters) {
    inside = g_.playerIndoors();
    Vec3 road;
    float roadHeading = 0;
    if (g_.roadNear(foot, inside ? kRoadNearIndoors : kRoadNear, road, roadHeading)) {
      float d = std::hypot(foot.x - road.x, foot.y - road.y);
      float k = d > 0.1f ? std::min(1.f, kRoadEdge / d) : 0.f;
      Vec3 edge{road.x + (foot.x - road.x) * k, road.y + (foot.y - road.y) * k, road.z};
      if (inside && !cameOut_) {
        g_.linkStep("F8 in a building: out to the road first", true);
        g_.movePlayer(edge, roadHeading);
        outsideAt_ = now + kOutsideWait;
        outsideLookalike_ = lookalike;
        say("GTA link: out to the road first...", now);
        return;
      }
      at = road;
      heading = roadHeading;
      here = true;
      // a car on that spot (traffic), or you (28 Dec: the car appeared around you; not when you're put in it): the
      // road's edge on your side, else beside you
      auto clear = [&](Vec3 p) {
        return g_.spotFree(p, kSpawnClear) &&
               (inside || cameOut_ || std::hypot(p.x - foot.x, p.y - foot.y) >= kSpawnClear);
      };
      if (!clear(at)) {
        float h = footHeading * 3.14159265f / 180.f;  // GTA: forward (-sin, cos), right (cos, sin)
        Vec3 right{foot.x + std::cos(h) * kBesideYou, foot.y + std::sin(h) * kBesideYou, foot.z};
        Vec3 left{foot.x - std::cos(h) * kBesideYou, foot.y - std::sin(h) * kBesideYou, foot.z};
        if (clear(edge)) at = edge;
        else if (!inside && clear(right)) at = right;
        else if (!inside && clear(left)) at = left;
      }
    } else if (!inside) {
      float h = footHeading * 3.14159265f / 180.f;  // GTA: forward (-sin, cos), right (cos, sin)
      at = {foot.x + std::cos(h) * kBesideYou, foot.y + std::sin(h) * kBesideYou, foot.z};
      heading = footHeading;
      here = true;
    }
  }
  int v = 0, inTheWay = 0;  // the car we made last time, still standing right where the new one comes: it goes
  if (madeVeh_ && g_.exists(madeVeh_)) {
    Vec3 old = g_.position(madeVeh_);
    if (std::hypot(old.x - at.x, old.y - at.y) < kSpawnClear && std::fabs(old.z - at.z) < kSpawnClear) inTheWay = madeVeh_;
  }
  g_.linkStep(std::string("F8: spawning ") + (lookalike ? "the lookalike" : model_) + (inside ? " (from a building)" : ""),
              !cameOut_);
  if (lookalike) {  // the GTA car that looks most like the AC car (car_match.hpp)
    CarMatch m = lookalikeOf(f);
    matchLine_ = "car: " + acCarName(f) + " -> " + m.model + " (" + m.why + ")";
    v = g_.spawnVehicle(m.model, at, heading);
    lookalike_ = v != 0;
    if (!v) {
      note = "No " + m.model + " in this GTA - your usual car instead. ";
      matchLine_ += ": not in this GTA, " + model_;
    }
  }
  if (!v) v = g_.spawnVehicle(model_, at, heading);
  if (!v && model_ != "sultan") {  // a name GTA doesn't know (typed in F6): a car anyway
    v = g_.spawnVehicle("sultan", at, heading);
    if (v) note += "No " + model_ + " in this GTA - a Sultan instead (settings menu, first line). ";
  }
  if (!v) {
    say("GTA link: could not spawn " + model_, now);
    return;
  }
  if (inTheWay && inTheWay != v) g_.deleteVehicle(inTheWay);
  madeVeh_ = v;
  g_.linkStep("spawned " + g_.modelName(v));
  if (here) {  // linked once the AC car is there (finishTeleport -> adopt)
    if (inside || cameOut_) {  // out of the building, into the car
      g_.putPlayerIn(v);
      g_.linkStep("you in it");
    }
    requestTeleport(v, cmd_, now);
    pendingSpawned_ = true;
    if (!note.empty()) say("GTA link: " + note + msg_, now);
    return;
  }
  g_.putPlayerIn(v);
  g_.linkStep("you in it");
  watchSteps(now);
  veh_ = v;
  damageOn_ = CarDamage::kOff;
  gtaH_ = g_.originHeight(veh_);
  last_ = f.pose;
  haveLast_ = true;
  lift_ = opt_.heightTrim;
  hitQuietUntil_ = now + 1.0;  // the car jumping to AC's position is not a hit
  aheadSince_ = -1;
  bumps_.reset();
  lastOnGround_.known = false;
  calPending_ = !calibrate(f, now);
  calUntil_ = now + kHeightSeconds;
  steadySince_ = -1;
  if (calPending_) say("GTA link on (" + opt_.linkKey + " to turn off) - measuring height...", now);
  if (!note.empty()) say("GTA link: " + note + msg_, now);
}

// the first 5 s after linking: each part of the frame into the link steps file the first time it runs, and a few
// frame counts (round 24: the Omnis crashed GTA right after "steering known for this car")
void Puppet::watchSteps(double now) {
  stepsFineAt_ = now + 5.0;
  stagesNoted_.clear();
  linkedFrames_ = 0;
}

void Puppet::stage(const char* s) {
  g_.setStage(s);
  if (stepsFineAt_ <= 0 || std::find(stagesNoted_.begin(), stagesNoted_.end(), s) != stagesNoted_.end()) return;
  stagesNoted_.push_back(s);
  g_.linkStep(std::string("first: ") + s);
}

bool Puppet::offMap(Vec3 p) {
  // Ground right under the car (bridges, overpasses, trees above don't matter)? Then it's fine.
  float gz;
  onGround_ = intoGround_ = intoHill_ = false;
  if (g_.groundZ({p.x, p.y, p.z + 1.f}, gz) && gz <= p.z + 1.f && gz > p.z - 3.f) {
    onGround_ = gz <= p.z;  // the car's middle above it (not sinking in)
    intoGround_ = gz > p.z + kIntoGround;
    intoDepth_ = gz - p.z;
    return false;
  }
  // Nothing at all under the car and the ground over it rose steeply from where it just was: it drove into a
  // mountainside (a hole in the road drops the car instead; a tunnel or a bridge has a road under it)
  float under;
  bool below = g_.groundZ({p.x, p.y, p.z + 1.f}, under) && under <= p.z + 1.f;
  if (!below && lastOnGround_.known && g_.groundZ({p.x, p.y, p.z + 300.f}, gz) && gz > p.z + kIntoGround) {
    float rose = gz - lastOnGround_.pos.z, fell = lastOnGround_.pos.z - p.z;
    intoHill_ = rose > kHillRise && rose > 2 * fell;
  }
  // Otherwise: is GTA's ground well above us, i.e. did we fall through?
  return g_.groundZ({p.x, p.y, p.z + 50.f}, gz) && isOffSurface(p.z, gz);
}

// how high the AC car's own position is above the road; false = not known here
bool Puppet::acHeight(const LinkFrame& f, float& acH) {
  acH = f.rideHeight;
  if (acH > 0.05f) return true;
  // AC didn't say: the car is standing on the road, so measure AC's position against GTA's ground.
  float gz;
  Vec3 p = f.pose.pos;
  if (!g_.groundZ({p.x, p.y, p.z + 1.5f}, gz) || p.z - gz <= -0.2f || p.z - gz >= 1.5f) return false;
  acH = p.z - gz;
  return true;
}

// The first height is taken as AC puts its car down, so the GTA car is right at once on a flat road. On a slope the AC
// car still drops and tilts then (28 Dec: 0.42 instead of 0.00, the GTA car pushed into the road): once the height has
// stayed the same for a moment, that one counts.
void Puppet::settleHeight(const LinkFrame& f, double now) {
  float acH;
  if (!acHeight(f, acH)) { steadySince_ = -1; return; }
  if (steadySince_ < 0 || std::fabs(acH - steadyH_) > kHeightSteady) {
    steadySince_ = now;
    steadyH_ = acH;
    return;
  }
  if (now - steadySince_ < kHeightSteadySeconds) return;
  calUntil_ = now;  // settled: this is it until the next link
  if (std::fabs(acH - acH_) <= kHeightSteady) return;
  std::string shown = msg_;
  double until = msgUntil_;
  size_t at = shown.find(heightMsg_);
  calibrate(f, now);
  if (at != std::string::npos) {
    say(shown.substr(0, at) + msg_, now);  // ("No ... in this GTA" and the like stays)
  } else {  // something else on the screen by now: that stays
    msg_ = shown;
    msgUntil_ = until;
  }
}

bool Puppet::calibrate(const LinkFrame& f, double now) {
  float acH;
  if (!acHeight(f, acH)) return false;
  acH_ = acH;
  lift_ = (gtaH_ > 0 ? gtaH_ - acH : 0.f) + opt_.heightTrim;
  char m[256];
  std::snprintf(m, sizeof m, "GTA link on (%s to turn off) - height AC %.2f m, GTA %.2f m, lift %+.2f m  [GTA %s, link v%u, built %s %s]",
                opt_.linkKey.c_str(), acH, gtaH_, lift_, opt_.gameVersion.empty() ? "?" : opt_.gameVersion.c_str(),
                LINK_VERSION, __DATE__, __TIME__);
  heightMsg_ = m;
  say(m, now);
  return true;
}

void Puppet::unlink(const std::string& why, double now) {
  lookalike_ = false;  // the next car (yours, or one you're sitting in) is a real one again
  matchLine_.clear();
  if (fxOn_) { g_.speedEffects({}); fxOn_ = false; }  // no shake left behind
  if (std::fabs(sentMass_ - 1.f) > 0.01f) requestMass(1.f);  // the AC car back to its own weight
  if (sentCap_ > 0 && cmd_) {  // and without a top speed limit
    cmdOut_.speedCapKmh = 0;
    writeCommand();
    sentCap_ = 0;
  }
  if (veh_ && g_.exists(veh_)) {
    if (adopted_) g_.release(veh_);  // your own car stays
    else g_.leaveCar(veh_);          // so does one we spawned (round 20), as an ordinary GTA car
  }
  adopted_ = false;
  veh_ = 0;
  damageOn_ = CarDamage::kOff;  // the next car starts as prepare() made it
  dashOk_ = false;
  steerSeen_ = NAN;
  acLockRad_ = 0;  // the next AC car may steer differently
  ms_.stop();
  msVehicle_ = 0;
  acRad_ = NAN;
  steerRate_ = 0;
  haveLast_ = false;
  haveAcPrev_ = false;
  roofSince_ = -1;
  troubleAt_ = -100;
  say(why, now);
}

bool Puppet::takeCarHit(int& car, float& speedMs) {
  if (!carHit_) return false;
  car = carHit_;
  speedMs = carHitSpeed_;
  carHit_ = 0;
  return true;
}

bool Puppet::wheelSlotFound(int& listOffset, int& slot, std::string& model, std::string& modelResult) {
  if (!ms_.slotChanged() || !ms_.found()) return false;
  listOffset = g_.wheelListOffset(veh_, ms_.slot().list);
  slot = ms_.slot().slot;
  model = g_.modelName(veh_);
  WheelSlot s = ms_.slot();
  s.share = (s.share < 0 ? -1.f : 1.f) * ms_.share();
  modelResult = slotToText(s);
  if (!model.empty()) opt_.steerByModel[model] = modelResult;  // also for linking it again this session
  return listOffset != 0;
}
