#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "link_math.hpp"
#include <cmath>

static void checkVec(Vec3 a, Vec3 b, float eps = 1e-4f) {
  CHECK(a.x == doctest::Approx(b.x).epsilon(eps));
  CHECK(a.y == doctest::Approx(b.y).epsilon(eps));
  CHECK(a.z == doctest::Approx(b.z).epsilon(eps));
}
static float len(Vec3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

static float length2(Vec3 v) { return v.x * v.x + v.y * v.y + v.z * v.z; }

TEST_CASE("acToGta maps axes") { checkVec(acToGta({1, 2, 3}), {1, -3, 2}); }

TEST_CASE("gtaToAc inverts acToGta") {
  for (Vec3 v : {Vec3{1.5f, -2, 7}, Vec3{-300, 12.25f, 0.5f}, Vec3{0, 0, -9}})
    checkVec(gtaToAc(acToGta(v)), v);
}

TEST_CASE("basis to quat: GTA north/up is identity") {
  Quat q = acBasisToGtaQuat(gtaToAc({0, 1, 0}), gtaToAc({0, 0, 1}));
  CHECK(std::fabs(q.w) == doctest::Approx(1).epsilon(1e-4));
  CHECK(q.x == doctest::Approx(0).epsilon(1e-4));
  CHECK(q.y == doctest::Approx(0).epsilon(1e-4));
  CHECK(q.z == doctest::Approx(0).epsilon(1e-4));
}

TEST_CASE("basis to quat: facing GTA +X is yaw -90 about Z") {
  Quat q = acBasisToGtaQuat(gtaToAc({1, 0, 0}), gtaToAc({0, 0, 1}));
  float s = q.w < 0 ? -1.f : 1.f;  // q and -q are the same rotation
  CHECK(s * q.x == doctest::Approx(0).epsilon(1e-4));
  CHECK(s * q.y == doctest::Approx(0).epsilon(1e-4));
  CHECK(s * q.z == doctest::Approx(-0.70710678f).epsilon(1e-4));
  CHECK(s * q.w == doctest::Approx(0.70710678f).epsilon(1e-4));
}

TEST_CASE("predict moves by velocity and clamps age") {
  Pose p{{0, 0, 0}, {0, 0, 0, 1}, {10, 0, 0}, {0, 0, 0}};
  CHECK(predict(p, 0.02f).pos.x == doctest::Approx(0.2f));
  CHECK(predict(p, 0.5f).pos.x == doctest::Approx(0.5f));
  CHECK(predict(p, -1.f).pos.x == doctest::Approx(0.f));
}

TEST_CASE("predict rotates by angular velocity") {
  Pose p{{0, 0, 0}, {0, 0, 0, 1}, {0, 0, 0}, {0, 0, 10}};  // 10 rad/s yaw
  Quat q = predict(p, 0.05f).rot;                          // 0.5 rad
  CHECK(q.z == doctest::Approx(std::sin(0.25f)).epsilon(1e-3));
  CHECK(q.w == doctest::Approx(std::cos(0.25f)).epsilon(1e-3));
}

TEST_CASE("hitImpulse ignores gravity-only change") {
  float dt = 1.f / 60;
  CHECK_FALSE(hitImpulse({0, 0, 0}, {0, 0, -kGravity * dt}, dt, 1200, {0, 0, 0}, 10).has_value());
  CHECK_FALSE(hitImpulse({0, 0, 0}, {0.3f, 0, -kGravity * dt}, dt, 1200, {0, 0, 0}, 10).has_value());
}

TEST_CASE("hitImpulse converts a real hit to AC space") {
  float dt = 1.f / 60;
  auto h = hitImpulse({10, 0, 0}, {7, 0, -kGravity * dt}, dt, 1200, {1, 2, 3}, 10);
  REQUIRE(h.has_value());
  checkVec(h->impulse, gtaToAc({-3600, 0, 0}));
  checkVec(h->point, gtaToAc({1, 2, 3}));
}

TEST_CASE("hitImpulse clamps huge hits") {
  float dt = 1.f / 60;
  auto h = hitImpulse({0, 0, 0}, {0, 100, -kGravity * dt}, dt, 1200, {0, 0, 0}, 10);
  REQUIRE(h.has_value());
  CHECK(len(h->impulse) == doctest::Approx(30.f * 1200));
}

TEST_CASE("hitImpulse is quiet right after a reset") {
  float dt = 1.f / 60;
  CHECK_FALSE(hitImpulse({10, 0, 0}, {0, 0, 0}, dt, 1200, {0, 0, 0}, 0.2f).has_value());
}

TEST_CASE("isOffSurface threshold 5 m") {
  CHECK(isOffSurface(-10, 0));
  CHECK_FALSE(isOffSurface(-4, 0));
}

TEST_CASE("hitImpulse: resting on the ground during a long frame is not a hit") {
  float dt = 0.1f;  // 100 ms hitch; ground support cancels GTA's gravity step
  CHECK_FALSE(hitImpulse({5, 0, 0}, {5, 0, 0}, dt, 1500, {0, 0, 0}, 10).has_value());
}

TEST_CASE("hitImpulse: a real upward knock still counts") {
  float dt = 1.f / 60;
  auto h = hitImpulse({0, 0, 0}, {0, 0, 2}, dt, 1000, {0, 0, 0}, 10);
  REQUIRE(h.has_value());
  checkVec(h->impulse, gtaToAc({0, 0, 2000}));
}

TEST_CASE("angularVelocity recovers a yaw rate from two orientations") {
  Quat a{0, 0, 0, 1};
  Quat b{0, 0, std::sin(0.05f), std::cos(0.05f)};  // 0.1 rad about Z
  Vec3 w = angularVelocity(a, b, 0.01f);           // over 10 ms -> 10 rad/s
  checkVec(w, {0, 0, 10}, 1e-3f);
  Quat negB{-b.x, -b.y, -b.z, -b.w};               // same rotation, other hemisphere
  checkVec(angularVelocity(a, negB, 0.01f), {0, 0, 10}, 1e-3f);
  checkVec(angularVelocity(a, a, 0.01f), {0, 0, 0});
}

TEST_CASE("gtaHeadingDeg: 0 north, 90 west, 270 east") {
  CHECK(gtaHeadingDeg({0, 1, 0}) == doctest::Approx(0).epsilon(1e-4));
  CHECK(gtaHeadingDeg({-1, 0, 0}) == doctest::Approx(90).epsilon(1e-4));
  CHECK(gtaHeadingDeg({1, 0, 0}) == doctest::Approx(270).epsilon(1e-4));
}

TEST_CASE("validBasis rejects zeroed or parallel vectors") {
  CHECK(validBasis({0, 0, 1}, {0, 1, 0}));
  CHECK_FALSE(validBasis({0, 0, 0}, {0, 1, 0}));
  CHECK_FALSE(validBasis({0, 1, 0}, {0, 1, 0}));
}

TEST_CASE("rotate turns a vector by a quaternion") {
  Quat yaw90{0, 0, std::sin(0.785398f), std::cos(0.785398f)};  // +90 deg about Z
  checkVec(rotate(yaw90, {0, 1, 0}), {-1, 0, 0}, 1e-4f);
  checkVec(rotate({0, 0, 0, 1}, {0, 0, 1}), {0, 0, 1});
}

TEST_CASE("followVelocity: drives toward the target, snaps when far behind") {
  Follow f = followVelocity({10, 0, 0}, {9.5f, 0, 0}, {20, 0, 0}, 10.f, 2.f);
  CHECK_FALSE(f.snap);
  checkVec(f.vel, {25, 0, 0});  // 20 m/s plus 0.5 m error * 10 /s
  CHECK(followVelocity({10, 0, 0}, {5, 0, 0}, {0, 0, 0}, 10.f, 2.f).snap);
}

TEST_CASE("calmCatchUp: free again after rubbing along a car, GTA's car doesn't sprint after AC's (26 Dec: \"a speed boost\")") {
  // 13 m/s, left 0.8 m behind while scraping: followVelocity asks for 8 m/s more (75 instead of 47 km/h)
  Vec3 ac{0, 13, 0};
  Follow f = followVelocity({0, 0.8f, 0}, {0, 0, 0}, ac, 10.f, 2.f);
  REQUIRE(f.vel.y == doctest::Approx(21));
  bool calm = true;
  Vec3 v = calmCatchUp(f.vel, ac, {0, 0, 0}, calm);
  CHECK(v.y > 13.5f);   // it does catch up ...
  CHECK(v.y < 14.3f);   // ... but you don't see it
  CHECK(calm);          // not there yet
  // still held by the other car: as much more as it takes from us (a crash or a shove works as before)
  v = calmCatchUp(f.vel, ac, {0, 9, 0}, calm);
  CHECK(v.y == doctest::Approx(21));
  // sideways and slowing down stay as they are
  v = calmCatchUp({2, 11, 0.5f}, ac, {0, 0, 0}, calm);
  checkVec(v, {2, 11, 0.5f});
  CHECK_FALSE(calm);    // caught up: back to following closely
}

TEST_CASE("calmCatchUp: the whole way - the distance is made up within two seconds, never more than 6 km/h too fast") {
  for (float speed : {5.f, 13.f, 47.f}) {
    float behind = 1.f, most = 0;
    bool calm = true;
    int n = 0;
    for (; calm && n < 600; n++) {
      Vec3 ac{0, speed, 0};
      Vec3 v = calmCatchUp({0, speed + 10 * behind, 0}, ac, {0, 0, 0}, calm);
      most = std::fmax(most, v.y - speed);
      behind -= (v.y - speed) / 60;
    }
    CAPTURE(speed);
    CHECK(n < 120);
    CHECK(most < 0.05f * speed + 0.6f);
    CHECK(behind < 0.3f);
  }
}

TEST_CASE("scraping past a car going your way never leaves you faster than you came (26 Dec: \"a small boost\")") {
  // past slower traffic, some throttle: the scrape costs AC's car 0.7 m/s, the other car holds GTA's back for half a
  // second; then free again
  for (float speed : {14.f, 28.f, 45.f}) {
    CAPTURE(speed);
    float ac = speed - 0.7f, behind = 0, freeMost = 0, cmd = ac, shown = ac;
    bool calm = false;
    int n = 0;
    for (; n < 400; n++) {
      bool touching = n < 30;
      if (touching) calm = true;
      ac += 0.5f / 60;
      float follow = ac + 10 * behind;
      cmd = calm ? calmCatchUp({0, follow, 0}, {0, ac, 0}, {0, cmd - shown, 0}, calm, true).y : follow;
      shown = cmd - (touching ? 5.f : 0.f);
      behind += (ac - shown) / 60;
      if (n > 30) freeMost = std::fmax(freeMost, shown - ac);  // (30: still told to push against the other car)
      if (n > 30 && n < 45) CHECK(shown < speed + 0.2f);  // no faster than before the scrape
      if (n > 30 && !calm) break;
    }
    CHECK(freeMost < 0.35f);  // 1 km/h faster than AC: you don't see it
    CHECK(n < 200);           // ... and caught up within three seconds
    CHECK(behind < 0.1f);
  }
}

TEST_CASE("scrapeSameWay: only side along side with a car going your way") {
  Vec3 v{0, 25, 0};
  CHECK(scrapeSameWay(v, {0, 15, 0}, {1, 0, 0}));
  CHECK(scrapeSameWay(v, {1, 32, 0}, {-0.98f, 0.17f, 0}));      // passed by a faster one, a bit askew
  CHECK_FALSE(scrapeSameWay(v, {0, -15, 0}, {1, 0, 0}));        // oncoming
  CHECK_FALSE(scrapeSameWay(v, {0, 0, 0}, {1, 0, 0}));          // parked
  CHECK_FALSE(scrapeSameWay(v, {12, 2, 0}, {-1, 0, 0}));        // crossing: a T-bone
  CHECK_FALSE(scrapeSameWay(v, {0, 15, 0}, {0, -1, 0}));        // into its rear, or rammed from behind
  CHECK_FALSE(scrapeSameWay(v, {0, 15, 0}, {0.7f, -0.7f, 0}));  // its corner
  CHECK_FALSE(scrapeSameWay(v, {0, 15, 0}, {0, 0, 0}));         // a pedestrian or an object: no body known
  CHECK_FALSE(scrapeSameWay({0, 1, 0}, {0, 1, 0}, {1, 0, 0}));  // (nearly) standing still
}

TEST_CASE("steerInputValue: 0.5 centre, 0 full left, 1 full right") {
  CHECK(steerInputValue(0.f) == doctest::Approx(0.5f));
  CHECK(steerInputValue(1.f) == doctest::Approx(0.f));   // bias +1 = full left
  CHECK(steerInputValue(-1.f) == doctest::Approx(1.f));
}

TEST_CASE("collisionDv: into a parked car of the same weight at 20 m/s loses about 60% of the speed") {
  // we go +x at 20 m/s; GTA pushed us back (-x); the other car (same mass) now moves +x at 5 m/s
  Vec3 dv = collisionDv({20, 0, 0}, {15, 0, 0}, {5, 0, 0}, 1300, 1300, {-1, 0, 0});
  // other before = 5 + (-5) = 0 (parked); closing 20; dv = 1.2 * 20 * 0.5 = 12 back (restitution 0.2)
  CHECK(dv.x == doctest::Approx(-12.f));
  CHECK(dv.y == doctest::Approx(0));
}

TEST_CASE("collisionDv: a heavy truck stops you more, a pedestrian barely") {
  Vec3 truck = collisionDv({20, 0, 0}, {15, 0, 0}, {0.7f, 0, 0}, 1300, 9000, {-1, 0, 0});
  Vec3 ped = collisionDv({20, 0, 0}, {19.9f, 0, 0}, {12, 0, 0}, 1300, 80, {-1, 0, 0});
  CHECK(-truck.x > 18.f);
  CHECK(-ped.x < 3.f);
}

TEST_CASE("collisionDv: already moving apart, or GTA pressing us back again, gives nothing") {
  // a second frame of the same contact: we're already slower than the other car
  CHECK(length2(collisionDv({8, 0, 0}, {6, 0, 0}, {12, 0, 0}, 1300, 1300, {-1, 0, 0})) == doctest::Approx(0));
}

TEST_CASE("collisionDv: hit from the side by a car is a push sideways, never up") {
  // standing still; a car at 15 m/s from -y hits us; GTA pushed us +y and a bit up
  Vec3 dv = collisionDv({0, 0, 0}, {0, 4, 1}, {0, 11, 0}, 1300, 1500, {0, 1, 0});
  CHECK(dv.y > 5.f);
  CHECK(dv.z == doctest::Approx(0));
}

TEST_CASE("contactOnBox: a car hitting our rear right lands on the right side near the rear, a head-on one on the nose") {
  Quat q{0, 0, 0, 1};  // facing +y (north)
  Vec3 half{0.9f, 2.2f, 0.7f};
  Vec3 corner = contactOnBox({0, 0, 0}, q, half, {3, -6, 0});
  CHECK(corner.x == doctest::Approx(0.9f));  // right side, towards the rear
  CHECK(corner.y < -1.5f);
  Vec3 nose = contactOnBox({10, 0, 0}, q, half, {10, 30, 0});
  CHECK(nose.x == doctest::Approx(10));
  CHECK(nose.y == doctest::Approx(2.2f));
  // turned 90 degrees (facing west): the side of the car faces north
  Quat west{0, 0, std::sin(0.785398f), std::cos(0.785398f)};
  Vec3 side = contactOnBox({0, 0, 0}, west, half, {0, 10, 0});
  CHECK(side.y == doctest::Approx(0.9f).epsilon(0.01));
}

TEST_CASE("touchPoint: where two cars really touch, not on the line between their middles (26 Dec: corners dragged you in)") {
  Vec3 half{1.0f, 2.3f, 0.7f};
  Quat north{0, 0, 0, 1};
  auto turned = [](float deg) { float h = deg * 0.0087266f; return Quat{0, 0, std::sin(h), std::cos(h)}; };
  // side by side, its middle 2 m behind yours: the middle of the stretch where the sides touch
  Vec3 side = touchPoint({0, 0, 0}, north, half, {1.9f, -2, 0}, north, half);
  CHECK(side.x == doctest::Approx(0.95f).epsilon(0.05));
  CHECK(side.y == doctest::Approx(-1.f).epsilon(0.05));
  // your nose 20 degrees into it and your middle 1 m past its middle: its front corner sits in your door, ahead of
  // your middle - the line between the middles said behind it
  Vec3 half2 = half, other{2.1f, -1.f, 0};
  Quat in = turned(-20);
  Vec3 at = touchPoint({0, 0, 0}, in, half, other, north, half2);
  Vec3 fw = rotate(in, {0, 1, 0}), rt = rotate(in, {1, 0, 0});
  CHECK(at.x * fw.x + at.y * fw.y > 0.4f);
  CHECK(at.x * rt.x + at.y * rt.y > 0.7f);
  Vec3 old = contactOnBox({0, 0, 0}, in, half, other);
  CHECK(old.x * fw.x + old.y * fw.y < 0);
  // boxes that don't overlap: as before
  Vec3 apart = touchPoint({0, 0, 0}, north, half, {3, -6, 0}, north, half);
  Vec3 was = contactOnBox({0, 0, 0}, north, half, {3, -6, 0});
  CHECK(apart.x == doctest::Approx(was.x));
  CHECK(apart.y == doctest::Approx(was.y));
  // on a slope the point stays in the car's own plane, at its middle's height there
  float r = std::sin(0.1f), c = std::cos(0.1f);
  Vec3 up = touchPoint({5, 5, 20}, {r, 0, 0, c}, half, {6.9f, 5, 20}, {r, 0, 0, c}, half);
  CHECK(up.z == doctest::Approx(20).epsilon(0.01));
}

TEST_CASE("hitPoint: past a car's corner the hit doesn't swing your nose into it (26 Dec: \"it catches on the corner\")") {
  // you scrape past a standing car on your right, nose a little towards it; your middle is already past its middle
  Vec3 half{1.0f, 2.3f, 0.7f};
  Quat north{0, 0, 0, 1};
  for (float deg : {8.f, 15.f, 25.f})
    for (float past : {1.0f, 1.5f, 2.0f}) {  // (nose 25 degrees in, only past its middle from 1 m)
      float a = -deg * 0.0174533f;
      Quat in{0, 0, std::sin(a / 2), std::cos(a / 2)};
      Vec3 v = rotate(in, {0, 12, 0}), other{1.9f + 0.4f * std::sin(-a), -past, 0};
      Vec3 push = {-1.1f, -0.7f, 0};  // off its side, with GTA's own friction in it (as the hits log shows: 55 degrees)
      auto turn = [&](Vec3 r1, float mu) {  // what it does to your turning: + = to the left, away from it
        Vec3 dv = collisionDv(v, {v.x + push.x, v.y + push.y, 0}, {0, 0, 0}, 1500, 1800, {-other.x, -other.y, 0},
                              kHitRestitution, r1, {r1.x - other.x, r1.y - other.y, 0}, mu, {0, 0, 0}, nullptr, true);
        return (r1.x * dv.y - r1.y * dv.x) * 0.6f / kYawInertiaPerKg;
      };
      float before = turn(contactOnBox({0, 0, 0}, in, half, other), 0.5f);
      float now = turn(hitPoint({0, 0, 0}, in, half, other, north, half, {0, 0, 0}),
                       scrapeFriction(0.5f, {0, 0, 0}, other, v, {0, 0, 0}));
      CAPTURE(deg);
      CAPTURE(past);
      CHECK(before < -0.5f);              // it swung you in hard
      CHECK(now > 0.5f * before);         // half of it at most
    }
}

TEST_CASE("scrapeFriction: only until you're past its middle; then GTA's own drag is enough (26 Dec: \"keeps dragging me in\")") {
  Vec3 none{0, 0, 0}, ahead{1.9f, 1.f, 0}, behind{1.9f, -1.f, 0}, north10{0, 10, 0};
  CHECK(scrapeFriction(0.5f, {0, 0, 0}, ahead, north10, none) == 0.5f);   // still coming alongside: it drags, as before
  CHECK(scrapeFriction(0.5f, {0, 0, 0}, behind, north10, none) == 0.f);   // past its middle, on the way out
  CHECK(scrapeFriction(0.5f, {0, 0, 0}, behind, {0, -10, 0}, none) == 0.5f);  // it overtakes you: it's still coming
  CHECK(scrapeFriction(0.5f, {0, 0, 0}, behind, north10, {-1, 0, 0}) == 0.5f);  // a real crash (squareNormal): as before
}

TEST_CASE("hitPoint: driving nose-first into a car stays as it was (those crashes feel right)") {
  Vec3 half{1.0f, 2.3f, 0.7f};
  Quat north{0, 0, 0, 1};
  float r = std::sqrt(0.5f);
  Quat east{0, 0, -r, r};
  Vec3 other{0.8f, 3.2f, 0}, square = squareNormal({0, 0, 0}, north, half, other, east, half, {0, 15, 0});
  REQUIRE(std::hypot(square.x, square.y) > 0.5f);
  Vec3 was = contactOnBox({0, 0, 0}, north, half, other), is = hitPoint({0, 0, 0}, north, half, other, east, half, square);
  CHECK(is.x == doctest::Approx(was.x));
  CHECK(is.y == doctest::Approx(was.y));
}

TEST_CASE("hitPoint: a car driving into your side or tail turns you where it hits (26 Dec: \"them hitting me feels a lot less nice\")") {
  // its nose comes from the right into your rear quarter, 1.6 m behind your middle
  Vec3 half{1.0f, 2.3f, 0.7f};
  Quat north{0, 0, 0, 1};
  float r = std::sqrt(0.5f);
  Quat west{0, 0, r, r};
  Vec3 other{3.15f, -1.6f, 0}, square = squareNormal({0, 0, 0}, north, half, other, west, half, {15, 0, 0});
  REQUIRE(square.x < -0.5f);  // pushed to the left, off your side
  Vec3 was = contactOnBox({0, 0, 0}, north, half, other), is = hitPoint({0, 0, 0}, north, half, other, west, half, square);
  CHECK(was.y > -0.6f);  // it counted almost at your middle: a push, hardly a turn
  CHECK(is.y < -1.2f);   // now where its nose is
  CHECK(is.x > 0.8f);
}

TEST_CASE("otherResponse: a T-bone shoves the other car sideways and spins it; GTA's own push isn't given twice") {
  // we (1300 kg) hit a parked car's side (2250 effective, 1500 real) going +y; collisionDv took 8 m/s off us
  Vec3 ourDv{0, -8, 0};
  OtherPush p = otherResponse(ourDv, {0, -1, 0}, 1300, 2250, 1500, {0.6f, 0, 0}, {0, 1, 0}, 1);
  // target: 8 * 1300/2250 = 4.62 m/s along +y; GTA gave 1 * 0.578 = 0.58 already
  CHECK(p.dv.y == doctest::Approx(4.62f - 0.578f).epsilon(0.01));
  CHECK(p.dv.x == doctest::Approx(0));
  CHECK(std::fabs(p.spin) > 0.5f);  // hit 0.6 m off its centre: it turns
  OtherPush none = otherResponse(ourDv, {0, -20, 0}, 1300, 2250, 1500, {0, 0, 0}, {0, 1, 0}, 1);
  CHECK(none.dv.y == doctest::Approx(0));  // GTA already shoved it more than enough
  OtherPush half = otherResponse(ourDv, {0, -1, 0}, 1300, 2250, 1500, {0.6f, 0, 0}, {0, 1, 0}, 0.5f);
  CHECK(half.dv.y == doctest::Approx(p.dv.y / 2));
}

TEST_CASE("collisionDv: a violent shove from GTA's physics on the first frame doesn't make a huge hit") {
  // we go 10 m/s; the other car is parked; GTA's step threw us back 25 m/s (deep overlap) and the other 6 m/s
  Vec3 dv = collisionDv({10, 0, 0}, {-15, 0, 0}, {6, 0, 0}, 1300, 1300, {-1, 0, 0});
  // closing can be at most 10 + 6 + 1 = 17 m/s, not 10 - (6 - 25) = 29: dv <= 1.35 * 17 / 2
  CHECK(-dv.x <= 1.35f * 17 / 2 + 0.01f);
  CHECK(-dv.x > 5.f);
}

TEST_CASE("collisionDv: a glancing hit at a corner pushes far less than one through both centres") {
  // oncoming car side-swipes our front corner: closing 10 m/s sideways
  Vec3 centre = collisionDv({0, 30, 0}, {-1, 30, 0}, {0, -30, 0}, 1300, 2250, {-1, 0, 0});
  Vec3 corner = collisionDv({0, 30, 0}, {-1, 30, 0}, {0, -30, 0}, 1300, 2250, {-1, 0, 0}, kHitRestitution,
                            {-0.9f, 2.2f, 0}, {0.9f, -2.2f, 0});
  CHECK(std::fabs(corner.x) < 0.6f * std::fabs(centre.x));
  CHECK(std::fabs(corner.x) > 0.1f * std::fabs(centre.x));
  // straight through both centres: the same as without arms
  Vec3 straight = collisionDv({20, 0, 0}, {15, 0, 0}, {5, 0, 0}, 1300, 1300, {-1, 0, 0}, kHitRestitution,
                              {2.2f, 0, 0}, {-2.2f, 0, 0});
  CHECK(straight.x == doctest::Approx(-12.f));
}

TEST_CASE("collisionDv: catching an oncoming car's corner hooks you in (round 23: it gave a speed boost)") {
  // head-on, offset: you north at 15, it south at 15, touching corners; GTA pushed you back and to the side
  auto hit = [](Vec3 other, float mu) {
    return collisionDv({0, 15, 0}, {1.5f, 13.5f, 0}, other, 1400, 1500, {1, -1, 0}, kHitRestitution, {0.9f, 2.2f, 0},
                       {0.9f, 2.2f, 0}, mu, {0, 0, 0}, nullptr, true);
  };
  // coming the other way, corners snag like metal does (0.8) whatever the scrape setting
  Vec3 light = hit({0, -15, 0}, 0.3f), hooked = hit({0, -15, 0}, 0.8f);
  CHECK(light.x == doctest::Approx(hooked.x));
  CHECK(light.y == doctest::Approx(hooked.y));
  CHECK(light.y < -4.f);  // you lose a good part of your speed (it was 3.4 with the scrape setting): no boost
  // the same way, touching beside you (a scrape alongside): the scrape setting as it is
  auto beside = [](float mu) {
    return collisionDv({0, 15, 0}, {1.5f, 13.5f, 0}, {0, 5, 0}, 1400, 1500, {1, -1, 0}, kHitRestitution,
                       {0.9f, 0.4f, 0}, {-0.9f, 0.4f, 0}, mu, {0, 0, 0}, nullptr, true);
  };
  CHECK(beside(0.3f).y != doctest::Approx(beside(0.8f).y));
}

TEST_CASE("outwardPush: a corner hit never pulls you into the other car (25 Dec: nose and tail corners sucked you in)") {
  Vec3 half{0.9f, 2.2f, 0.7f};
  Quat north{0, 0, 0, 1};
  for (float s : {1.f, -1.f}) {  // your nose's, your tail's right corner at its corner
    Vec3 other{1.7f, s * 4.3f, 0};
    for (int a = 0; a < 360; a += 5) {
      float th = a * 3.14159265f / 180;
      Vec3 p = outwardPush({1.5f * std::cos(th), 1.5f * std::sin(th), 0.2f}, {0, 0, 0}, north, half, other, north, half);
      CHECK(p.x <= 1e-4f);      // never to the right, where the other car is
      CHECK(p.y * s <= 1e-4f);  // nor towards it along the road
      CHECK(std::hypot(p.x, p.y) == doctest::Approx(1.5f));  // as hard as GTA's
      CHECK(p.z == doctest::Approx(0.2f));
      for (float vo : {-20.f, 0.f, 10.f, 18.f}) {
        Vec3 dv = collisionDv({0, 25, 0}, {p.x, 25 + p.y, 0}, {0, vo, 0}, 1400, 1600, {-other.x, -other.y, 0},
                              kHitRestitution, {0.9f, s * 2.2f, 0}, {-0.9f, -s * 2.2f, 0}, 0.4f, {0, 0, 0}, nullptr, true);
        CHECK(dv.x <= 0.01f);
      }
    }
  }
  // a push that's fine stays as it is: into its side (T-bone), its door a bit right of your middle
  float r = std::sqrt(0.5f);
  Vec3 t = outwardPush({0.4f, -3, 0}, {0, 0, 0}, north, half, {0.6f, 3.0f, 0}, {0, 0, r, r}, half);
  CHECK(t.x == doctest::Approx(0.4f));
  CHECK(t.y == doctest::Approx(-3));
}

TEST_CASE("collisionDv: your front into a car going the same way - corners catch too (round 26: it glided past)") {
  // round 26: "the car still glides past opponent cars too much, when it scrapes as well as when it hits the
  // front". You north at 25, it north at 18 just ahead and to the right: your front right corner into its rear left
  // corner; GTA pushed you mostly sideways (left) and a little back
  auto hit = [](float mu, Vec3 r1) {
    return collisionDv({0, 25, 0}, {-1.2f, 24.5f, 0}, {0, 18, 0}, 1400, 1500, {-1, -0.3f, 0}, kHitRestitution, r1,
                       {-0.9f, -2.2f, 0}, mu, {0, 0, 0}, nullptr, true);
  };
  Vec3 front{0.9f, 2.2f, 0};
  Vec3 light = hit(0.3f, front), hooked = hit(0.8f, front);
  CHECK(light.y == doctest::Approx(hooked.y));  // metal corners: whatever the scrape setting
  CHECK(light.x == doctest::Approx(hooked.x));
  Vec3 none = hit(0.f, front);
  CHECK(none.y > -1.f);                          // without friction it hardly slowed you: you slid on past it
  CHECK(light.y < none.y - 0.4f);                // now it holds you back (about three times as much)
  // the friction setting at 0 (F6 Scrape friction off) is off for corners too
  CHECK(hit(0.f, front).y == doctest::Approx(none.y));
}


TEST_CASE("collisionDv friction: scraping past an oncoming car drags you back, at most friction x the push apart") {
  // we go +y at 20, the other comes the other way at 20; GTA pushed us 1.5 m/s sideways (+x) off its side
  Vec3 none = collisionDv({0, 20, 0}, {1.5f, 20, 0}, {-1, -20, 0}, 1300, 1300, {1, 0, 0}, kHitRestitution);
  Vec3 dv = collisionDv({0, 20, 0}, {1.5f, 20, 0}, {-1, -20, 0}, 1300, 1300, {1, 0, 0}, kHitRestitution,
                        {0, 0, 0}, {0, 0, 0}, 0.3f);
  CHECK(none.y == doctest::Approx(0));
  CHECK(dv.x == doctest::Approx(none.x));          // the push apart is the same
  CHECK(dv.y < -0.05f);                            // slowed along the contact
  CHECK(-dv.y <= kOncomingFriction * none.x + 1e-4f);  // Coulomb: no more than friction x the push (an oncoming
                                                       // car's: corners snag, round 23)
}

TEST_CASE("collisionDv friction: a straight hit has nothing sliding, so friction changes nothing") {
  Vec3 a = collisionDv({20, 0, 0}, {15, 0, 0}, {5, 0, 0}, 1300, 1300, {-1, 0, 0});
  Vec3 b = collisionDv({20, 0, 0}, {15, 0, 0}, {5, 0, 0}, 1300, 1300, {-1, 0, 0}, kHitRestitution, {0, 0, 0},
                       {0, 0, 0}, 0.3f);
  CHECK(b.x == doctest::Approx(a.x));
  CHECK(b.y == doctest::Approx(a.y));
}

TEST_CASE("collisionDv friction: never more than it takes to stop the sliding") {
  // slow slide (0.5 m/s) with a big push apart: friction stops the sliding (shared between two equal cars), no more
  Vec3 dv = collisionDv({0, 0.5f, 0}, {6, 0.5f, 0}, {-3, 0, 0}, 1300, 1300, {1, 0, 0}, kHitRestitution, {0, 0, 0},
                        {0, 0, 0}, 1.0f);
  CHECK(dv.y == doctest::Approx(-0.25f).epsilon(0.02));
}

// GTA space: x right, y forward; quaternions about z
static Quat yawDeg(float deg) { float h = deg * 0.0087266f; return {0, 0, std::sin(h), std::cos(h)}; }

TEST_CASE("bodyNormal: cars passing side by side push apart sideways") {
  Vec3 n = bodyNormal({0, 0, 0}, yawDeg(0), {0.95f, 2.3f, 0.7f}, {1.9f, 0.5f, 0}, yawDeg(180), {0.95f, 2.3f, 0.7f});
  CHECK(n.x == doctest::Approx(-1).epsilon(0.01));  // the other is on our right: we're pushed left
  CHECK(n.y == doctest::Approx(0).epsilon(0.01));
}

TEST_CASE("bodyNormal: our nose into the rear quarter of a car crossing ahead pushes us back") {
  // the other crosses at right angles 3.5 m ahead, its centre 1.5 m to our right
  Vec3 n = bodyNormal({0, 0, 0}, yawDeg(0), {0.95f, 2.3f, 0.7f}, {1.5f, 3.2f, 0}, yawDeg(90), {0.95f, 2.3f, 0.7f});
  CHECK(n.y == doctest::Approx(-1).epsilon(0.01));
  CHECK(std::fabs(n.x) < 0.01f);
}

TEST_CASE("bodyNormal: rear-ended pushes us forward") {
  Vec3 n = bodyNormal({0, 0, 0}, yawDeg(0), {0.95f, 2.3f, 0.7f}, {0.3f, -4.5f, 0}, yawDeg(5), {0.95f, 2.3f, 0.7f});
  CHECK(n.y == doctest::Approx(1).epsilon(0.01));
}

TEST_CASE("collisionDv: wheels clipping an oncoming car - GTA shoves along the road, the bodies only sideways") {
  // 20 m/s each way, side by side; GTA kicked us 3 m/s backwards (wheel against wheel)
  Vec3 r1{0.95f, 0, 0}, r2{-0.95f, 0, 0};
  Vec3 gta = collisionDv({0, 20, 0}, {0, 17, 0}, {0, -18, 0}, 1300, 1950, {-1.9f, 0, 0}, kHitRestitution, r1, r2, 0.3f);
  bool snag = false;
  Vec3 dv = collisionDv({0, 20, 0}, {0, 17, 0}, {0, -18, 0}, 1300, 1950, {-1.9f, 0, 0}, kHitRestitution, r1, r2, 0.3f,
                        {-1, 0, 0}, &snag);
  CHECK(length2(gta) > 15.f * 15.f);  // as a head-on crash: what made the big spins
  CHECK(snag);
  CHECK(length2(dv) < 1.f);           // as a scrape: no sideways closing, so (almost) nothing
}

TEST_CASE("collisionDv: scraping past a car, GTA's tiny push points anywhere; the bodies say sideways (26 Dec: \"just spins you a lot\")") {
  struct { Vec3 v1, v2, r1, middle; float pushAt; } hits[] = {
      // from the log: 171 -> 130 km/h and +245 deg/s, 178 -> 163 km/h and -235 deg/s, both side by side
      {{0, 47.5f, 0}, {0, 14.7f, 0}, {1.1f, -0.2f, 0}, {1.8f, 0, 0}, 54},
      {{0, 49.4f, 0}, {0, 5.8f, 0}, {-1.1f, -1.4f, 0}, {-2.1f, -2.8f, 0}, -52}};
  for (auto& h : hits) {
    float a = h.pushAt / 57.29578f, side = h.middle.x > 0 ? -1.f : 1.f;  // 0 = straight back, 90 = to the left
    Vec3 after{h.v1.x - 0.4f * std::sin(a), h.v1.y - 0.4f * std::cos(a), 0};
    Vec3 r2{h.r1.x - h.middle.x, h.r1.y - h.middle.y, 0}, away{-h.middle.x, -h.middle.y, 0};
    bool snag = false;
    Vec3 dv = collisionDv(h.v1, after, h.v2, 1565, 1800, away, kHitRestitution, h.r1, r2, 0.5f, {side, 0, 0}, &snag, true);
    CHECK(length2(dv) < 1.f);  // they weren't closing in sideways
    // drifting into it at 3 m/s while passing: pushed off sideways, still hardly slowed down
    h.v1.x = -3 * side;
    after = {h.v1.x - 0.4f * std::sin(a), h.v1.y - 0.4f * std::cos(a), 0};
    dv = collisionDv(h.v1, after, h.v2, 1565, 1800, away, kHitRestitution, h.r1, r2, 0.5f, {side, 0, 0}, &snag, true);
    CHECK(dv.x * side > 0.8f);
    CHECK(dv.y > -1.5f);
    CHECK(dv.y <= 0.f);  // never faster
  }
}

TEST_CASE("collisionDv: scraping past a car costs a little speed and tugs at that side (26 Dec: \"tilts you a little bit, slows you down\")") {
  struct { float mine, its, inwards; } runs[] = {{50, -50, 1}, {70, 50, 1}, {170, 50, 1}, {100, -100, 0.3f}};
  for (auto& r : runs) {
    // it's on our right, touching at our front corner; we drift into it
    Vec3 v1{r.inwards, r.mine / 3.6f, 0}, v2{0, r.its / 3.6f, 0}, r1{0.95f, 1.5f, 0}, r2{-0.95f, -1.f, 0};
    Vec3 dv = collisionDv(v1, {v1.x - 0.2f, v1.y - 0.2f, 0}, v2, 1500, 1800, {-1.9f, -2.5f, 0}, kHitRestitution, r1, r2, 0.5f,
                          {-1, 0, 0}, nullptr, true);
    CAPTURE(r.mine); CAPTURE(r.its); CAPTURE(dv.y * 3.6f);
    CHECK(dv.y * 3.6f < -0.9f);  // slower ...
    CHECK(dv.y * 3.6f > -4.f);   // ... but no crash
    CHECK(dv.x < 0);             // pushed off it
    CHECK(collisionDv(v1, {v1.x - 0.2f, v1.y - 0.2f, 0}, v2, 1500, 1800, {-1.9f, -2.5f, 0}, kHitRestitution, r1, r2, 0,
                      {-1, 0, 0}, nullptr, true).y == doctest::Approx(0));  // friction off in F6: none of it
  }
}

TEST_CASE("collisionDv: when GTA's push fits the bodies, nothing changes") {
  Vec3 a = collisionDv({20, 0, 0}, {15, 0, 0}, {5, 0, 0}, 1300, 1300, {-1, 0, 0});
  bool snag = true;
  Vec3 b = collisionDv({20, 0, 0}, {15, 0, 0}, {5, 0, 0}, 1300, 1300, {-1, 0, 0}, kHitRestitution, {0, 0, 0},
                       {0, 0, 0}, 0, {-0.9f, 0.2f, 0}, &snag);
  CHECK_FALSE(snag);
  CHECK(b.x == doctest::Approx(a.x));
}

TEST_CASE("collisionDv: driving diagonally into a car's rear quarter keeps GTA's direction (it isn't a pass)") {
  // we go north-east at 15 m/s into the back left of a car going north at 8 m/s; GTA pushed us back diagonally
  Vec3 v1{10.6f, 10.6f, 0}, after{8.1f, 9.1f, 0}, other{1.4f, 9.4f, 0};
  bool snag = true;
  // not side by side and parallel, so no body direction is given (passingNormal is zero)
  Vec3 q = passingNormal({0, 0, 0}, yawDeg(-45), {0.95f, 2.3f, 0.7f}, {1.6f, 3.4f, 0}, yawDeg(0), {0.95f, 2.3f, 0.7f});
  CHECK(length2(q) == doctest::Approx(0));
  Vec3 dv = collisionDv(v1, after, other, 1300, 1950, {-1, -1, 0}, kHitRestitution, {0.4f, 2.2f, 0}, {-0.8f, -2.2f, 0},
                        0.3f, q, &snag);
  CHECK_FALSE(snag);
  CHECK(dv.x < -1.f);  // pushed back across, as GTA had it: the other car gets the sideways shove
}

TEST_CASE("squareNormal: which side of the other car you drove into, not where GTA pushes (25 Dec: plowing through)") {
  Vec3 half{0.95f, 2.3f, 0.7f};
  // your nose into the back of a standing car, 0.2 m off its middle, half a metre in after one frame at 109 km/h
  Vec3 n = squareNormal({0, 0, 0}, yawDeg(0), half, {0.2f, 4.1f, 0}, yawDeg(3), half, {0, 30.3f, 0});
  CHECK(n.y == doctest::Approx(-1).epsilon(0.01));
  // half the cars' width beside each other, further in than they overlap sideways: still the nose
  n = squareNormal({0, 0, 0}, yawDeg(0), half, {1.3f, 3.6f, 0}, yawDeg(180), half, {0, 45, 0});
  CHECK(n.y == doctest::Approx(-1).epsilon(0.01));
  // into the side of a car crossing ahead
  n = squareNormal({0, 0, 0}, yawDeg(0), half, {0.5f, 3.1f, 0}, yawDeg(90), half, {0, 20, 0});
  CHECK(n.y == doctest::Approx(-1).epsilon(0.01));
  // hit from behind: pushed forward
  n = squareNormal({0, 0, 0}, yawDeg(0), half, {0.2f, -4.4f, 0}, yawDeg(0), half, {0, -14, 0});
  CHECK(n.y == doctest::Approx(1).epsilon(0.01));
}

TEST_CASE("squareNormal: passing, scraping and clipping a mirror are no crash into a side") {
  Vec3 half{0.95f, 2.3f, 0.7f};
  auto len = [&](Vec3 other, float yaw, Vec3 rel) {
    return length2(squareNormal({0, 0, 0}, yawDeg(0), half, other, yawDeg(yaw), half, rel));
  };
  CHECK(len({1.8f, 4.2f, 0}, 180, {0, 45, 0}) == doctest::Approx(0));    // noses meet, only the mirrors overlap
  CHECK(len({1.75f, 0.5f, 0}, 180, {0, 45, 0}) == doctest::Approx(0));   // side by side already
  CHECK(len({1.4f, 0.5f, 0}, 0, {0, 12, 0}) == doctest::Approx(0));      // the same, further into each other
  CHECK(len({0.2f, 4.4f, 0}, 0, {0, 1, 0}) == doctest::Approx(0));       // pushing along: GTA's direction does
  CHECK(len({0.2f, 4.4f, 0}, 0, {0, -20, 0}) == doctest::Approx(0));     // moving apart
}

TEST_CASE("collisionDv: straight into a car at 109 km/h with GTA pushing sideways still stops you (25 Dec: 109 -> 103)") {
  Vec3 half{0.95f, 2.3f, 0.7f}, me{0, 30.3f, 0}, other{0, 0, 0}, r1{-0.2f, 2.3f, 0}, r2{-0.4f, -1.8f, 0};
  for (float off : {-88.f, -75.f, -60.f, 0.f, 60.f, 85.f}) {  // degrees GTA's push is away from straight back
    CAPTURE(off);
    float a = off * 0.0174533f;
    Vec3 after{me.x + 2 * std::sin(a), me.y - 2 * std::cos(a), 0};
    Vec3 sq = squareNormal({0, 0, 0}, yawDeg(0), half, {0.2f, 4.1f, 0}, yawDeg(3), half, me);
    bool turned = false;
    Vec3 dv = collisionDv(me, after, other, 1300, 1800, {-0.2f, -4.1f, 0}, kHitRestitution, r1, r2, 0.4f, {-1, 0, 0},
                          nullptr, true, sq, &turned);
    CHECK(turned == (std::fabs(off) > 40));
    CHECK(me.y + dv.y < 0.55f * me.y);  // less than 60 km/h left
    CHECK(me.y + dv.y > 0);             // not bounced back
  }
}

TEST_CASE("passingNormal: only for cars side by side and parallel") {
  Vec3 pass = passingNormal({0, 0, 0}, yawDeg(0), {0.95f, 2.3f, 0.7f}, {1.9f, 0.5f, 0}, yawDeg(180), {0.95f, 2.3f, 0.7f});
  CHECK(pass.x == doctest::Approx(-1).epsilon(0.01));
  Vec3 same = passingNormal({0, 0, 0}, yawDeg(0), {0.95f, 2.3f, 0.7f}, {1.9f, -1, 0}, yawDeg(10), {0.95f, 2.3f, 0.7f});
  CHECK(same.x == doctest::Approx(-1).epsilon(0.02));
  Vec3 tbone = passingNormal({0, 0, 0}, yawDeg(0), {0.95f, 2.3f, 0.7f}, {0, 3.4f, 0}, yawDeg(90), {0.95f, 2.3f, 0.7f});
  CHECK(length2(tbone) == doctest::Approx(0));
  Vec3 rear = passingNormal({0, 0, 0}, yawDeg(0), {0.95f, 2.3f, 0.7f}, {0.3f, -4.5f, 0}, yawDeg(5), {0.95f, 2.3f, 0.7f});
  CHECK(length2(rear) == doctest::Approx(0));  // rear-ended: nose to tail
}
