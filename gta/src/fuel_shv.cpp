#include "fuel_shv.hpp"
#include <windows.h>
#include <cmath>
#include "main.h"
#include "natives_min.hpp"

bool ShvFuelWorld::nearPump(Vec3 p, float r) {
  static const char* pumps[] = {"prop_gas_pump_1a", "prop_gas_pump_1b", "prop_gas_pump_1c", "prop_gas_pump_1d",
                                "prop_gas_pump_old2", "prop_gas_pump_old3", "prop_vintage_pump"};
  for (const char* m : pumps)
    if (nat::getClosestObjectOfType(p.x, p.y, p.z, r, nat::getHashKey(m))) return true;
  return false;
}

// GTA V's gas stations (pump islands), as commonly listed for the game's map.
static const Vec3 kStations[] = {
    {49.4f, 2778.8f, 58.0f},    {263.9f, 2606.5f, 45.0f},   {1040.0f, 2671.1f, 39.6f},   {1207.3f, 2660.2f, 37.9f},
    {2539.7f, 2594.2f, 37.9f},  {2679.9f, 3263.9f, 55.2f},  {2005.1f, 3773.9f, 32.4f},   {1687.2f, 4929.4f, 42.1f},
    {1701.3f, 6416.0f, 32.8f},  {179.9f, 6602.8f, 31.9f},   {-94.5f, 6419.6f, 31.5f},    {-2555.0f, 2334.4f, 33.1f},
    {-1800.4f, 803.7f, 138.7f}, {-1437.6f, -276.7f, 46.2f}, {-2096.2f, -320.3f, 13.2f},  {-724.6f, -935.2f, 19.2f},
    {-526.0f, -1211.0f, 18.2f}, {-70.2f, -1761.8f, 29.5f},  {265.6f, -1261.3f, 29.3f},   {819.7f, -1028.8f, 26.4f},
    {1209.0f, -1402.6f, 35.2f}, {1181.4f, -330.8f, 69.3f},  {620.8f, 269.1f, 103.1f},    {2581.3f, 362.0f, 108.5f},
    {176.6f, -1562.0f, 29.3f},  {-319.3f, -1471.7f, 30.5f}, {1784.3f, 3330.6f, 41.3f}};

void ShvFuelWorld::showStations(bool on) {
  if (on == !blips_.empty()) return;
  if (!on) {
    for (int b : blips_) { Blip x = b; if (nat::doesBlipExist(x)) nat::removeBlip(&x); }
    blips_.clear();
    flashed_ = nearest_ = 0;
    return;
  }
  for (const Vec3& s : kStations) {
    Blip b = nat::addBlipForCoord(s.x, s.y, s.z);
    nat::setBlipSprite(b, 361);  // the jerry can
    nat::setBlipScale(b, 0.8f);
    nat::setBlipAsShortRange(b, TRUE);  // minimap: only nearby ones; the pause map: all of them
    nat::setBlipName(b, "Gas station");
    blips_.push_back(b);
  }
}

bool ShvFuelWorld::nearestStation(Vec3 from, Vec3& at) {
  float best = 1e12f;
  nearest_ = 0;
  for (size_t i = 0; i < sizeof kStations / sizeof kStations[0]; i++) {
    float d = std::hypot(kStations[i].x - from.x, kStations[i].y - from.y);
    if (d < best) { best = d; at = kStations[i]; nearest_ = i < blips_.size() ? blips_[i] : 0; }
  }
  return true;
}

void ShvFuelWorld::flashStation(bool on) {
  if (flashed_ && nat::doesBlipExist(flashed_)) {
    nat::setBlipFlashes(flashed_, FALSE);
    nat::setBlipRoute(flashed_, FALSE);
  }
  flashed_ = 0;
  if (!on || !nearest_ || !nat::doesBlipExist(nearest_)) return;
  flashed_ = nearest_;
  nat::setBlipFlashes(flashed_, TRUE);
  if (!nat::isWaypointActive()) nat::setBlipRoute(flashed_, TRUE);  // GPS route there, unless you set your own
}

int ShvFuelWorld::cashStat() {
  Ped p = nat::playerPedId();
  if (nat::isPedModel(p, nat::getHashKey("player_zero"))) return static_cast<int>(nat::getHashKey("SP0_TOTAL_CASH"));
  if (nat::isPedModel(p, nat::getHashKey("player_one"))) return static_cast<int>(nat::getHashKey("SP1_TOTAL_CASH"));
  if (nat::isPedModel(p, nat::getHashKey("player_two"))) return static_cast<int>(nat::getHashKey("SP2_TOTAL_CASH"));
  return 0;
}

int ShvFuelWorld::money() {
  int stat = cashStat(), v = 0;
  if (!stat || !nat::statGetInt(static_cast<Hash>(stat), &v)) return -1;
  return v;
}

void ShvFuelWorld::addMoney(int d) {
  int stat = cashStat(), v = 0;
  if (!stat || !nat::statGetInt(static_cast<Hash>(stat), &v)) return;
  nat::statSetInt(static_cast<Hash>(stat), v + d);
}
