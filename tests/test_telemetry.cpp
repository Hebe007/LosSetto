#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "telemetry.hpp"

static void drawTelemetry(Telemetry& t, Canvas& c, const LinkFrame& f, TelemetryOptions o = {}) { t.draw(c, f, o); }

struct FakeCanvas : Canvas {
  struct R { float cx, cy, w, h; int r, g, b, a; };
  std::vector<R> rects;
  std::vector<std::string> labels;
  void rect(float cx, float cy, float w, float h, int r, int g, int b, int a) override { rects.push_back({cx, cy, w, h, r, g, b, a}); }
  void label(float, float, const std::string& s, float) override { labels.push_back(s); }
  bool has(const std::string& s) const { for (auto& l : labels) if (l == s) return true; return false; }
};

static LinkFrame frame() {
  LinkFrame f;
  f.gear = 3; f.speedKmh = 88; f.rpm = 7200; f.rpmLimiter = 7500;
  f.gas = 1; f.brake = 0;
  float temps[4] = {50, 85, 108, 130};
  for (int i = 0; i < 4; i++) { f.tyreTempC[i] = temps[i]; f.tyrePsi[i] = 27.5f; f.tyreWear[i] = 0.1f; }
  f.fuel = 30; f.maxFuel = 60; f.absActive = true;
  return f;
}

TEST_CASE("telemetry shows gear, speed, rpm, tyres, fuel and lights") {
  FakeCanvas c;
  Telemetry t;
  drawTelemetry(t, c, frame());
  CHECK(c.has("3"));
  CHECK(c.has("88"));
  CHECK(c.has("7200 rpm"));
  CHECK(c.has("ABS"));
  CHECK_FALSE(c.has("TC"));
  CHECK(c.has("85 C  27.5 psi"));
  CHECK(c.has("90%"));  // 10% worn
  CHECK(c.has("fuel 30.0 L"));
}

TEST_CASE("rpm near the limit is yellow then red; tyre colours by temperature; flat tyres shown") {
  CHECK(rpmColour(0.5f).g > 200);
  CHECK(rpmColour(0.9f).r == 255);
  CHECK(rpmColour(0.97f).g < 50);
  CHECK(tyreColour(40).b > 200);      // cold: blue
  CHECK(tyreColour(85).g > 200);      // working: green
  CHECK(tyreColour(135).r > 200);     // hot: red
  LinkFrame f = frame();
  f.tyresBlown = 2;
  FakeCanvas c;
  Telemetry t;
  drawTelemetry(t, c, f);
  CHECK(c.has("FLAT"));
  f.gear = -1;
  FakeCanvas c2;
  drawTelemetry(t, c2, f);
  CHECK(c2.has("R"));
}

TEST_CASE("throttle/brake graph: the last seconds, newest on the right, full throttle at the top") {
  Telemetry t;
  for (int i = 0; i <= 200; i++) t.sample(i * 0.02, i < 100 ? 1.f : 0.f, i < 100 ? 0.f : 0.5f);  // 4 s
  FakeCanvas c;
  TelemetryOptions o;
  t.draw(c, frame(), o);
  // graph dots are the small 0.0022-wide rects; green = throttle
  float newestGreenX = -1, oldestGreenX = 2, topGreenY = 2, bottomGreenY = -1;
  for (auto& r : c.rects) {
    if (r.h > 0.003f * o.size || r.g != 220) continue;  // the across pieces of the throttle line
    newestGreenX = std::max(newestGreenX, r.cx);
    oldestGreenX = std::min(oldestGreenX, r.cx);
    topGreenY = std::min(topGreenY, r.cy);
    bottomGreenY = std::max(bottomGreenY, r.cy);
  }
  CHECK(newestGreenX > oldestGreenX);
  CHECK(topGreenY < bottomGreenY);  // full throttle earlier is higher up than zero throttle now
}

TEST_CASE("the panel leaves GTA's rectangles to others: few of them, also with both pedals moving all the time") {
  // Other menus sometimes lost their backdrop (not their text). Likely GTA draws only so many rectangles a frame for
  // all scripts together, and ours alone was at 250-1000. 25 Dec.
  Telemetry t;
  for (int i = 0; i <= 600; i++)
    t.sample(i / 60.0, 0.5f + 0.5f * std::sin(i * 0.31f), 0.5f + 0.5f * std::cos(i * 0.23f));
  FakeCanvas c;
  t.draw(c, frame(), {});
  CHECK(c.rects.size() < 150);
  Telemetry flat;  // foot down on a straight
  for (int i = 0; i <= 600; i++) flat.sample(i / 60.0, 1.f, 0.f);
  FakeCanvas c2;
  flat.draw(c2, frame(), {});
  CHECK(c2.rects.size() < 25);
}

TEST_CASE("throttle/brake graph: quick stabs at the throttle stay a thin, joined-up line (26 Dec: \"the throttle lines are really thick\")") {
  Telemetry t;
  for (int i = 0; i <= 600; i++) t.sample(i / 60.0, 0.5f + 0.5f * std::sin(i * 0.27f), 0.f);  // 2.6 stabs a second
  FakeCanvas c;
  TelemetryOptions o;
  t.draw(c, frame(), o);
  std::vector<FakeCanvas::R> green;
  for (auto& r : c.rects) if (r.g == 220) green.push_back(r);
  REQUIRE(green.size() > 20);
  std::sort(green.begin(), green.end(), [](auto& a, auto& b) { return a.cx < b.cx; });
  float top = 2, bottom = -1;
  for (size_t i = 0; i < green.size(); i++) {
    auto& r = green[i];
    CAPTURE(i);
    CHECK((r.w <= 0.0024f * o.size || r.h <= 0.0038f * o.size));  // as thin as the line, one way or the other
    top = std::min(top, r.cy - r.h / 2);
    bottom = std::max(bottom, r.cy + r.h / 2);
    if (!i) continue;
    auto& q = green[i - 1];
    CHECK(r.cx - r.w / 2 <= q.cx + q.w / 2 + 1e-4f);              // and it goes on where the one before ended
    CHECK(std::fabs(r.cy - q.cy) <= (r.h + q.h) / 2 + 1e-4f);
  }
  CHECK(bottom - top > 0.95f * 0.05f * o.size);                   // all the way up and down
}

TEST_CASE("throttle/brake graph: after a pause the line starts afresh, no block across the gap") {
  Telemetry t;
  for (int i = 0; i <= 120; i++) t.sample(i / 60.0, 0.f, 0.f);
  for (int i = 0; i <= 30; i++) t.sample(3.0 + i / 60.0, 1.f, 0.f);  // a second later, foot down
  FakeCanvas c;
  TelemetryOptions o;
  t.draw(c, frame(), o);
  for (auto& r : c.rects) if (r.g == 220) CHECK((r.w <= 0.0024f * o.size || r.h <= 0.0038f * o.size));
}

TEST_CASE("throttle/brake graph: a short stab at the brake still shows at its full height, and the line has no gaps") {
  Telemetry t;
  for (int i = 0; i <= 240; i++) t.sample(i / 60.0, 1.f, i == 130 ? 1.f : 0.f);  // one frame
  FakeCanvas c;
  TelemetryOptions o;
  t.draw(c, frame(), o);
  float top = 2, left = 2, right = -1, covered = 0;
  for (auto& r : c.rects) {
    if (r.g == 40 && r.r == 240) top = std::min(top, r.cy - r.h / 2);
    if (r.g != 220) continue;
    left = std::min(left, r.cx - r.w / 2); right = std::max(right, r.cx + r.w / 2); covered += r.w;
  }
  float graphTop = o.y + (0.125f - 0.33f / 2) * o.size;
  CHECK(top == doctest::Approx(graphTop).epsilon(0.01));
  CHECK(right - left > 0.95f * 0.18f * o.size);  // the whole graph's width ...
  CHECK(covered >= 0.99f * (right - left));      // ... without holes
}

TEST_CASE("telemetry size and position") {
  Telemetry t;
  FakeCanvas small, big;
  TelemetryOptions a, b;
  a.size = 0.5f; b.size = 1.0f; b.x = 0.2f;
  t.draw(small, frame(), a);
  t.draw(big, frame(), b);
  CHECK(small.rects[0].w == doctest::Approx(big.rects[0].w / 2));  // the background
  CHECK(big.rects[0].cx == doctest::Approx(0.2f));
}
