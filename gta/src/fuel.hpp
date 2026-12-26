// Fuel: the AC car's real fuel; low-fuel warning with the nearest GTA gas station; refuelling by stopping at a pump
// (paid from your character's money). AC must use fuel (Content Manager: fuel rate above 0) for any of this to show.
#pragma once
#include <string>
#include <vector>
#include "link_math.hpp"

class FuelWorld {
 public:
  virtual ~FuelWorld() = default;
  virtual bool nearPump(Vec3 pos, float radius) = 0;
  virtual bool nearestStation(Vec3 from, Vec3& at) = 0;  // gas station map blips
  virtual void flashStation(bool on) = 0;                // make the nearest one's blip flash (and route to it)
  virtual int money() = 0;                               // your character's cash; -1 = unknown (free fuel)
  virtual void addMoney(int dollars) = 0;
};

struct FuelOptions {
  float pricePerLitre = 3.f;      // 0 = free
  float litresPerSecond = 4.f;
  float lowShare = 0.12f;         // warn below this share of the tank
  float pumpRadius = 7.f;
  double waitAtPump = 1.5;        // stopped this long at a pump: start refuelling
};

class Fuel {
 public:
  Fuel(FuelWorld& w, FuelOptions o = {}) : w_(w), opt_(o) {}
  // fuel/maxFuel from AC (litres; maxFuel 0 = unknown). Returns litres to add to the AC car now (0 = none).
  float update(double now, float fuel, float maxFuel, float speedKmh, Vec3 pos);
  std::vector<std::string> hud() const { return hud_; }
  FuelOptions& options() { return opt_; }

 private:
  FuelWorld& w_;
  FuelOptions opt_;
  double stoppedSince_ = -1, lastSend_ = 0, lastLook_ = -10;
  bool filling_ = false, flashing_ = false, nearPump_ = false;
  float added_ = 0, pending_ = 0;  // litres this fill; litres asked for but not yet seen in AC's tank
  double cost_ = 0, unpaid_ = 0;
  float lastFuel_ = -1;
  std::string done_;
  double doneUntil_ = 0;
  std::vector<std::string> hud_;
};
