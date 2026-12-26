#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <cmath>
#include "drift.hpp"

// AC-style space: y up. The car moves along +z at `kmh`; its nose points `deg` away from that.
static void slide(Drift& d, double& t, double seconds, float deg, float kmh) {
  float r = deg / 57.29578f, v = kmh / 3.6f;
  for (double e = 0; e < seconds; e += 0.016) {
    t += 0.016;
    d.update(t, {0, 0, v}, {-std::sin(r), 0, std::cos(r)}, {0, 1, 0});
  }
}

TEST_CASE("a drift scores, grows its multiplier, and is banked after a pause") {
  Drift d;
  double t = 0;
  slide(d, t, 1, 0, 60);    // straight: nothing
  CHECK(d.hud(t).empty());
  slide(d, t, 6, 35, 60);   // 6 s at 35 degrees
  auto h = d.hud(t);
  REQUIRE_FALSE(h.empty());
  CHECK(h[0].find("DRIFT") == 0);
  CHECK(h[0].find("x3") != std::string::npos);  // +1 at 2.5 s and 5 s
  CHECK(std::fabs(d.angle()) == doctest::Approx(35).epsilon(0.01));
  slide(d, t, 2, 0, 60);    // straight again for 2 s: banked
  CHECK(d.total() > 1000);
  CHECK(d.best() == doctest::Approx(d.total()));
  CHECK(d.bestChanged());
}

TEST_CASE("switching drift direction adds to the multiplier") {
  Drift d;
  double t = 0;
  slide(d, t, 1, 30, 60);
  slide(d, t, 0.3, 0, 60);  // through straight briefly
  slide(d, t, 1, -30, 60);  // the other way
  CHECK(d.hud(t)[0].find("x2") != std::string::npos);
}

TEST_CASE("a crash or a spin loses the combo; slow or small angles don't count") {
  Drift d;
  double t = 0;
  slide(d, t, 3, 35, 60);
  t += 0.016;
  d.update(t, {0, 0, 0}, {0, 0, 1}, {0, 1, 0});  // stopped dead in a frame: crash
  slide(d, t, 0.2, 0, 0);
  CHECK(d.total() == 0);
  CHECK(d.hud(t).size() >= 1);
  CHECK(d.hud(t)[0].find("Crashed") == 0);
  Drift s;
  t = 0;
  slide(s, t, 2, 35, 60);
  slide(s, t, 0.5, 150, 60);  // spun round
  slide(s, t, 2, 0, 60);
  CHECK(s.total() == 0);
  Drift slow;
  t = 0;
  slide(slow, t, 3, 35, 15);  // too slow
  slide(slow, t, 3, 8, 80);   // too little angle
  slide(slow, t, 2, 0, 60);
  CHECK(slow.total() == 0);
}

TEST_CASE("thousands") {
  CHECK(thousands(1234567) == "1,234,567");
  CHECK(thousands(999) == "999");
}

TEST_CASE("kerbs and bumps (a jolt up or down) don't count as a crash: the combo is banked and the best saved") {
  Drift d;
  double t = 0;
  slide(d, t, 3, 35, 60);
  float r = 35 / 57.29578f, v = 60 / 3.6f;
  for (int i = 0; i < 3; i++) {  // a kerb: 4 m/s up then down within a tenth of a second
    t += 0.016;
    d.update(t, {0, i == 1 ? 4.f : 0.f, v}, {-std::sin(r), 0, std::cos(r)}, {0, 1, 0});
  }
  slide(d, t, 1, 35, 60);
  slide(d, t, 2.5, 0, 60);  // straighten up: banked
  CHECK(d.total() > 0);
  CHECK(d.best() == doctest::Approx(d.total()));
  CHECK(d.bestChanged());
}

TEST_CASE("a drift needs 20 degrees to start; once going, 10 keep it going") {
  Drift d;
  double t = 0;
  slide(d, t, 3, 15, 60);   // 15 degrees from straight: just a fast corner
  CHECK(d.hud(t).empty());
  slide(d, t, 1, 30, 60);   // a real slide starts it ...
  slide(d, t, 3, 15, 60);   // ... and 15 degrees keeps it going
  auto h = d.hud(t);
  REQUIRE_FALSE(h.empty());
  CHECK(h[0].find("DRIFT") == 0);
  CHECK(h[0].find("15 deg") != std::string::npos);
}

TEST_CASE("a reset or teleport (or a race starting) banks the running combo instead of dropping it") {
  Drift d;
  double t = 0;
  slide(d, t, 4, 35, 60);
  d.reset(t);
  CHECK(d.total() > 500);
  CHECK(d.best() == doctest::Approx(d.total()));
  CHECK(d.totalChanged());
  CHECK_FALSE(d.totalChanged());  // reported once
  d.reset(t + 1);                 // nothing running: nothing changes
  CHECK_FALSE(d.totalChanged());
}

TEST_CASE("scraping past something (pushed sideways, little speed lost) keeps the combo; F6 can clear the scores") {
  Drift d;
  double t = 0;
  slide(d, t, 3, 35, 60);
  float r = 35 / 57.29578f, v = 60 / 3.6f;
  t += 0.016;  // knocked 4 m/s sideways off a wall in one frame, still going as fast
  d.update(t, {4.f, 0, std::sqrt(v * v - 16.f)}, {-std::sin(r), 0, std::cos(r)}, {0, 1, 0});
  slide(d, t, 1, 35, 60);
  CHECK(d.hud(t)[0].find("DRIFT") == 0);  // still going
  slide(d, t, 2.5, 0, 60);
  CHECK(d.total() > 0);
  d.clearScores();
  CHECK(d.total() == 0);
  CHECK(d.best() == 0);
  CHECK(d.bestChanged());
  CHECK(d.totalChanged());
}

static bool lostAny(const Drift& d, double t) {
  for (auto& line : d.hud(t)) if (line.find("lost") != std::string::npos) return true;
  return false;
}

TEST_CASE("a scrape that knocks off some speed (60 -> 48 km/h at once) keeps the combo") {
  Drift d;
  double t = 0;
  slide(d, t, 3, 35, 60);
  slide(d, t, 2, 35, 48);  // off the wall a bit slower, still drifting
  CHECK_FALSE(lostAny(d, t));
  CHECK(d.hud(t)[0].find("DRIFT") == 0);
}

TEST_CASE("a scrape that flicks the car past 110 degrees for a moment isn't a spin") {
  Drift d;
  double t = 0;
  slide(d, t, 3, 35, 60);
  slide(d, t, 0.15, 120, 60);  // kicked round for a moment
  slide(d, t, 1, 40, 60);      // caught it
  CHECK_FALSE(lostAny(d, t));
  CHECK(d.hud(t)[0].find("x2") != std::string::npos);  // the same combo: its multiplier kept
}

TEST_CASE("braking hard out of a drift isn't a crash") {
  Drift d;
  double t = 0;
  slide(d, t, 3, 35, 100);
  for (int i = 0; i < 60; i++) slide(d, t, 0.016, 15, 100 - i * 0.65f);  // ~1.2 g for a second
  CHECK_FALSE(lostAny(d, t));
}

TEST_CASE("a real crash (into a wall, most of the speed gone) still loses the combo") {
  Drift d;
  double t = 0;
  slide(d, t, 3, 35, 80);
  for (int i = 0; i < 10; i++) slide(d, t, 0.016, 35, 80 - i * 7.f);  // 80 -> 17 km/h in a sixth of a second
  slide(d, t, 0.5, 0, 15);
  CHECK(lostAny(d, t));
}

TEST_CASE("a bonus (a drift track's zone) multiplies the points while it lasts") {
  Drift plain, zone;
  double t1 = 0, t2 = 0;
  zone.setBonus(2);
  slide(plain, t1, 2.0, 30, 60);
  slide(zone, t2, 2.0, 30, 60);
  CHECK(zone.combo() == doctest::Approx(2 * plain.combo()).epsilon(0.01));
  CHECK(plain.combo() > 0);
}
