#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <cmath>
#include <string>
#include <vector>
#include "bump_log.hpp"

static const uint8_t kRoad4[4] = {1, 1, 1, 1};  // LinkSurface: road under all four wheels

// A car driving north (+y) at kmh, its up/down speed and pitching speed given per time.
struct Drive {
  float kmh = 100;
  double t = 0, dt = 1.0 / 60;
  Vec3 pos{100, 200, 50};
  BumpWatch w;
  std::vector<Bump> got;
  template <class Vz, class Pitch>
  void run(double seconds, Vz vz, Pitch pitchRate, float rideHeight = 0.4f) {
    for (double end = t + seconds; t < end; t += dt) {
      Pose p{};
      p.rot = {0, 0, 0, 1};  // facing north, level
      p.vel = {0, kmh / 3.6f, vz(t)};
      p.angVel = {pitchRate(t), 0, 0};  // about the car's right axis (+x): + = nose up
      pos = {pos.x, pos.y + p.vel.y * static_cast<float>(dt), pos.z + p.vel.z * static_cast<float>(dt)};
      p.pos = pos;
      if (auto b = w.feed(t, p, kmh, rideHeight, kRoad4)) got.push_back(*b);
    }
  }
};
static float none(double) { return 0.f; }

TEST_CASE("a smooth road, even up a steady slope, logs nothing") {
  Drive d;
  d.run(5, [](double) { return 1.5f; }, none);  // climbing steadily
  CHECK(d.got.empty());
}

TEST_CASE("a gentle crest at speed isn't a bump") {
  Drive d;  // over a crest of 300 m radius at 100 km/h: the up/down speed turns at v^2/R = 2.6 m/s^2 (0.26 g)
  d.run(4, [](double t) { return static_cast<float>(2.0 - 2.6 * t); }, none);
  CHECK(d.got.empty());
}

TEST_CASE("a sudden drop is logged once, where it happened, after it's over") {
  Drive d;
  d.run(1, [](double) { return 0.f; }, none);
  float yDrop = d.pos.y;
  // the car drops: its up/down speed goes to -1.5 m/s within 0.05 s, then it's back on the road
  d.run(0.05, [](double) { return -1.5f; }, none);
  d.run(0.05, [](double) { return 0.f; }, none);
  CHECK(d.got.empty());  // not yet: still shaking
  d.run(1, [](double) { return 0.f; }, none);
  REQUIRE(d.got.size() == 1);
  const Bump& b = d.got[0];
  CHECK(std::fabs(b.g) >= kBumpG);
  CHECK(b.speedKmh == doctest::Approx(100));
  CHECK(std::fabs(b.pos.y - yDrop) < 3.f);  // the car's middle within a few metres of the spot
  CHECK(b.pos.x == doctest::Approx(100));
  CHECK(b.surface[0] == 1);
  CHECK(b.roadZ == doctest::Approx(b.pos.z - 0.4f).epsilon(0.01));
}

TEST_CASE("the nose pitching down hard is logged with its direction") {
  Drive d;
  d.run(1, [](double) { return 0.f; }, none);
  d.run(0.08, [](double) { return 0.f; }, [](double) { return -60.f * 3.14159265f / 180.f; });  // 60 deg/s nose down
  d.run(1, [](double) { return 0.f; }, none);
  REQUIRE(d.got.size() == 1);
  CHECK(d.got[0].noseDegS <= -kBumpNoseDegS);
}

TEST_CASE("slow driving logs nothing (kerbs, parking)") {
  Drive d;
  d.kmh = 20;
  d.run(1, [](double) { return 0.f; }, none);
  d.run(0.05, [](double) { return -2.f; }, none);
  d.run(1, [](double) { return 0.f; }, none);
  CHECK(d.got.empty());
}

TEST_CASE("jolts close together are one line; a second spot later is another") {
  Drive d;
  auto jolt = [&] {
    d.run(0.05, [](double) { return -1.5f; }, none);
    d.run(0.3, [](double) { return 0.f; }, none);
  };
  d.run(1, none, none);
  jolt();
  jolt();  // 0.35 s later: the same rough spot (three potholes in a row are one line, maybe two)
  d.run(2, none, none);
  jolt();
  d.run(1, none, none);
  CHECK(d.got.size() == 2);
}

TEST_CASE("two bumps less than a second apart: only the first is written") {
  Drive d;
  d.run(1, none, none);
  d.run(0.05, [](double) { return -1.5f; }, none);
  d.run(0.65, none, none);  // over (quiet for a while), then 0.7 s after the first one ...
  d.run(0.05, [](double) { return -1.5f; }, none);  // ... another
  d.run(1, none, none);
  CHECK(d.got.size() == 1);
}

TEST_CASE("a teleport (the car put somewhere else) isn't a bump") {
  Drive d;
  d.run(1, [](double) { return 0.f; }, none);
  d.pos = {d.pos.x + 500, d.pos.y, d.pos.z + 30};  // moved far away in one frame ...
  d.run(0.05, [](double) { return -3.f; }, none);   // ... and falling onto the road there
  d.run(1, [](double) { return 0.f; }, none);
  // the fall after the teleport counts only once there's history at the new place: a drop of 3 m/s is a jolt there,
  // but nothing is made of the jump itself
  for (const Bump& b : d.got) CHECK(std::fabs(b.pos.x - 600) < 1.f);
}

TEST_CASE("at most so many lines a session") {
  Drive d;
  d.run(0.5, none, none);
  for (int i = 0; i < kBumpMostPerSession + 20; i++) {
    d.run(0.05, [](double) { return -1.5f; }, none);
    d.run(1.2, none, none);
  }
  CHECK(static_cast<int>(d.got.size()) == kBumpMostPerSession);
}

TEST_CASE("the line says where, how fast, which way, how hard, what's under the wheels and where GTA's road is") {
  Bump b{};
  b.pos = {-667.04f, 2451.0f, 57.9f};
  b.speedKmh = 132;
  b.headingDeg = 235;
  b.g = -1.4f;
  b.noseDegS = -65;
  b.roadZ = 57.45f;
  const uint8_t s[4] = {1, 1, 2, 3};
  for (int i = 0; i < 4; i++) b.surface[i] = s[i];
  std::string t = bumpText(b, true, 57.48f);
  CHECK(t.find("at -667.0, 2451.0, 57.9") != std::string::npos);
  CHECK(t.find("132 km/h") != std::string::npos);
  CHECK(t.find("heading 235") != std::string::npos);
  CHECK(t.find("dropped 1.4 g") != std::string::npos);
  CHECK(t.find("nose down 65") != std::string::npos);
  CHECK(t.find("wheels road road kerb grass") != std::string::npos);
  CHECK(t.find("GTA's road 0.03 m above AC's") != std::string::npos);
  std::string up = bumpText(Bump{{0, 0, 0}, 80, 0, 1.0f, 50, 10.f, {1, 1, 1, 1}}, false, 0);
  CHECK(up.find("kicked up 1.0 g") != std::string::npos);
  CHECK(up.find("nose up 50") != std::string::npos);
  CHECK(up.find("GTA's road") == std::string::npos);  // GTA found no ground there: nothing said
}
