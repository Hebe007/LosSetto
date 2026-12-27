#include "race_shv.hpp"
#include <windows.h>
#include "main.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include "keys.hpp"
#include "natives_min.hpp"

void ShvRaceWorld::saveResults(const std::string& t) {
  if (resultsFile.empty()) return;
  if (FILE* f = std::fopen(resultsFile.c_str(), "a")) {
    std::time_t now = std::time(nullptr);
    char when[32];
    std::strftime(when, sizeof when, "%Y-%m-%d %H:%M", std::localtime(&now));
    std::fprintf(f, "%s  %s\n", when, t.c_str());
    std::fclose(f);
  }
}

bool ShvRaceWorld::keyPressed(Key k) {
  bool down = (GetAsyncKeyState(keys[k]) & 0x8000) != 0;
  bool pressed = down && !wasDown_[k];
  ULONGLONG now = GetTickCount64();
  if (pressed) heldSince_[k] = lastRepeat_[k] = now;
  // the arrow keys repeat while held (after 0.4 s, 12 a second), for the menus
  bool arrow = k == kUp || k == kDown || k == kLeft || k == kRight;
  if (arrow && down && !pressed && now - heldSince_[k] > 400 && now - lastRepeat_[k] >= 80) {
    lastRepeat_[k] = now;
    pressed = true;
  }
  wasDown_[k] = down;
  return pressed && !keysPaused;
}

bool ShvRaceWorld::keyTapped(Key k) {
  bool down = (GetAsyncKeyState(keys[k]) & 0x8000) != 0;
  bool pressed = down && !wasDown_[k];
  if (pressed) heldSince_[k] = lastRepeat_[k] = GetTickCount64();
  wasDown_[k] = down;
  return pressed && !keysPaused;
}

int ShvRaceWorld::heldKey() {
  for (int code = 8; code < 0x88; code++)
    if ((code == VK_ESCAPE || !keyName(code).empty()) && (GetAsyncKeyState(code) & 0x8000)) return code;
  return 0;
}

void ShvRaceWorld::blockControls() {
  for (int c = 0; c <= 360; c++) nat::disableControlAction(0, c);  // F would get you out, V change the view ...
  for (int c : {199, 200}) nat::disableControlAction(2, c);        // ... and Esc or P open the pause menu
}

void ShvRaceWorld::blockPhone() {
  // phone, and its up/down/left/right/select/cancel (the arrow keys and Enter)
  for (int c : {27, 172, 173, 174, 175, 176, 177}) nat::disableControlAction(0, c);
}

int ShvRaceWorld::wanted() { return nat::getPlayerWantedLevel(nat::playerId()); }

void ShvRaceWorld::setWanted(int stars) {
  Player p = nat::playerId();
  if (stars <= 0) { nat::clearPlayerWantedLevel(p); return; }
  nat::setPlayerWantedLevel(p, stars);
  nat::setPlayerWantedLevelNow(p);
}

bool ShvRaceWorld::waypoint(Vec3& out) {
  if (!nat::isWaypointActive()) return false;
  Vector3 c = nat::getBlipInfoIdCoord(nat::getFirstBlipInfoId(8));  // 8 = waypoint
  out = {c.x, c.y, c.z};
  return true;
}

Vec3 ShvRaceWorld::playerPos() {
  Vector3 c = nat::getEntityCoords(nat::playerPedId());
  return {c.x, c.y, c.z};
}

float ShvRaceWorld::playerHeadingDeg() {
  Ped p = nat::playerPedId();
  Vehicle v = nat::getVehiclePedIsIn(p);
  return nat::getEntityHeading(v ? v : p);
}

bool ShvRaceWorld::groundZ(Vec3 a, float& z) { return nat::getGroundZFor3dCoord(a.x, a.y, a.z, &z); }

int ShvRaceWorld::spawnRacer(const std::string& model, Vec3 p, float heading) {
  Hash h = nat::getHashKey(model.c_str());
  if (!nat::isModelInCdimage(h) || !nat::isModelAVehicle(h)) return 0;
  nat::requestModel(h);
  for (int i = 0; i < 300 && !nat::hasModelLoaded(h); i++) scriptWait(0);
  if (!nat::hasModelLoaded(h)) return 0;
  Vehicle v = nat::createVehicle(h, p.x, p.y, p.z, heading);
  nat::setModelAsNoLongerNeeded(h);
  if (!v) return 0;
  nat::setEntityAsMissionEntity(v);
  nat::setVehicleOnGroundProperly(v);
  Ped d = nat::createRandomPedAsDriver(v);
  if (!d) { nat::deleteVehicle(&v); return 0; }
  nat::setEntityAsMissionEntity(d);
  nat::setBlockingOfNonTemporaryEvents(d, TRUE);  // races, doesn't flee or fight
  nat::setDriverAbility(d, 1.f);
  nat::setDriverAggressiveness(d, 1.f);
  nat::setDriverRacingModifier(d, 1.f);
  nat::setVehicleEngineOn(v, TRUE);
  nat::freezeEntityPosition(v, TRUE);  // until GO
  Blip b = nat::addBlipForEntity(v);
  nat::setBlipColour(b, 1);  // red
  blips_[v] = b;
  return v;
}

int ShvRaceWorld::spawnCop(Vec3 p, float heading) {
  static const char* kModels[] = {"police3", "police2", "police"};  // Interceptor, Buffalo, Stanier
  Hash h = nat::getHashKey(kModels[copsMade_++ % 3]);
  Hash officer = nat::getHashKey("s_m_y_cop_01");
  nat::requestModel(h);
  nat::requestModel(officer);
  for (int i = 0; i < 300 && !(nat::hasModelLoaded(h) && nat::hasModelLoaded(officer)); i++) scriptWait(0);
  if (!nat::hasModelLoaded(h) || !nat::hasModelLoaded(officer)) return 0;
  Vehicle v = nat::createVehicle(h, p.x, p.y, p.z, heading);
  nat::setModelAsNoLongerNeeded(h);
  if (!v) { nat::setModelAsNoLongerNeeded(officer); return 0; }
  nat::setEntityAsMissionEntity(v);
  nat::setVehicleOnGroundProperly(v);
  Ped d = nat::createPedInsideVehicle(v, 6, officer, -1);  // 6: a police officer
  nat::setModelAsNoLongerNeeded(officer);
  if (!d) { nat::deleteVehicle(&v); return 0; }
  nat::setEntityAsMissionEntity(d);
  nat::setPedAsCop(d, TRUE);
  nat::setBlockingOfNonTemporaryEvents(d, TRUE);  // keeps chasing in the car, doesn't get out to shoot
  nat::setDriverAbility(d, 1.f);
  nat::setDriverAggressiveness(d, 1.f);
  nat::setVehicleEngineOn(v, TRUE);
  nat::setVehicleSiren(v, TRUE);
  nat::modifyVehicleTopSpeed(v, 40.f);  // +40%: GTA's police cars are slower than many AC cars
  Blip b = nat::addBlipForEntity(v);
  nat::setBlipColour(b, 3);  // blue
  blips_[v] = b;
  return v;
}

void ShvRaceWorld::chasePlayer(int car) {
  Ped d = nat::getPedInVehicleSeat(car, -1);
  if (!d) return;
  nat::taskVehicleChase(d, nat::playerPedId());
  nat::setTaskVehicleChaseIdealPursuitDistance(d, 0.f);  // right on you: ram and box in
  nat::setPedKeepTask(d, TRUE);
}

void ShvRaceWorld::setCopSpeed(int car, float ms) {
  Ped d = nat::getPedInVehicleSeat(car, -1);
  if (d) nat::setDriveTaskCruiseSpeed(d, ms);
}

void ShvRaceWorld::gtaPolice(bool cars, bool air) {
  // GTA's dispatch services: 1 police cars, 4 SWAT vans, 6 police bikes, 7 police vehicle requests, 9/10 waiting
  // police cars, 14 army; 2 police helicopters, 8 roadblocks, 12 SWAT helicopters
  for (int s : {1, 4, 6, 7, 9, 10, 14}) nat::enableDispatchService(s, cars ? TRUE : FALSE);
  for (int s : {2, 8, 12}) nat::enableDispatchService(s, air ? TRUE : FALSE);
  nat::setCreateRandomCops(cars ? TRUE : FALSE);
}

float ShvRaceWorld::playerSpeed() {
  Ped me = nat::playerPedId();
  Vehicle v = nat::getVehiclePedIsIn(me);
  return nat::getEntitySpeed(v ? v : me);
}

void ShvRaceWorld::driveRacer(int car, Vec3 dest, float maxSpeed, int style) {
  nat::freezeEntityPosition(car, FALSE);
  Ped d = nat::getPedInVehicleSeat(car, -1);
  if (!d) return;
  // stop range 0: never slows down for the checkpoint itself; the next one is given before it gets there
  nat::taskVehicleDriveToCoordLongrange(d, car, dest.x, dest.y, dest.z, maxSpeed, style, 0.f);
  nat::setPedKeepTask(d, TRUE);
}

void ShvRaceWorld::setRacerPower(int car, float mult) {
  nat::setVehicleCheatPowerIncrease(car, mult);
  // more power also lets it go faster: GTA's cars run out of top speed long before many AC cars do
  nat::modifyVehicleTopSpeed(car, std::fmin(150.f, std::fmax(0.f, (mult - 1.f) * 100.f)));
}

Vec3 ShvRaceWorld::racerForward(int car) {
  if (!nat::doesEntityExist(car)) return {0, 1, 0};
  Vector3 f = nat::getEntityForwardVector(car);
  float l = std::hypot(f.x, f.y);
  return l > 1e-3f ? Vec3{f.x / l, f.y / l, 0} : Vec3{0, 1, 0};
}

void ShvRaceWorld::pushRacer(int car, float ms) {
  if (nat::doesEntityExist(car)) nat::setVehicleForwardSpeed(car, ms);
}

bool ShvRaceWorld::roadInfo(Vec3 n, Vec3& centre, int& lanes) {
  Vector3 v{};
  float h = 0;
  int l = 0;
  if (!nat::getNthClosestVehicleNodeWithHeading(n.x, n.y, n.z, 1, &v, &h, &l)) return false;
  centre = {v.x, v.y, v.z};
  lanes = l;
  return true;
}

bool ShvRaceWorld::spaceFree(Vec3 p, float radius) { return !nat::isAnyVehicleNearPoint(p.x, p.y, p.z, radius); }

namespace {
// ScriptHookV's lists of every vehicle / object (int worldGetAllVehicles(int* arr, int size)), looked up when first
// needed: an older or different ScriptHookV without them can't stop the .asi from loading
using WorldGetAll = int (*)(int*, int);
WorldGetAll shvFunction(const char* name) {
  HMODULE m = GetModuleHandleA("ScriptHookV.dll");
  return m ? reinterpret_cast<WorldGetAll>(GetProcAddress(m, name)) : nullptr;
}
constexpr float kTrafficAround = 400.f;  // the races' traffic: vehicles and objects this close to you
}  // namespace

ShvRaceWorld::Size ShvRaceWorld::modelSize(unsigned model) {
  auto it = modelSize_.find(model);
  if (it != modelSize_.end()) return it->second;
  Vector3 mn{}, mx{};
  nat::getModelDimensions(model, &mn, &mx);
  Size s{mx.x - mn.x, mx.y - mn.y, mx.z - mn.z};
  modelSize_[model] = s;
  return s;
}

void ShvRaceWorld::obstaclesNear(Vec3 at, float radius, std::vector<Obstacle>& out) {
  out.clear();
  ULONGLONG nowMs = GetTickCount64();
  Ped me = nat::playerPedId();
  Vector3 m = nat::getEntityCoords(me);
  if (nowMs - carsAt_ >= 100) {  // GTA's vehicles (yours left out)
    carsAt_ = nowMs;
    static WorldGetAll allVehicles = shvFunction("?worldGetAllVehicles@@YAHPEAHH@Z");
    std::vector<int> ids;
    if (allVehicles) {
      ids.resize(1024);
      ids.resize(std::clamp(allVehicles(ids.data(), static_cast<int>(ids.size())), 0, 1024));
    } else {  // without it: the ones GTA knows of around you
      std::vector<int> arr(2 + 2 * 64, 0);
      arr[0] = 64;
      int n = std::clamp(nat::getPedNearbyVehicles(me, arr.data()), 0, 64);
      for (int i = 0; i < n; i++) ids.push_back(arr[2 + 2 * i]);
    }
    Vehicle mine = nat::getVehiclePedIsIn(me);
    trafficCars_.clear();
    for (int v : ids) {
      if (!v || v == mine || !nat::doesEntityExist(v)) continue;
      Vector3 p = nat::getEntityCoords(v);
      if (std::hypot(p.x - m.x, p.y - m.y) > kTrafficAround) continue;
      Vector3 vel = nat::getEntityVelocity(v);
      float w = modelSize(nat::getEntityModel(v)).width;  // across the car (its length doesn't count sideways)
      trafficCars_.push_back({v, {p.x, p.y, p.z}, {vel.x, vel.y, vel.z}, std::clamp(w / 2, 0.4f, 1.6f)});
    }
  }
  // objects standing in the road (bins, barriers, skips big enough to matter): GTA's list every 0.5 s, gone
  // through a few hundred a frame
  static WorldGetAll allObjects = shvFunction("?worldGetAllObjects@@YAHPEAHH@Z");
  if (allObjects && thingAt_ >= thingIds_.size() && nowMs - thingsAt_ >= 500) {
    thingsAt_ = nowMs;
    thingIds_.resize(4096);
    thingIds_.resize(std::clamp(allObjects(thingIds_.data(), static_cast<int>(thingIds_.size())), 0, 4096));
    thingAt_ = 0;
    nextThings_.clear();
    if (onRoad_.size() > 8000) onRoad_.clear();
  }
  if (thingAt_ < thingIds_.size() && nowMs - chunkAt_ >= 5) {  // once a frame (each opponent asks)
    chunkAt_ = nowMs;
    for (size_t end = std::min(thingAt_ + 300, thingIds_.size()); thingAt_ < end; thingAt_++) {
      int o = thingIds_[thingAt_];
      if (!o || !nat::doesEntityExist(o)) continue;
      Vector3 p = nat::getEntityCoords(o);
      if (std::hypot(p.x - m.x, p.y - m.y) > kTrafficAround || nat::isEntityAttached(o)) continue;
      Size sz = modelSize(nat::getEntityModel(o));
      float w = std::max(sz.width, sz.length);
      if (w < 0.5f || w > 8.f || sz.height < 0.5f) continue;
      Vec3 at{p.x, p.y, p.z};
      auto road = onRoad_.find(o);  // the pavement's posts and bins aren't in the way
      if (road == onRoad_.end() || std::hypot(road->second.first.x - at.x, road->second.first.y - at.y) > 0.5f)
        road = onRoad_.insert_or_assign(o, std::make_pair(at, nat::isPointOnRoad(p.x, p.y, p.z + 0.5f) != FALSE)).first;
      if (road->second.second) nextThings_.push_back({o, at, {0, 0, 0}, w / 2});
    }
    if (thingAt_ >= thingIds_.size()) roadThings_.swap(nextThings_);
  }
  for (auto* list : {&trafficCars_, &roadThings_})
    for (auto& o : *list)
      if (std::hypot(o.pos.x - at.x, o.pos.y - at.y) < radius && std::fabs(o.pos.z - at.z) < 2.5f) out.push_back(o);
}

bool ShvRaceWorld::playerUpsideDown() {
  Vehicle v = nat::getVehiclePedIsIn(nat::playerPedId());
  return v && (nat::isEntityUpsidedown(v) || std::fabs(nat::getEntityRoll(v)) > 70.f);  // on its roof or side
}

bool ShvRaceWorld::playerDeadOrArrested() {
  return nat::isEntityDead(nat::playerPedId()) || nat::isPlayerBeingArrested(nat::playerId());
}

void ShvRaceWorld::policeSeeYou() { nat::reportPoliceSpottedPlayer(nat::playerId()); }

bool ShvRaceWorld::copSeesYou(int car) {
  if (!nat::doesEntityExist(car)) return false;
  Ped me = nat::playerPedId();
  Vehicle v = nat::getVehiclePedIsIn(me);
  Entity you = v ? v : me;
  Vector3 c = nat::getEntityCoords(car), m = nat::getEntityCoords(you);
  if (std::hypot(c.x - m.x, c.y - m.y) >= 150.f) return false;
  return nat::hasEntityClearLosToEntity(car, you, 17) != FALSE;
}

void ShvRaceWorld::damageRacer(int car, float level) {
  if (!nat::doesEntityExist(car)) return;
  if (level < 1.f) {  // engine damage: below about 400 it smokes and loses power
    nat::setVehicleEngineHealth(car, 1000.f - 800.f * level);
    return;
  }
  nat::setVehicleEngineHealth(car, level > 1.f ? -1.f : 50.f);  // wrecked: done for (below 0 its engine burns)
  nat::setVehicleUndriveable(car, TRUE);
  if (level > 1.f) nat::setVehiclePetrolTankHealth(car, -1.f);  // on fire: it'll go up
}

int ShvRaceWorld::spawnRoadblock(Vec3 at, float heading, bool spikes) {
  static const char* kModels[] = {"police3", "police2", "police"};
  Hash officer = nat::getHashKey("s_m_y_cop_01");
  Hash stinger = nat::getHashKey("p_ld_stinger_s");
  nat::requestModel(officer);
  if (spikes) nat::requestModel(stinger);
  float h = heading * 3.14159265f / 180.f;
  Vec3 side{std::cos(h), std::sin(h), 0};  // across the road (GTA heading: forward = -sin, cos)
  Block b;
  for (int i = 0; i < 2; i++) {  // a car each side of a gap in the middle, nose towards the gap
    Hash m = nat::getHashKey(kModels[(copsMade_++) % 3]);
    nat::requestModel(m);
    for (int k = 0; k < 300 && !(nat::hasModelLoaded(m) && nat::hasModelLoaded(officer)); k++) scriptWait(0);
    if (!nat::hasModelLoaded(m)) continue;
    float s = i == 0 ? 4.5f : -4.5f;
    Vehicle v = nat::createVehicle(m, at.x + side.x * s, at.y + side.y * s, at.z + 0.5f, heading + (i == 0 ? 90.f : -90.f));
    nat::setModelAsNoLongerNeeded(m);
    if (!v) continue;
    nat::setEntityAsMissionEntity(v);
    nat::setVehicleOnGroundProperly(v);
    nat::setVehicleSiren(v, TRUE);
    b.cars.push_back(v);
    if (nat::hasModelLoaded(officer)) {
      Ped d = nat::createPedInsideVehicle(v, 6, officer, -1);
      if (d) {  // sits there: doesn't drive off after you or get out to shoot (GTA's own cop behaviour)
        nat::setEntityAsMissionEntity(d);
        nat::setPedAsCop(d, TRUE);
        nat::setBlockingOfNonTemporaryEvents(d, TRUE);
        b.peds.push_back(d);
      }
    }
  }
  nat::setModelAsNoLongerNeeded(officer);
  if (spikes) {
    for (int k = 0; k < 300 && !nat::hasModelLoaded(stinger); k++) scriptWait(0);
    if (nat::hasModelLoaded(stinger)) {
      Object o = nat::createObject(stinger, at.x, at.y, at.z);
      if (o) {
        nat::setEntityHeading(o, heading + 90.f);  // across the road
        nat::placeObjectOnGroundProperly(o);
        nat::freezeEntityPosition(o, TRUE);
        b.spikes = o;
      }
      nat::setModelAsNoLongerNeeded(stinger);
    }
  }
  if (b.cars.empty()) return 0;
  int id = nextBlock_++;
  blocks_[id] = b;
  return id;
}

void ShvRaceWorld::removeRoadblock(int id) {
  auto it = blocks_.find(id);
  if (it == blocks_.end()) return;
  for (int p : it->second.peds) { Ped d = p; if (nat::doesEntityExist(d)) nat::setPedAsNoLongerNeeded(&d); }
  for (int c : it->second.cars) { Vehicle v = c; if (nat::doesEntityExist(v)) nat::setVehicleAsNoLongerNeeded(&v); }
  if (it->second.spikes) { Object o = it->second.spikes; if (nat::doesEntityExist(o)) nat::deleteObject(&o); }
  blocks_.erase(it);
}

bool ShvRaceWorld::pointOnScreen(Vec3 p) { return nat::isSphereVisible(p.x, p.y, p.z + 1.f, 3.f) != FALSE; }

void ShvRaceWorld::spikePlayer() {
  Vehicle v = nat::getVehiclePedIsIn(nat::playerPedId());
  if (!v) return;
  nat::setVehicleTyreBurst(v, 0, FALSE, 1000.f);  // the front ones (the puppet tells AC)
  nat::setVehicleTyreBurst(v, 1, FALSE, 1000.f);
}

void ShvRaceWorld::searchArea(Vec3 c, float radius, bool show) {
  if (searchBlip_ && nat::doesBlipExist(searchBlip_)) nat::removeBlip(&searchBlip_);
  searchBlip_ = 0;
  if (!show) return;
  searchBlip_ = nat::addBlipForRadius(c.x, c.y, c.z, radius);
  nat::setBlipColour(searchBlip_, 1);  // red
  nat::setBlipAlpha(searchBlip_, 110);
}

void ShvRaceWorld::setRacerSkill(int car, float ability, float aggressiveness) {
  Ped d = nat::getPedInVehicleSeat(car, -1);
  if (!d) return;
  nat::setDriverAbility(d, ability);
  nat::setDriverAggressiveness(d, aggressiveness);
  nat::setDriverRacingModifier(d, ability);
}

static std::string readAll(const std::string& path) {
  std::string text;
  if (FILE* f = std::fopen(path.c_str(), "rb")) {
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
    std::fclose(f);
  }
  return text;
}

static void writeAll(const std::string& path, const std::string& t) {
  if (FILE* f = std::fopen(path.c_str(), "wb")) {
    std::fwrite(t.data(), 1, t.size(), f);
    std::fclose(f);
  }
}

std::string ShvRaceWorld::loadRecords() { return readAll(recordsFile); }
void ShvRaceWorld::saveRecords(const std::string& t) { writeAll(recordsFile, t); }
std::string ShvRaceWorld::loadPace() { return readAll(paceFile); }
void ShvRaceWorld::savePace(const std::string& t) { writeAll(paceFile, t); }
std::string ShvRaceWorld::loadDriftBest() { return readAll(driftBestFile); }
void ShvRaceWorld::saveDriftBest(const std::string& t) { writeAll(driftBestFile, t); }

void ShvRaceWorld::setRacerSpeed(int car, float ms) {
  Ped d = nat::getPedInVehicleSeat(car, -1);
  if (d) nat::setDriveTaskCruiseSpeed(d, ms);
}

bool ShvRaceWorld::racerVisible(int car) { return nat::isEntityOnScreen(car) != FALSE; }

void ShvRaceWorld::moveRacer(int car, Vec3 p, float heading) {
  nat::setEntityCoords(car, p.x, p.y, p.z);
  nat::setEntityHeading(car, heading);
  nat::setVehicleOnGroundProperly(car);
  nat::setVehicleForwardSpeed(car, 8.f);
}

float ShvRaceWorld::racerSpeed(int car) { return nat::getEntitySpeed(car); }

float ShvRaceWorld::approxHeight(float x, float y) { return nat::getApproxHeightForPoint(x, y); }

bool ShvRaceWorld::roadNode(Vec3 n, Vec3& out, float& heading) {
  Vector3 v{};
  float h = 0;
  if (!nat::getClosestVehicleNodeWithHeading(n.x, n.y, n.z, &v, &h)) return false;
  out = {v.x, v.y, v.z};
  heading = h;
  return true;
}

bool ShvRaceWorld::gpsRoute(Vec3 dest, float step, std::vector<Vec3>& out) {
  out.clear();
  if (!nat::getGpsBlipRouteFound()) return false;
  float len = static_cast<float>(nat::getGpsBlipRouteLength());
  Vec3 me = playerPos();
  float straight = std::hypot(dest.x - me.x, dest.y - me.y);
  if (len < straight * 0.9f || len > straight * 6.f) len = straight * 2.f;  // unknown units: sample until it ends
  // which variant of the native gives the waypoint's line isn't documented: keep the first that looks like one
  // (starts near you, ends near the waypoint, no jumps)
  for (int type = 0; type < 3; type++) {
    for (BOOL p1 : {FALSE, TRUE}) {
      std::vector<Vec3> pts;
      bool ok = true;
      for (float d = step; d < len + step && pts.size() < 2000; d += step) {
        Vector3 v{};
        if (!nat::getPosAlongGpsTypeRoute(&v, p1, d, type)) break;
        Vec3 p{v.x, v.y, v.z};
        Vec3 prev = pts.empty() ? me : pts.back();
        float jump = std::hypot(p.x - prev.x, p.y - prev.y);
        if (jump < 1.f) { if (!pts.empty()) break; continue; }  // the line ended (same point again)
        if (jump > step * 3.f + 30.f) { ok = false; break; }
        pts.push_back(p);
      }
      if (ok && pts.size() >= 2 && std::hypot(pts.front().x - me.x, pts.front().y - me.y) < step * 3.f + 30.f &&
          std::hypot(pts.back().x - dest.x, pts.back().y - dest.y) < 150.f) {
        out = pts;
        return true;
      }
    }
  }
  return false;
}

std::vector<Route> ShvRaceWorld::loadRoutes() {
  std::string text;
  if (FILE* f = std::fopen(routesFile.c_str(), "rb")) {
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
    std::fclose(f);
  }
  return routesFromText(text);
}

void ShvRaceWorld::saveRoutes(const std::vector<Route>& routes) {
  if (FILE* f = std::fopen(routesFile.c_str(), "wb")) {
    std::string t = routesToText(routes);
    std::fwrite(t.data(), 1, t.size(), f);
    std::fclose(f);
  }
}

bool ShvRaceWorld::racerOk(int car) {
  if (!nat::doesEntityExist(car) || nat::isEntityDead(car)) return false;
  Ped d = nat::getPedInVehicleSeat(car, -1);
  return d && !nat::isEntityDead(d);
}

Vec3 ShvRaceWorld::racerPos(int car) {
  Vector3 c = nat::getEntityCoords(car);
  return {c.x, c.y, c.z};
}

void ShvRaceWorld::releaseRacer(int car, bool remove) {
  auto it = blips_.find(car);
  if (it != blips_.end()) { Blip b = it->second; nat::removeBlip(&b); blips_.erase(it); }
  if (!nat::doesEntityExist(car)) return;
  nat::freezeEntityPosition(car, FALSE);
  Ped d = nat::getPedInVehicleSeat(car, -1);
  Vehicle v = car;
  if (remove) {
    if (d) nat::deletePed(&d);
    nat::deleteVehicle(&v);
    return;
  }
  if (d) {
    nat::taskVehicleDriveWander(d, v, 20.f, 786603);  // drive off normally; GTA removes them later
    nat::setPedAsNoLongerNeeded(&d);
  }
  nat::setVehicleAsNoLongerNeeded(&v);
}

void ShvRaceWorld::target(Vec3 pos, bool show) {
  if (finishBlip_) { Blip b = finishBlip_; nat::removeBlip(&b); finishBlip_ = 0; }
  if (!show) return;
  finishBlip_ = nat::addBlipForCoord(pos.x, pos.y, pos.z);
  nat::setBlipColour(finishBlip_, 5);  // yellow
  nat::setBlipRoute(finishBlip_, ownRoute_ ? FALSE : TRUE);
}

void ShvRaceWorld::routeLine(const std::vector<Vec3>& dots) {
  // Small yellow dots along the route ahead, exactly where it goes. GTA's GPS lines didn't do: its custom route
  // (straight lines through the points) never showed (round 22), its multi route went along GTA's roads from one
  // point to the next, the wrong way in the docks (round 24). Round 25: the dots showed during the countdown, then
  // only the first stayed once you drove off - the whole row was taken off and made again each time. Now a dot
  // already on one of these spots stays, only the passed ones go and the new ones far ahead come; one gone missing
  // meanwhile is made again.
  constexpr size_t kMostDots = 120;
  auto same = [](Vec3 a, Vec3 b) { return std::fabs(a.x - b.x) < 0.5f && std::fabs(a.y - b.y) < 0.5f; };
  std::vector<std::pair<Vec3, int>> kept;
  for (auto& d : routeDots_) {
    bool wanted = false;
    for (auto& p : dots) wanted = wanted || same(p, d.first);
    Blip b = d.second;
    if (wanted && nat::doesBlipExist(b)) kept.push_back(d);
    else if (nat::doesBlipExist(b)) nat::removeBlip(&b);
  }
  routeDots_ = kept;
  ownRoute_ = !dots.empty();
  if (finishBlip_) nat::setBlipRoute(finishBlip_, ownRoute_ ? FALSE : TRUE);  // one line, not two
  for (auto& p : dots) {
    if (routeDots_.size() >= kMostDots) break;
    bool there = false;
    for (auto& d : routeDots_) there = there || same(p, d.first);
    if (there) continue;
    Blip b = nat::addBlipForCoord(p.x, p.y, p.z);
    if (!b) continue;
    nat::setBlipSprite(b, 1);        // the plain round blip
    nat::setBlipColour(b, 5);        // yellow, like GTA's route
    nat::setBlipScale(b, 0.4f);
    nat::setBlipDisplay(b, 8);       // map and minimap, not selectable
    nat::setBlipAsShortRange(b, TRUE);  // only near you: no row of dots stuck at the minimap's edge
    nat::setBlipPriority(b, 1);      // under everything else
    routeDots_.push_back({p, b});
  }
}

void ShvRaceWorld::drawCheckpoint(Vec3 pos, bool finish) {
  float z = pos.z, gz;
  if (nat::getGroundZFor3dCoord(pos.x, pos.y, pos.z + 3.f, &gz) && std::fabs(gz - pos.z) < 6.f) z = gz;
  if (finish) nat::drawMarker(1, pos.x, pos.y, z - 1.f, 24.f, 24.f, 8.f, 255, 255, 255, 120);  // white: the finish
  else nat::drawMarker(1, pos.x, pos.y, z - 1.f, 40.f, 40.f, 4.f, 255, 210, 0, 90);            // yellow: checkpoint
}

void ShvRaceWorld::drawZoneMark(Vec3 p, bool gate, float size) {
  float z = p.z, gz;
  if (nat::getGroundZFor3dCoord(p.x, p.y, p.z + 3.f, &gz) && std::fabs(gz - p.z) < 6.f) z = gz;
  // orange, apart from the yellow checkpoints: a tall see-through ring across the road at each end of a zone, a
  // small flat dot on the road along it
  if (gate) nat::drawMarker(1, p.x, p.y, z - 1.f, size, size, 3.f, 255, 120, 20, 90);  // as wide as the zone
  else nat::drawMarker(1, p.x, p.y, z - 0.05f, 1.2f, 1.2f, 0.2f, 255, 120, 20, 170);
}

bool ShvRaceWorld::teleportPlayer(Vec3 p, float h) {
  // linked: through the link, so the AC car moves too (round 23: from close by only the GTA car moved, and the next
  // frame put it back where the AC car was, facing the wrong way)
  if (placeCar && placeCar(p, h)) return true;
  Ped me = nat::playerPedId();
  Vehicle v = nat::getVehiclePedIsIn(me);
  Entity e = v ? v : me;
  float gz = p.z;
  if (nat::getGroundZFor3dCoord(p.x, p.y, p.z + 2.f, &gz)) p.z = gz;
  nat::setEntityCoords(e, p.x, p.y, p.z + 0.5f);
  nat::setEntityHeading(e, h);
  nat::setEntityVelocity(e, 0, 0, 0);
  return true;
}

void ShvRaceWorld::box(float cx, float cy, float w, float h, int r, int g, int b, int a) {
  nat::drawRect(cx, cy, w, h, r, g, b, a);
}

void ShvRaceWorld::textStyled(float x, float y, const std::string& s, float scale, Align a, int r, int g, int b) {
  nat::setTextFont(4);
  nat::setTextScale(0.0f, scale);
  nat::setTextColour(r, g, b, 255);
  nat::setTextDropShadow();
  if (a == kAlignCentre) {
    nat::setTextCentre(TRUE);
  } else if (a == kAlignRight) {
    nat::setTextJustification(2);
    nat::setTextWrap(0.0f, x);  // right-aligned text ends at the wrap's end
  } else {
    nat::setTextJustification(1);
  }
  nat::beginTextCommandDisplayText("STRING");
  nat::addTextComponentSubstringPlayerName(s.c_str());
  nat::endTextCommandDisplayText(x, y);
}

void ShvRaceWorld::text(float x, float y, const std::string& s, float scale) {
  nat::setTextFont(4);
  nat::setTextScale(0.0f, scale);
  nat::setTextColour(255, 255, 255, 255);
  nat::setTextOutline();
  nat::setTextCentre(TRUE);
  nat::beginTextCommandDisplayText("STRING");
  nat::addTextComponentSubstringPlayerName(s.c_str());
  nat::endTextCommandDisplayText(x, y);
}

bool ShvRaceWorld::askText(const std::string& start, int maxLength) {
  nat::displayOnscreenKeyboard("", start.c_str(), maxLength);
  keyboardSince_ = GetTickCount64();
  return true;
}

int ShvRaceWorld::textResult(std::string& out) {
  int s = nat::updateOnscreenKeyboard();
  if (s == 0) return 0;
  if (s == 1) {
    const char* r = nat::getOnscreenKeyboardResult();
    out = r ? r : "";
    return 1;
  }
  if (s < 0 && GetTickCount64() - keyboardSince_ < 1000) return 0;  // not up yet
  return 2;
}

bool ShvRaceWorld::onRoad(Vec3 p) { return nat::isPointOnRoad(p.x, p.y, p.z) != FALSE; }
