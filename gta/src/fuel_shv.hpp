// FuelWorld on ScriptHookV natives: pumps, gas station blips, the story character's cash.
#pragma once
#include <vector>
#include "fuel.hpp"

class ShvFuelWorld : public FuelWorld {
 public:
  bool nearPump(Vec3 pos, float radius) override;
  bool nearestStation(Vec3 from, Vec3& at) override;
  void flashStation(bool on) override;
  int money() override;
  void addMoney(int dollars) override;
  void showStations(bool on);  // gas station icons on the map (story mode doesn't show them itself)

 private:
  int cashStat();  // the stat hash of the character you play, 0 if not Michael, Franklin or Trevor
  int nearest_ = 0, flashed_ = 0;
  std::vector<int> blips_;
};
