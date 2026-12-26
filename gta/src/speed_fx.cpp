#include "speed_fx.hpp"
#include <algorithm>
#include <cmath>

SpeedFx speedFx(float strength, float kmh, float fpDeg) {
  float ramp = std::clamp((std::fabs(kmh) - kSpeedFxFromKmh) / (kSpeedFxFullKmh - kSpeedFxFromKmh), 0.f, 1.f);
  float e = std::max(0.f, strength) * ramp;
  SpeedFx fx;
  fx.fpView = fpDeg > 0.f;
  float span = kSpeedFxFullKmh - kSpeedFxFromKmh;
  float fpRamp = std::fabs(kmh) <= kFpSteeperFromKmh
                     ? ramp
                     : (kFpSteeperFromKmh - kSpeedFxFromKmh + (std::fabs(kmh) - kFpSteeperFromKmh) * kFpSteeper) / span;
  fx.fovExtra = std::max(0.f, fpDeg) * std::min(fpRamp, kFpMostRamp);
  if (e > 0.f) {
    // at strength 1 and full speed: 3x GTA's blur at its full strength, a light shake (strength 2: twice that)
    fx.blur = true;
    fx.blurScale = 1.f + 2.f * e;
    fx.blurMax = std::min(1.f, e);
    fx.shake = 0.25f * e;
  }
  fx.on = fx.blur || fx.fpView;
  return fx;
}

float fpViewDegrees(float level) {
  if (level < 0.5f) return 0.f;
  return level < 1.5f ? 8.f : 12.f;  // normal: what the user drove with since round 21
}

float fpViewFromDegrees(float deg) { return deg <= 0.f ? 0.f : deg <= 10.f ? 1.f : 2.f; }

void relativeView(float camPitch, float camYaw, float carPitch, float carHeading, float& pitch, float& yaw) {
  pitch = camPitch - carPitch;
  yaw = std::fmod(camYaw - carHeading, 360.f);
  if (yaw > 180.f) yaw -= 360.f;
  if (yaw < -180.f) yaw += 360.f;
}

bool fpHomeView(float pitch, float yaw, float& homePitch, float& homeYaw) {
  if (std::fabs(yaw) >= 15.f || std::fabs(pitch) >= 20.f) return false;  // looking round: not its place
  homeYaw = 0.f;
  homePitch = std::fmax(-kFpHomePitch, std::fmin(kFpHomePitch, pitch));
  return true;
}

bool FpPlace::feed(double now, int car, bool firstPerson, bool entering, bool look, Vec3 off) {
  bool gap = last_ < 0 || now - last_ > 0.5;  // not asked for a while (on foot, a menu)
  last_ = now;
  if (gap || car != car_ || !car || !firstPerson || entering || look) {
    car_ = car;
    since_ = stillSince_ = now;
    still_ = off;
    return false;
  }
  float dx = off.x - still_.x, dy = off.y - still_.y, dz = off.z - still_.z;
  if (dx * dx + dy * dy + dz * dz > kFpStillWithin * kFpStillWithin) { still_ = off; stillSince_ = now; }
  double waited = now - since_;
  return waited >= kFpLongEnough || (waited >= kFpWait && now - stillSince_ >= kFpStill);
}
