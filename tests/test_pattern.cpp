#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "pattern.hpp"
#include <cmath>

TEST_CASE("parsePattern: hex bytes and ? for any byte") {
  auto p = parsePattern("f3 45 0f ? ?? 4c");
  REQUIRE(p.size() == 6);
  CHECK(p[0] == 0xf3);
  CHECK(p[2] == 0x0f);
  CHECK(p[3] == -1);
  CHECK(p[4] == -1);
  CHECK(p[5] == 0x4c);
}

TEST_CASE("parsePattern: rejects junk and a leading ?") {
  CHECK(parsePattern("f3 4").empty());
  CHECK(parsePattern("zz 00").empty());
  CHECK(parsePattern("? 00").empty());
  CHECK(parsePattern("f345").empty());
}

TEST_CASE("findPattern: finds the first match, wildcards match anything, and reads the offset in it") {
  const uint8_t code[] = {0x90, 0xf3, 0x45, 0x0f, 0x10, 0x8f, 0x00, 0x00, 0x00, 0x00, 0x4c, 0x00,  // near miss
                          0xf3, 0x45, 0x0f, 0x10, 0x8f, 0xc8, 0x08, 0x00, 0x00, 0x4c, 0x89, 0xf9, 0xcc};
  auto p = parsePattern("f3 45 0f 10 8f ? ? ? ? 4c 89 f9");
  const uint8_t* at = findPattern(code, sizeof code, p);
  REQUIRE(at == code + 12);
  CHECK(readInt32(at + 5) == 0x8c8);
}

TEST_CASE("findPattern: not there, or at the very end") {
  const uint8_t code[] = {0x01, 0x02, 0x03, 0xaa, 0xbb};
  CHECK(findPattern(code, sizeof code, parsePattern("aa bc")) == nullptr);
  CHECK(findPattern(code, sizeof code, parsePattern("aa bb")) == code + 3);
  CHECK(findPattern(code, 2, parsePattern("01 02 03")) == nullptr);
}

TEST_CASE("readInt32: little endian, negative too") {
  const uint8_t b[] = {0xfe, 0xff, 0xff, 0xff};
  CHECK(readInt32(b) == -2);
}

TEST_CASE("gtaRevShare: AC's limiter is the end of GTA's scale, scaled, kept within 0..1") {
  CHECK(gtaRevShare(4000, 8000, 1) == doctest::Approx(0.5f));
  CHECK(gtaRevShare(9000, 8000, 1) == doctest::Approx(1));
  CHECK(gtaRevShare(4000, 8000, 1.2f) == doctest::Approx(0.6f));
  CHECK(gtaRevShare(3750, 0, 1) == doctest::Approx(0.5f));  // unknown limiter: 7500
  CHECK(gtaRevShare(0, 8000, 1) == doctest::Approx(0));
}

TEST_CASE("gtaRevShare real: the rule from the rev needle test (needle from the dial's 0, last number at 0.84 / 1.0)") {
  // two cars with a 7000 dial: GTA's 0.4 / 0.6 / 0.8 / 1.0 read 3300 / 5000 / 6650 / ~8300
  CHECK(gtaRevShare(5000, 8000, 1, true) == doctest::Approx(0.6f));
  CHECK(gtaRevShare(7000, 8000, 1, true) == doctest::Approx(0.84f));  // the dial's last number
  CHECK(gtaRevShare(0, 8000, 1, true) == doctest::Approx(0));          // the needle on the dial's 0
  // two cars with a 10000 dial: 0.2 .. 1.0 read 2000 .. 10000
  CHECK(gtaRevShare(4000, 8000, 1, true, 10000) == doctest::Approx(0.4f));
  CHECK(gtaRevShare(12000, 8000, 1, true, 10000) == doctest::Approx(1.2f));  // past the end: at most 1.2
  // a car's own value, once known
  CHECK(gtaRevShare(3500, 8000, 1, true, 7000, 0.9f) == doctest::Approx(0.45f));
}

TEST_CASE("defaultNeedleAtDialEnd: from the cars measured (7000: 0.84, 8000: 0.8, 10000: 1.0)") {
  CHECK(defaultNeedleAtDialEnd(2500) == doctest::Approx(0.84f));
  CHECK(defaultNeedleAtDialEnd(7000) == doctest::Approx(0.84f));
  CHECK(defaultNeedleAtDialEnd(8000) == doctest::Approx(0.8f));
  CHECK(defaultNeedleAtDialEnd(9000) == doctest::Approx(0.9f));
  CHECK(defaultNeedleAtDialEnd(10000) == doctest::Approx(1.0f));
  CHECK(defaultNeedleAtDialEnd(13000) == doctest::Approx(1.0f));
}

TEST_CASE("knownDial: rev dials read from the cars' own dash pictures; other cars aren't known") {
  REQUIRE(knownDial("SULTAN"));
  CHECK(knownDial("SULTAN")->end == doctest::Approx(10000));
  CHECK(knownDial("sultan") == knownDial("SULTAN"));  // GTA's names come in both, Windows' ini doesn't care either
  CHECK(knownDial("BANSHEE")->end == doctest::Approx(9000));
  CHECK(knownDial("MIXER")->end == doctest::Approx(2500));  // x100, ends at 25
  // the needle's value at that number: the usual one, or the car's own where it was measured
  CHECK(knownDial("SULTAN")->needle == doctest::Approx(1.0f));
  CHECK(knownDial("PICADOR")->end == doctest::Approx(5000));
  CHECK(knownDial("PICADOR")->needle == doctest::Approx(0.86f));
  // not known: still asked. A name that only starts the same isn't that car.
  CHECK(knownDial("ADDER") == nullptr);
  CHECK(knownDial("BLISTA9") == nullptr);
  CHECK(knownDial("SULT") == nullptr);
  CHECK(knownDial("") == nullptr);
  CHECK(knownDial("BURRITO") == nullptr);  // one name for vans with two different dials
}

TEST_CASE("revFixStep: GTA pulling the rpm down while driving is made up for; standing still nothing changes") {
  // standing still the value holds: no fix
  CHECK(revFixStep(0, 0.5f, 0.5f, 0.5f) == doctest::Approx(0));
  // GTA takes 0.1 off every frame: the fix grows until the dial shows what it should
  float fix = 0, want = 0.6f;
  for (int i = 0; i < 60; i++) {
    float wrote = want + fix;
    fix = revFixStep(fix, want, wrote - 0.1f, wrote);
  }
  CHECK(fix == doctest::Approx(0.1f).epsilon(0.01));
  // and goes again once GTA lets go
  for (int i = 0; i < 60; i++) fix = revFixStep(fix, want, want + fix, want + fix);
  CHECK(std::fabs(fix) < 0.01f);
  // GTA ignoring it altogether: it stops at its limit
  fix = 0;
  for (int i = 0; i < 200; i++) fix = revFixStep(fix, 0.6f, 0.2f, 0.6f + fix);
  CHECK(fix == doctest::Approx(0.4f));
  CHECK(revFixStep(0.2f, -1, 0.5f, 0.5f) == doctest::Approx(0.2f));  // nothing wanted: unchanged
}

TEST_CASE("plausibleVehicleOffset") {
  CHECK(plausibleVehicleOffset(0x8c8));
  CHECK_FALSE(plausibleVehicleOffset(0));
  CHECK_FALSE(plausibleVehicleOffset(0x8c9));
  CHECK_FALSE(plausibleVehicleOffset(0x40000));
}

#include "steer_scan.hpp"
TEST_CASE("SteerScan: the slot holding a front wheel's angle stands out; a stuck one shows standing still") {
  SteerScan s;
  s.reset(1, 4);
  for (int f = 0; f < 400; f++) {
    float asked = 0.5f * std::sin(f * 0.05f);
    bool moving = f >= 200;
    for (int w = 0; w < 4; w++)
      for (int k = 0; k < SteerScan::kSlots; k++) {
        float v = k * 0.01f;                                         // most slots: something else, not changing
        if (k == 111 && w < 2) v = moving ? 0.8f * asked : 0.02f;    // front wheels' angle: stuck standing still
        if (k == 7) v = std::cos(f * 0.31f);                         // noise
        s.add(0, w, k, asked, v, moving);
      }
    s.frameDone(moving);
  }
  auto hits = s.best(true, 0.9, 4);
  REQUIRE(hits.size() == 2);                       // both front wheels, nothing else
  CHECK(hits[0].slot == 111);
  CHECK(hits[0].slope == doctest::Approx(0.8).epsilon(0.01));
  CHECK(s.at(0, 0, 111, false).corr == doctest::Approx(0));  // standing still it doesn't move
  CHECK(s.samples(true) == 200);
}
