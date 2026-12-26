// Speed effects: GTA's motion blur and a light road shake growing with speed, so a speed that feels fast in AC
// looks it in GTA too (people new to sims felt 100 km/h as 60 in first person). F6 "Speed effects" (0 = off).
#pragma once
#include "link_math.hpp"

struct SpeedFx {
  bool on = false;      // off: GTA's own look, untouched
  float blurScale = 1;  // GTA's camera motion blur scaling this frame (1 = GTA's own)
  float blurMax = 0;    // ... and its maximum strength (0..1)
  float shake = 0;      // road vibration shake amplitude
  bool blur = false;    // blur and shake set (speed effects above 0)
  bool fpView = false;  // the first-person speed view is wanted (its camera stays the whole drive, also while slow)
  float fovExtra = 0;   // ... this many degrees wider than GTA's first-person view now
  bool boost = false;   // GTA's race speed-boost screen effect (F6 "Speed boost effect from", every view)
};
constexpr float kSpeedBoostOffBelow = 15.f;  // the boost effect goes off this far below its speed (no flicker)
constexpr float kSpeedFxFromKmh = 50.f, kSpeedFxFullKmh = 200.f;  // nothing below, all of it from here
// strength: the F6 setting (0 = off, 1 = made for people new to sims, up to 2); kmh: AC's speed (either way);
// fpDeg: F6 "First-person speed view", degrees wider at full speed (0 = off). (A third-person speed view was tried
// and dropped, round 18: a copied camera always trails GTA's own by a frame. In first person the camera is fixed to
// the car, so ours can be too.)
SpeedFx speedFx(float strength, float kmh, float fpDeg = 0);
// the first-person view's widening: as the blur's up to kFpSteeperFromKmh, then half as fast again (round 24: good
// up to 100-120, "slightly more at higher speeds"), at most kFpMostRamp x its degrees
constexpr float kFpSteeperFromKmh = 120.f, kFpSteeper = 1.5f, kFpMostRamp = 1.5f;
// F6 "First-person speed view": 0 off, 1 normal, 2 strong (round 24: the degrees said nothing) -> degrees wider
float fpViewDegrees(float level);
float fpViewFromDegrees(float deg);  // an older saved "degrees wider" setting -> 0, 1 or 2
// a camera's pitch and yaw (degrees) relative to the car's pitch and heading, the yaw wrapped to -180..180
void relativeView(float camPitch, float camYaw, float carPitch, float carHeading, float& pitch, float& yaw);
// GTA's first-person camera at rest (its pitch and yaw relative to the car): looking roughly ahead (yaw within 15,
// pitch within 20 degrees) -> true, and the view to keep for our camera: straight along the car (yaw 0) and the
// pitch within kFpHomePitch (round 25: a place taken while GTA's camera still looked a little aside kept that look)
constexpr float kFpHomePitch = 5.f;
bool fpHomeView(float pitch, float yaw, float& homePitch, float& homeYaw);
// When GTA's first-person camera sits at its home in the car, so ours can take that place over (it keeps it for the
// whole drive). Getting in, the camera rides in with your head: the time to wait only starts once you're in, in first
// person and not looking around, and the camera has to have stopped moving in the car (round 29: the wait was left
// over from the last drive, so getting back in took the place at the door).
constexpr float kFpWait = 1.f;           // seconds since getting in / looking around / switching to first person
constexpr float kFpStill = 0.5f;         // ... of which the last this many without the camera moving in the car
constexpr float kFpStillWithin = 0.03f;  // metres: this counts as not moving
constexpr float kFpLongEnough = 3.f;     // moving or not (a head bobbing on a rough road): it's home by now
class FpPlace {
 public:
  // every frame while the place is wanted; now: seconds; car: 0 = none; entering: still getting in; look: looking
  // around; off: GTA's camera in the car's own space. True: `off` is its home.
  bool feed(double now, int car, bool firstPerson, bool entering, bool look, Vec3 off);
 private:
  int car_ = 0;
  double last_ = -1, since_ = 0, stillSince_ = 0;  // the last frame; the wait's start; not moved from still_ since
  Vec3 still_{};
};
