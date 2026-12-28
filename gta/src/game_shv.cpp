#include "game_shv.hpp"
#include "hud_shv.hpp"
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <ctime>
#include "natives_min.hpp"
#include "crash_note.hpp"

bool ShvGame::playerDeadOrArrested() {
  return nat::isEntityDead(nat::playerPedId()) || nat::isPlayerBeingArrested(nat::playerId());
}

int ShvGame::playerVehicle() { return nat::getVehiclePedIsIn(nat::playerPedId()); }

bool ShvGame::playerIndoors() { return nat::getInteriorFromEntity(nat::playerPedId()) != 0; }

bool ShvGame::roadNear(Vec3 n, float maxDist, Vec3& at, float& headingDeg) {
  Vector3 v{};
  float h = 0;
  if (!nat::getClosestVehicleNodeWithHeading(n.x, n.y, n.z, &v, &h)) return false;
  if (std::hypot(v.x - n.x, v.y - n.y) > maxDist) return false;
  at = {v.x, v.y, v.z};
  headingDeg = h;
  return true;
}

bool ShvGame::spotFree(Vec3 a, float r) { return !nat::isAnyVehicleNearPoint(a.x, a.y, a.z, r); }

void ShvGame::leaveCar(int v) {
  release(v);
  Vehicle h = v;
  nat::setVehicleAsNoLongerNeeded(&h);  // an ordinary car now: GTA tidies it away once you're far from it
}

bool ShvGame::playerOnFoot(Vec3& pos, float& headingDeg) {
  Ped me = nat::playerPedId();
  if (!nat::doesEntityExist(me) || nat::isPedInAnyVehicle(me)) return false;
  Vector3 c = nat::getEntityCoords(me);
  pos = {c.x, c.y, c.z};
  headingDeg = nat::getEntityHeading(me);
  return true;
}

int ShvGame::spawnVehicle(const std::string& model, Vec3 p, float heading) {
  Hash h = nat::getHashKey(model.c_str());
  if (!nat::isModelInCdimage(h) || !nat::isModelAVehicle(h)) return 0;
  nat::requestModel(h);
  for (int i = 0; i < 300 && !nat::hasModelLoaded(h); i++) scriptWait(0);  // up to ~5 s
  if (!nat::hasModelLoaded(h)) return 0;
  Vehicle v = nat::createVehicle(h, p.x, p.y, p.z, heading);
  nat::setModelAsNoLongerNeeded(h);
  if (!v) return 0;
  nat::setEntityAsMissionEntity(v);
  nat::setVehicleOnGroundProperly(v);
  prepare(v);
  return v;
}

void ShvGame::putPlayerIn(int v) { nat::setPedIntoVehicle(nat::playerPedId(), v); }
bool ShvGame::exists(int v) { return nat::doesEntityExist(v); }

void ShvGame::deleteVehicle(int v) {
  mem_.restoreSteerLock();  // the lock is the model's (shared with traffic): back to its own
  if (v == audioSet_) audioSet_ = 0;  // (GTA hands its number out again)
  Vehicle h = v;
  nat::setEntityAsMissionEntity(h);
  nat::deleteVehicle(&h);
}

Vec3 ShvGame::position(int v) {
  Vector3 c = nat::getEntityCoords(v);
  return {c.x, c.y, c.z};
}

void ShvGame::setPose(int v, const Pose& p) {
  acSpeed_ = std::sqrt(p.vel.x * p.vel.x + p.vel.y * p.vel.y);
  if (opt_.frozen) {
    nat::setEntityCoordsNoOffset(v, p.pos.x, p.pos.y, p.pos.z);
    nat::setEntityQuaternion(v, p.rot.x, p.rot.y, p.rot.z, p.rot.w);
  } else {
    // Drive it there instead of teleporting, so GTA's wheels roll and its suspension works.
    Vector3 c = nat::getEntityCoords(v);
    float ex = p.pos.x - c.x, ey = p.pos.y - c.y, ez = p.pos.z - c.z;
    // Touching something (barrier, pot, wall) and pushed away from where AC has the car: GTA's physics and AC's
    // disagree, and following by velocity makes the car shake against it. Hold it frozen in AC's place instead.
    // the hit flags describe this frame only if takeHit ran just before (not while waiting for AC)
    bool noHold = hitChecked_ && (dynamicHit_ || breakable_);
    bool touchedCar = hitChecked_ && dynamicHit_;
    hitChecked_ = false;
    if (calm_) {  // still a bit behind after rubbing along a car: that isn't being pushed away by a wall
      float sp = std::hypot(p.vel.x, p.vel.y), lag = sp > 0.5f ? (ex * p.vel.x + ey * p.vel.y) / sp : 0.f;
      if (lag > 0) { ex -= lag * p.vel.x / sp; ey -= lag * p.vel.y / sp; }
    }
    if (!noHold && nat::hasEntityCollidedWithAnything(v) && ex * ex + ey * ey + ez * ez > 0.3f * 0.3f)
      blockedFrames_ = 30;
    if (blockedFrames_ > 0) {
      blockedFrames_--;
      if (!heldFrozen_) { nat::freezeEntityPosition(v, TRUE); heldFrozen_ = true; }
      nat::setEntityCoordsNoOffset(v, p.pos.x, p.pos.y, p.pos.z);
      nat::setEntityQuaternion(v, p.rot.x, p.rot.y, p.rot.z, p.rot.w);
      haveCmd_ = false;  // frozen: GTA's velocity says nothing about hits
      return;
    }
    if (heldFrozen_) { nat::freezeEntityPosition(v, FALSE); heldFrozen_ = false; }
    Follow f = followVelocity(p.pos, {c.x, c.y, c.z}, p.vel, 10.f, 2.f);
    if (touchedCar) { calm_ = true; scraped_ = scrapeNow_; }
    if (calm_ && !f.snap) {  // free again after rubbing along a car: no sprint to make up the distance
      Vector3 is = nat::getEntityVelocity(v);
      Vec3 taken = haveCmd_ ? Vec3{cmdVel_.x - is.x, cmdVel_.y - is.y, 0} : Vec3{0, 0, 0};
      f.vel = calmCatchUp(f.vel, p.vel, taken, calm_, scraped_);
    }
    if (f.snap) nat::setEntityCoordsNoOffset(v, p.pos.x, p.pos.y, p.pos.z);
    nat::setEntityQuaternion(v, p.rot.x, p.rot.y, p.rot.z, p.rot.w);
    // Forward speed first: this native also spins the wheels; then the exact velocity on top.
    Vec3 fwd = rotate(p.rot, {0, 1, 0});
    nat::setVehicleForwardSpeed(v, p.vel.x * fwd.x + p.vel.y * fwd.y + p.vel.z * fwd.z);
    nat::setEntityVelocity(v, f.vel.x, f.vel.y, f.vel.z);
    cmdVel_ = f.vel;
    haveCmd_ = true;
    nat::setEntityAngularVelocity(v, p.angVel.x, p.angVel.y, p.angVel.z);
    // standing (nearly) still GTA lets the car's physics sleep, and its wheels stop following the steering
    if (acSpeed_ < 1.f) nat::activatePhysics(v);
  }
  if (damage_ == CarDamage::kOff && ++repairCountdown_ >= 60 && keepTyres_ == 0) {  // undo anything that slipped through, about once a second
    repairCountdown_ = 0;
    nat::setVehicleFixed(v);
  }
  if (damage_ == CarDamage::kLooks) {
    // dents only: the engine and the tank stay like new (no smoke, no fire, no wreck); the dents stay
    if (nat::getVehicleEngineHealth(v) < 900.f) nat::setVehicleEngineHealth(v, 1000.f);
    if (nat::getVehiclePetrolTankHealth(v) < 900.f) nat::setVehiclePetrolTankHealth(v, 1000.f);
  }
}

void ShvGame::disableVehicleControls() {
  // accelerate, brake, steer, handbrake, left/right-only, up/down; exiting the car stays allowed (unlinks)
  // Steering (59, 63, 64) and pedals (71, 72) stay enabled: setSteer/setPedals feed AC's inputs in as player
  // input so GTA animates steering, revs and brake lights. Handbrake, flying and exit-related moves stay off.
  for (int c : {60, 61, 62, 76, 87, 88, 89, 90}) nat::disableControlAction(0, c);
}

bool ShvGame::groundZ(Vec3 a, float& z) { return nat::getGroundZFor3dCoord(a.x, a.y, a.z, &z); }

void ShvGame::drawText(float x, float y, const std::string& text) {
  nat::setTextFont(4);
  nat::setTextScale(0.0f, 0.45f);
  nat::setTextColour(255, 255, 255, 255);
  nat::setTextOutline();
  nat::setTextCentre(TRUE);
  // One text piece holds at most 99 characters: longer text goes in as several pieces of a label with room for them
  // (never cutting a ~n~ style code in half).
  if (text.size() <= 99) {
    nat::beginTextCommandDisplayText("STRING");
    nat::addTextComponentSubstringPlayerName(text.c_str());
  } else {
    nat::beginTextCommandDisplayText("CELL_EMAIL_BCON");
    size_t at = 0;
    for (int piece = 0; piece < 10 && at < text.size(); piece++) {
      size_t n = std::min<size_t>(90, text.size() - at);
      if (at + n < text.size()) {
        size_t tildes = 0;
        for (size_t i = at; i < at + n; i++) tildes += text[i] == '~';
        while (n > 1 && tildes % 2) tildes -= text[at + --n] == '~';  // inside a ~...~ code: cut before it
      }
      nat::addTextComponentSubstringPlayerName(text.substr(at, n).c_str());
      at += n;
    }
  }
  nat::endTextCommandDisplayText(x, y);
}

void ShvGame::drawLabel(float x, float y, const std::string& text) {
  hudText(x, y, text, 0.45f, 15, 95, 170);  // on a box like a menu row (only the small speed/gear line, round 21)
}

bool ShvGame::linkKeyPressed() {
  bool down = (GetAsyncKeyState(opt_.keyLink) & 0x8000) != 0;
  bool pressed = down && !keyWasDown_;
  keyWasDown_ = down;
  bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
  if (keysPaused) pressed = false;
  matchPressed_ = pressed && shift;  // Shift+F8: the lookalike (linkMatchKeyPressed)
  return pressed && !shift;
}

float ShvGame::originHeight(int v) {
  // The bottom of the model's bounding box is the bottom of the tyres; doesn't depend on the ground being loaded.
  Vector3 mn{}, mx{};
  nat::getModelDimensions(nat::getEntityModel(v), &mn, &mx);
  if (mn.z < -0.05f) return -mn.z;
  return nat::getEntityHeightAboveGround(v);
}

void ShvGame::setSteer(int v, float bias, bool asInput, bool useBias) {
  nat::setVehicleSteerBias(v, useBias ? bias : 0.f);
  if (asInput) nat::setControlValueNextFrame(0, 59, steerInputValue(bias));  // VehicleMoveLeftRight
}

void ShvGame::setPedals(int v, float gas, float brake) {
  nat::setControlValueNextFrame(0, 71, std::fmax(0.f, std::fmin(1.f, gas)));    // VehicleAccelerate
  nat::setControlValueNextFrame(0, 72, std::fmax(0.f, std::fmin(1.f, brake)));  // VehicleBrake
  // GTA only lights them for its own braking (we set the car's speed ourselves): switch them directly
  nat::setVehicleBrakeLights(v, brake > 0.05f ? TRUE : FALSE);
}

Quat ShvGame::rotation(int v) {
  float x = 0, y = 0, z = 0, w = 1;
  nat::getEntityQuaternion(v, &x, &y, &z, &w);
  return {x, y, z, w};
}

void ShvGame::prepare(int v) {
  nat::setEntityAsMissionEntity(v);
  if (opt_.engineAudio == "off") {
    nat::setVehicleEngineOn(v, FALSE);  // AC plays the engine sound
  } else {
    // an electric car's sound: near silent. Once per car (a car spawned for you is prepared again when the AC car
    // arrives: round 24, the Omnis crashed GTA right after that - its sound switched twice within a moment?)
    if (v != audioSet_) nat::forceUseAudioGameObject(v, opt_.engineAudio.c_str());
    audioSet_ = v;
    nat::setVehicleEngineOn(v, TRUE);  // engine running: dashboard and speedometer work
  }
  nat::setVehicleTyresCanBurst(v, opt_.tyresBurst ? TRUE : FALSE);
  nat::setVehicleWheelsCanBreak(v, FALSE);  // AC drives it: wheels can't come off (a car without them can't follow)
  setCarDamage(v, CarDamage::kOff);         // damage-proof; the puppet turns GTA's dents on next (F6)
  if (opt_.frozen) nat::freezeEntityPosition(v, TRUE);
}

void ShvGame::release(int v) {
  // Give your car back as a normal GTA car (its engine sound stays the electric one until it's respawned).
  mem_.restoreSteerLock();
  if (v == audioSet_) audioSet_ = 0;  // linked again later: its sound set again
  damage_ = CarDamage::kOff;
  nat::freezeEntityPosition(v, FALSE);
  heldFrozen_ = false;
  blockedFrames_ = 0;
  keepTyres_ = 0;
  haveCmd_ = calm_ = false;
  nat::setEntityInvincible(v, FALSE);
  nat::setEntityCanBeDamaged(v, TRUE);
  nat::setVehicleCanBeVisiblyDamaged(v, TRUE);
  nat::setVehicleCanBreak(v, TRUE);
  nat::setVehicleTyresCanBurst(v, TRUE);
  nat::setVehicleWheelsCanBreak(v, TRUE);
  nat::setVehicleStrong(v, FALSE);
  nat::setEntityProofsAll(v, FALSE);  // bullets, fire, explosions, collisions hurt it again
  nat::setDisableVehiclePetrolTankDamage(v, FALSE);
  nat::setVehicleEngineCanDegrade(v, TRUE);
  nat::setVehicleEngineOn(v, TRUE);
}

void ShvGame::damageEngine(int v, float amount) {
  if (!nat::doesEntityExist(v) || damage_ != CarDamage::kFull) return;
  nat::setVehicleEngineHealth(v, nat::getVehicleEngineHealth(v) - amount);  // below 0 GTA sets it on fire
}

void ShvGame::setCarDamage(int v, CarDamage level) {
  damage_ = level;  // kOff: repaired about once a second; kLooks: engine and tank kept like new (setPose)
  if (!nat::doesEntityExist(v)) return;
  BOOL hurt = level != CarDamage::kOff ? TRUE : FALSE, safe = hurt ? FALSE : TRUE;
  BOOL full = level == CarDamage::kFull ? TRUE : FALSE, notFull = full ? FALSE : TRUE;
  nat::setEntityInvincible(v, safe);
  nat::setEntityCanBeDamaged(v, hurt);
  // the looks: bullets, crashes and punches leave their marks; fire and explosions can't hurt it (only a
  // 5-star chase can wreck you)
  nat::setEntityProofs(v, safe, notFull, notFull, safe, safe, notFull, notFull, notFull);
  nat::setVehicleCanBeVisiblyDamaged(v, hurt);
  nat::setVehicleCanBreak(v, hurt);  // bumpers, doors and the bonnet can come off (the wheels never do)
  nat::setVehicleStrong(v, safe);
  nat::setDisableVehiclePetrolTankDamage(v, notFull);
  nat::setVehicleEngineCanDegrade(v, full);
}

bool ShvGame::diagKeyPressed() {
  bool down = (GetAsyncKeyState(opt_.keyDiag) & 0x8000) != 0;
  bool pressed = down && !diagWasDown_;
  diagWasDown_ = down;
  return pressed && !keysPaused;
}

std::string ShvGame::diagnostics(int v) {
  char b[200];
  static const char* kDamage[] = {"off", "dents", "full"};
  std::snprintf(b, sizeof b, "GTA speed %.0f km/h  engine %s  |  frozen %d  engine_audio %s  damage %s",
                nat::getEntitySpeed(v) * 3.6f, nat::getIsVehicleEngineRunning(v) ? "running" : "OFF", opt_.frozen ? 1 : 0,
                opt_.engineAudio.c_str(), kDamage[static_cast<int>(damage_)]);
  std::string path = opt_.iniPath;  // GTA's text drops everything after a backslash: show / instead
  for (char& c : path) if (c == '\\') c = '/';
  if (path.size() > 60) path = "..." + path.substr(path.size() - 57);  // GTA text pieces are limited in length
  return std::string(b) + "~n~settings from: " + path + (opt_.iniFound ? "  (found)" : "  (FILE NOT FOUND - using defaults)") +
         "~n~" + mem_.status() + (contact_.empty() ? "" : "~n~" + contact_);
}

void ShvGame::logReset(const std::string& why, Vec3 p) {
  if (resetsFile.empty()) return;
  if (FILE* f = std::fopen(resetsFile.c_str(), "a")) {
    std::time_t t = std::time(nullptr);
    char when[32];
    std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    std::fprintf(f, "%s  at %.1f, %.1f, %.1f  %s\n", when, p.x, p.y, p.z, why.c_str());
    std::fclose(f);
  }
}

void ShvGame::logHit(const std::string& line) {
  if (hitsFile.empty()) return;
  if (FILE* f = std::fopen(hitsFile.c_str(), "a")) {
    std::fseek(f, 0, SEEK_END);
    if (std::ftell(f) < 512 * 1024) {  // never grows without end
      std::time_t t = std::time(nullptr);
      char when[32];
      std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", std::localtime(&t));
      std::fprintf(f, "%s  %s\n", when, line.c_str());
    }
    std::fclose(f);
  }
}

void ShvGame::logBump(const std::string& line) {
  if (bumpsFile.empty()) return;
  const char* mode = "a";
  if (!bumpsStarted_) {  // the first bump this session: a heading line; a file grown past 1 MB starts over
    if (FILE* f = std::fopen(bumpsFile.c_str(), "rb")) {
      std::fseek(f, 0, SEEK_END);
      if (std::ftell(f) > 1024 * 1024) mode = "w";
      std::fclose(f);
    }
  }
  if (FILE* f = std::fopen(bumpsFile.c_str(), mode)) {
    std::time_t t = std::time(nullptr);
    char when[32];
    std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    if (!bumpsStarted_) std::fprintf(f, "--- %s  GTA started: bumps the car met (its middle; GTA heading 0 = north) ---\n", when);
    bumpsStarted_ = true;
    std::fprintf(f, "%s  %s\n", when, line.c_str());
    std::fclose(f);
  }
}

void ShvGame::linkStep(const std::string& what, bool first) {
  if (stepsFile.empty()) return;
  if (FILE* f = std::fopen(stepsFile.c_str(), first ? "w" : "a")) {  // closed each time: there if GTA crashes next
    std::time_t t = std::time(nullptr);
    char when[32];
    std::strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    std::fprintf(f, "%s  %s\n", when, what.c_str());
    std::fclose(f);
  }
}

void ShvGame::setStage(const char* stage) { setCrashStage(stage); }

void ShvGame::movePlayer(Vec3 p, float heading) {
  Ped me = nat::playerPedId();
  nat::setEntityCoords(me, p.x, p.y, p.z + 1.f);  // a ped's position is about a metre above its feet
  nat::setEntityHeading(me, heading);
}

void ShvGame::logHole(Vec3 p) {
  if (holesFile.empty()) return;
  if (FILE* f = std::fopen(holesFile.c_str(), "a")) {
    std::fprintf(f, "%.1f,%.1f,%.1f\n", p.x, p.y, p.z);
    std::fclose(f);
  }
}

// GTA tyre indices (car): 0 front left, 1 front right, 4 rear left, 5 rear right; AC bits 1, 2, 4, 8.
static const int kGtaTyre[4] = {0, 1, 4, 5};

VehicleKind ShvGame::kind(int v) {
  int c = nat::getVehicleClass(v);
  return vehicleKind(c, mem_.handlingMass(v), nat::getVehicleEstimatedMaxSpeed(v) * 3.6f);
}

float ShvGame::massFactor(int v) { return kind(v).massFactor; }

float ShvGame::speedCapKmh(int v) { return kind(v).capKmh; }

void ShvGame::pushOther(int car, Vec3 dv, float spin) {
  if (!nat::doesEntityExist(car)) return;
  Vector3 v = nat::getEntityVelocity(car);
  nat::setEntityVelocity(car, v.x + dv.x, v.y + dv.y, v.z + dv.z);
  Vector3 w = nat::getEntityRotationVelocity(car);
  nat::setEntityAngularVelocity(car, w.x, w.y, w.z + spin);
}

void ShvGame::hold(int v, bool on) {
  nat::freezeEntityPosition(v, on ? TRUE : FALSE);
  heldFrozen_ = false;  // the hit/barrier hold starts afresh
}

uint32_t ShvGame::burstTyres(int v) {
  uint32_t m = 0;
  for (int i = 0; i < 4; i++)
    if (nat::isVehicleTyreBurst(v, kGtaTyre[i], FALSE)) m |= 1u << i;
  return m;
}

void ShvGame::syncTyres(int v, uint32_t keep) {
  keepTyres_ = keep;
  for (int i = 0; i < 4; i++)
    if (!(keep & (1u << i)) && nat::isVehicleTyreBurst(v, kGtaTyre[i], FALSE)) nat::setVehicleTyreFixed(v, kGtaTyre[i]);
}

// a police car (nearly) stopped, holding you in a box-in or a roadblock, counts this much heavier: braking hard
// (round 23: 3 was impossible to push, 1 too easy)
constexpr float kHoldingPoliceWeight = 1.7f;

bool ShvGame::takeHit(int v, Hit& out) {
  dynamicHit_ = scrapeNow_ = false;
  breakable_ = false;
  hitChecked_ = true;
  hitFrame_++;
  // the cars around you and their velocities, every frame: a crash's other car as it was the frame before
  // (round 22: by the frame GTA reports the touch, its physics has already slowed it - a bus coming at you had
  // nearly stopped)
  lastVel_.swap(nowVel_);
  nowVel_.clear();
  {
    int arr[2 + 2 * 16] = {16};
    int n = std::min(16, std::max(0, nat::getPedNearbyVehicles(nat::playerPedId(), arr)));
    for (int i = 0; i < n; i++) {
      int car = arr[2 + 2 * i];
      if (!car || car == v || !nat::doesEntityExist(car)) continue;
      Vector3 cv = nat::getEntityVelocity(car);
      nowVel_.push_back({car, {cv.x, cv.y, cv.z}});
    }
  }
  if (opt_.frozen || !nat::hasEntityCollidedWithAnything(v)) { breakableEnt_ = 0; return false; }
  // What did we touch? GTA's "last entity hit" first; if that isn't a car or person, a car touching us.
  Entity other = nat::getLastEntityHitByEntity(v);
  bool exists = other && other != v && nat::doesEntityExist(other);
  bool dynamic = exists && (nat::isEntityAVehicle(other) || nat::isEntityAPed(other));
  // objects GTA lets you knock over (fences, gates, the airport's stair trucks) aren't solid in AC: if it gave way
  // (moving now, or broken), it's a hit too. Fixed objects and heavy ones that barely budged stay walls in AC.
  bool object = false;
  if (!dynamic && exists && nat::isEntityAnObject(other) && !nat::isEntityStatic(other)) {
    // light movable things (gates, fences, panels): don't hold the car frozen against them - a frozen car slides
    // through without GTA's physics ever pushing them, so they don't break. Bulky ones (barriers) keep the hold.
    Vector3 mn{}, mx{};
    nat::getModelDimensions(nat::getEntityModel(other), &mn, &mx);
    float thin = std::fmin(std::fabs(mx.x - mn.x), std::fabs(mx.y - mn.y));
    float weight = std::fabs((mx.x - mn.x) * (mx.y - mn.y) * (mx.z - mn.z)) * 60.f;  // as for its hit below
    Vector3 ov = nat::getEntityVelocity(other);
    bool moving = ov.x * ov.x + ov.y * ov.y + ov.z * ov.z > 0.8f * 0.8f || nat::hasObjectBeenBroken(other);
    if (other != breakableEnt_) { breakableEnt_ = other; breakableFrom_ = hitFrame_; }
    int frames = hitFrame_ - breakableFrom_;
    // fences with posts or frames are deeper than 0.3 m but still light. Something that doesn't give way within
    // ~0.25 s of pushing is heavy (a barrier panel solid in AC) and gets the hold again; and never more than ~1 s,
    // so a wall touched at the same time can't make the car shake for long.
    // only while AC's car is driving into it: standing against a tree or a barrier (solid in AC) keeps the hold
    bool pushing = acSpeed_ > 2.f;
    // really light ones (a fence panel lying in front of you) are never held against: you push them along
    breakable_ = pushing && (weight < 120.f || ((thin < 0.3f || weight < 300.f) && (moving ? frames < 60 : frames < 15)));
    char b[120];
    std::snprintf(b, sizeof b, "touching: object %.2f m thin, ~%.0f kg, %s, AC %.0f km/h -> %s", thin, weight,
                  moving ? "moving" : "still", acSpeed_ * 3.6f, breakable_ ? "let GTA push it" : "hold");
    contact_ = b;
    if (breakable_) blockedFrames_ = 0;  // end a hold that started against something else, or the car slides through
    object = moving;
    dynamic = object;
  } else {
    breakableEnt_ = 0;
  }
  if (!haveCmd_) return false;  // frozen last frame: GTA's velocity says nothing about hits
  if (!dynamic) {
    Vector3 c = nat::getEntityCoords(v);
    Vehicle closest = nat::getClosestVehicle(c.x, c.y, c.z, 8.f, 0, 70);
    other = closest;
    dynamic = closest && closest != v && nat::isEntityTouchingEntity(v, closest);
  }
  if (!dynamic) return false;
  dynamicHit_ = true;
  Vector3 va = nat::getEntityVelocity(v), vo = nat::getEntityVelocity(other);
  Vector3 c = nat::getEntityCoords(v), o = nat::getEntityCoords(other);
  out.vCommanded = cmdVel_;
  out.vAfter = {va.x, va.y, va.z};
  out.vOther = {vo.x, vo.y, vo.z};
  // where on our body: the edge of our car's box towards the other car (an off-centre hit spins the car)
  Vector3 mn{}, mx{};
  nat::getModelDimensions(nat::getEntityModel(v), &mn, &mx);
  float qx = 0, qy = 0, qz = 0, qw = 1;
  nat::getEntityQuaternion(v, &qx, &qy, &qz, &qw);
  Vec3 half{(mx.x - mn.x) / 2, (mx.y - mn.y) / 2, (mx.z - mn.z) / 2};
  if (half.x < 0.3f || half.y < 0.8f) half = {0.9f, 2.2f, 0.7f};
  out.centre = {c.x, c.y, c.z};
  out.point = contactOnBox(out.centre, {qx, qy, qz, qw}, half, {o.x, o.y, o.z});
  out.away = {c.x - o.x, c.y - o.y, c.z - o.z};
  // A car's tyres and brakes resist being shoved, so in a short hit it acts heavier than it is.
  if (object) {  // weight from its size: a fence panel ~30 kg, a gate ~70 kg, the stair trucks up to 2.5 t
    Vector3 mn{}, mx{};
    nat::getModelDimensions(nat::getEntityModel(other), &mn, &mx);
    float vol = std::fabs((mx.x - mn.x) * (mx.y - mn.y) * (mx.z - mn.z));
    out.otherMass = std::fmin(2500.f, std::fmax(30.f, vol * 60.f));
  } else {
    out.otherMass = nat::isEntityAPed(other) ? 120.f : kind(other).hitMass;
    // a police car (nearly) stopped, holding you in a box-in or a roadblock: braking hard (kHoldingPoliceWeight;
    // round 22: you could just push them away)
    if (nat::isEntityAVehicle(other) && nat::getVehicleClass(other) == 18 && nat::getEntitySpeed(other) < 2.f)
      out.otherMass *= kHoldingPoliceWeight;
  }
  out.ownMass = kind(v).hitMass;
  out.other = !object && nat::isEntityAVehicle(other) ? other : 0;  // objects: GTA's own physics throws them
  out.otherCentre = {o.x, o.y, o.z};
  out.otherBefore = false;
  for (auto& [car, vel] : lastVel_)
    if (car == out.other && out.other) { out.vOtherBefore = vel; out.otherBefore = true; }
  out.body = out.square = {0, 0, 0};
  if (out.other) {  // both cars' boxes, for the direction their bodies can push each other
    Vector3 omn{}, omx{};
    nat::getModelDimensions(nat::getEntityModel(other), &omn, &omx);
    float ox = 0, oy = 0, oz = 0, ow = 1;
    nat::getEntityQuaternion(other, &ox, &oy, &oz, &ow);
    Vec3 ohalf{(omx.x - omn.x) / 2, (omx.y - omn.y) / 2, (omx.z - omn.z) / 2};
    if (ohalf.x >= 0.3f && ohalf.y >= 0.8f) {
      Vec3 push{out.vAfter.x - out.vCommanded.x, out.vAfter.y - out.vCommanded.y, out.vAfter.z - out.vCommanded.z};
      Vec3 fixed = outwardPush(push, out.centre, {qx, qy, qz, qw}, half, out.otherCentre, {ox, oy, oz, ow}, ohalf);
      out.inward = std::hypot(fixed.x - push.x, fixed.y - push.y);
      out.vAfter = {out.vCommanded.x + fixed.x, out.vCommanded.y + fixed.y, out.vCommanded.z + fixed.z};
      out.body = passingNormal(out.centre, {qx, qy, qz, qw}, half, out.otherCentre, {ox, oy, oz, ow}, ohalf);
      Vec3 vO = out.otherBefore ? out.vOtherBefore : out.vOther;
      out.square = squareNormal(out.centre, {qx, qy, qz, qw}, half, out.otherCentre, {ox, oy, oz, ow}, ohalf,
                                {out.vCommanded.x - vO.x, out.vCommanded.y - vO.y, 0});
      scrapeNow_ = out.square.x == 0 && out.square.y == 0 && scrapeSameWay(out.vCommanded, vO, out.body);
      out.point = hitPoint(out.centre, {qx, qy, qz, qw}, half, out.otherCentre, {ox, oy, oz, ow}, ohalf, out.square);
    }
  }
  return true;
}

bool ShvGame::hasModel(const std::string& model) {
  Hash h = nat::getHashKey(model.c_str());
  return nat::isModelInCdimage(h) && nat::isModelAVehicle(h);
}

bool ShvGame::isModel(int v, const std::string& model) {
  return nat::doesEntityExist(v) && nat::getEntityModel(v) == nat::getHashKey(model.c_str());
}

std::string ShvGame::modelName(int v) {
  Hash m = nat::getEntityModel(v);
  const char* n = nat::getDisplayNameFromVehicleModel(m);
  if (n && *n && std::string(n) != "CARNOTFOUND") return n;
  char b[16];
  std::snprintf(b, sizeof b, "%08X", static_cast<unsigned>(m));
  return b;
}

void ShvGame::logStuck(const std::string& line) {
  if (stuckFile.empty()) return;
  if (FILE* f = std::fopen(stuckFile.c_str(), "a")) {
    std::fprintf(f, "%s\n", line.c_str());
    std::fclose(f);
  }
}

bool ShvGame::resetKeyPressed() {
  bool down = (GetAsyncKeyState(opt_.keyReset) & 0x8000) != 0;
  bool pressed = down && !resetWasDown_;
  resetWasDown_ = down;
  return pressed && !keysPaused;
}

bool ShvGame::rewindKeyPressed() {
  bool down = (GetAsyncKeyState(opt_.keyRewind) & 0x8000) != 0;
  bool pressed = down && !rewindWasDown_;
  rewindWasDown_ = down;
  return pressed && !keysPaused;
}

Vec3 ShvGame::forward(int v) {
  Vector3 f = nat::getEntityForwardVector(v);
  return {f.x, f.y, f.z};
}

// our first-person camera sits exactly where GTA's does; nothing closer than this is drawn, so your own head (which
// GTA hides in its first-person view but a script camera shows) is cut away while the wheel and dash stay (round 21)
constexpr float kFpNearClip = 0.22f;

void ShvGame::dropFpCam() {
  nat::renderScriptCams(FALSE);
  if (nat::doesCamExist(fpCam_)) nat::destroyCam(fpCam_);
  fpCam_ = 0;
  if (hidPlayer_) {  // seen again (GTA's own first-person view hides what it should)
    if (nat::doesEntityExist(hidPlayer_)) nat::setEntityVisible(hidPlayer_, TRUE);
    hidPlayer_ = 0;
  }
}

void ShvGame::speedEffects(const SpeedFx& fx) {
  // The first-person speed view. GTA's first-person in-car camera is fixed to the car; ours is too (hard-attached,
  // so GTA moves it with the car in the same frame - no lag), at the very place GTA's sits, a little wider at speed.
  // Looking around (mouse/stick), C (look behind) or R (cinematic): GTA's own camera for a second.
  Ped me = nat::playerPedId();
  Vehicle v = nat::getVehiclePedIsIn(me);
  bool firstPerson = nat::getCamViewModeForContext(nat::getCamActiveViewModeContext()) == 4;
  bool look = std::fabs(nat::getControlNormal(0, 1)) > 0.1f || std::fabs(nat::getControlNormal(0, 2)) > 0.1f ||
              nat::isControlPressed(0, 79) || nat::isControlPressed(0, 80);
  if (look) fpQuiet_ = 60;
  else if (fpQuiet_ > 0) fpQuiet_--;
  if (v != fpVeh_) { fpVeh_ = v; haveFpPlace_ = false; }  // another car: its own place
  if (fpCam_ && !nat::doesCamExist(fpCam_)) dropFpCam();  // GTA took it away
  bool wantFp = fx.on && fx.fpView && firstPerson && v && fpQuiet_ == 0;
  if (fpCam_ && !wantFp) dropFpCam();
  if (!fpCam_ && !haveFpPlace_) {
    // GTA's own first-person camera at its home (you're sitting, and haven't looked around for a moment): where it
    // sits in the car, looking ahead. Kept for this drive - looking around later doesn't move it (round 21).
    Vector3 c = nat::getFinalRenderedCamCoord(), r = nat::getFinalRenderedCamRot();
    Vector3 off = v ? nat::getOffsetFromEntityGivenWorldCoords(v, c.x, c.y, c.z) : Vector3{};
    bool home = fpPlace_.feed(GetTickCount64() * 0.001, v, firstPerson, v && nat::getIsTaskActive(me, nat::kTaskEnterVehicle),
                              look, {off.x, off.y, off.z});
    bool inside = std::fabs(off.x) < 3.f && std::fabs(off.y) < 4.f && std::fabs(off.z) < 3.f;
    float pitch = 0, yaw = 0, homePitch, homeYaw;
    if (home) relativeView(r.x, r.z, nat::getEntityPitch(v), nat::getEntityHeading(v), pitch, yaw);
    if (home && inside && fpHomeView(pitch, yaw, homePitch, homeYaw)) {  // in the car, looking roughly ahead
      haveFpPlace_ = true;  // (round 25: always straight along the car, not GTA's slightly-aside look of the moment)
      fpOff_ = {off.x, off.y, off.z};
      fpPitch_ = homePitch;
      fpYaw_ = homeYaw;
      fpFov_ = nat::getFinalRenderedCamFov();
    }
  }
  if (!fpCam_ && wantFp && haveFpPlace_) {  // straight away (round 20: a switch at 50 km/h showed)
    int cam = nat::createCam("DEFAULT_SCRIPTED_CAMERA");
    if (cam > 0 && nat::doesCamExist(cam)) {
      fpCam_ = cam;
      nat::hardAttachCamToEntity(cam, v, fpPitch_, 0.f, fpYaw_, fpOff_.x, fpOff_.y, fpOff_.z);
      nat::setCamNearClip(cam, kFpNearClip);
      nat::renderScriptCams(TRUE);
      // our camera shows the whole player model, which GTA's own first-person view hides (round 23: hiding it a
      // frame at a time didn't work in a car): hidden while it's on, back with dropFpCam (GTA's arms go too)
      hidPlayer_ = me;
      nat::setEntityVisible(hidPlayer_, FALSE);
    }
  }
  if (fpCam_) {
    nat::setCamFov(fpCam_, std::fmin(110.f, fpFov_ + fx.fovExtra));
    nat::setCamMotionBlurStrength(fpCam_, fx.blur ? fx.blurMax : 0.f);
    if (fx.blur) {
      if (!nat::isCamShaking(fpCam_)) nat::shakeCam(fpCam_, "ROAD_VIBRATION_SHAKE", fx.shake);
      nat::setCamShakeAmplitude(fpCam_, fx.shake);
    } else if (nat::isCamShaking(fpCam_)) {
      nat::stopCamShaking(fpCam_, FALSE);
    }
  }
  // GTA's speed-boost screen effect: a screen effect, so it shows in every view (first person too)
  bool boost = fx.on && fx.boost;
  if (boost && !boostFx_) nat::animpostfxPlay("RaceTurbo", 0, TRUE);
  if (!boost && boostFx_) nat::animpostfxStop("RaceTurbo");
  boostFx_ = boost;
  // our road shake: the first-person in-car and bonnet views are cinematic cameras, the rest the gameplay camera.
  // Only shakes we started are ever stopped (GTA's own - crashes, explosions - stay).
  bool blur = fx.on && fx.blur;
  bool cinematic = nat::isCinematicCamRendering();
  int shakeTo = !blur || fpCam_ ? 0 : cinematic ? 2 : 1;  // our first-person camera shakes by itself (above)
  if (gameShake_ && shakeTo != 1) { nat::stopGameplayCamShaking(FALSE); gameShake_ = false; }
  if (cineShake_ && shakeTo != 2) { nat::stopCinematicCamShaking(FALSE); cineShake_ = false; }
  if (shakeTo == 1) {
    if (!nat::isGameplayCamShaking()) nat::shakeGameplayCam("ROAD_VIBRATION_SHAKE", fx.shake);
    nat::setGameplayCamShakeAmplitude(fx.shake);
    gameShake_ = true;
  } else if (shakeTo == 2) {
    if (!nat::isCinematicCamShaking()) nat::shakeCinematicCam("ROAD_VIBRATION_SHAKE", fx.shake);
    nat::setCinematicCamShakeAmplitude(fx.shake);
    cineShake_ = true;
  }
  if (!blur) return;  // GTA's own blur (the blur calls only last one frame)
  nat::setGameplayCamMotionBlurScalingThisUpdate(fx.blurScale);
  nat::setGameplayCamMaxMotionBlurStrengthThisUpdate(fx.blurMax);
}
