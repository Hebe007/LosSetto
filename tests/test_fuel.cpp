#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <string>
#include "fuel.hpp"

struct FakeFuelWorld : FuelWorld {
  bool pump = false, flashing = false;
  int cash = 500;
  bool nearPump(Vec3, float) override { return pump; }
  bool nearestStation(Vec3, Vec3& at) override { at = {1200, 0, 0}; return true; }
  void flashStation(bool on) override { flashing = on; }
  int money() override { return cash; }
  void addMoney(int d) override { cash += d; }
};

static bool has(const std::vector<std::string>& v, const std::string& s) {
  for (auto& x : v) if (x.find(s) != std::string::npos) return true;
  return false;
}

TEST_CASE("low fuel warns with the nearest station and flashes its blip") {
  FakeFuelWorld w; Fuel f(w);
  f.update(1, 30, 60, 80, {0, 0, 0});
  CHECK(f.hud().empty());
  CHECK_FALSE(w.flashing);
  f.update(2, 5, 60, 80, {0, 0, 0});
  CHECK(has(f.hud(), "LOW FUEL"));
  CHECK(has(f.hud(), "1.2 km"));
  CHECK(w.flashing);
  f.update(3, 0.1f, 60, 0, {0, 0, 0});
  CHECK(has(f.hud(), "OUT OF FUEL"));
}

TEST_CASE("stopping at a pump refuels until full, and you pay for what went in") {
  FakeFuelWorld w; Fuel f(w);
  w.pump = true;
  float fuel = 20;
  double t = 1;
  float asked = 0;
  for (int i = 0; i < 1200 && t < 15; i++, t += 0.05) {  // 40 L at 4 L/s after 1.5 s: full at ~12 s
    fuel += asked;  // the AC car takes what we asked for last frame
    asked = f.update(t, fuel, 60, 0, {0, 0, 0});
  }
  CHECK(fuel == doctest::Approx(60).epsilon(0.01));
  CHECK(has(f.hud(), "Tank full"));
  CHECK(w.cash == doctest::Approx(500 - 120).epsilon(0.02));  // 40 L at $3
  CHECK_FALSE(w.flashing);
}

TEST_CASE("driving off stops refuelling; no money, no fuel") {
  FakeFuelWorld w; Fuel f(w);
  w.pump = true;
  float fuel = 20, asked = 0;
  double t = 1;
  for (; t < 5; t += 0.05) { fuel += asked; asked = f.update(t, fuel, 60, 0, {0, 0, 0}); }
  CHECK(fuel > 22);
  w.pump = false;
  fuel += asked;
  asked = f.update(t += 0.6, fuel, 60, 30, {50, 0, 0});
  CHECK(asked == 0);
  CHECK(has(f.hud(), "Refuelled"));

  FakeFuelWorld poor; poor.pump = true; poor.cash = 2;
  Fuel g(poor);
  fuel = 10; asked = 0;
  for (t = 1; t < 10; t += 0.05) { fuel += asked; asked = g.update(t, fuel, 60, 0, {0, 0, 0}); }
  CHECK(fuel < 11);
  CHECK(has(g.hud(), "Out of money"));
}

TEST_CASE("AC not using fuel (no tank size): nothing shown") {
  FakeFuelWorld w; Fuel f(w);
  CHECK(f.update(1, 0, 0, 0, {0, 0, 0}) == 0);
  CHECK(f.hud().empty());
}
