#include "bump_log.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
constexpr float kRadToDeg = 57.29578f;
}

void BumpWatch::reset() {
  hist_.clear();
  peak_.reset();
  peakScore_ = 0;
}

std::optional<Bump> BumpWatch::feed(double now, const Pose& p, float speedKmh, float rideHeight,
                                    const uint8_t surface[4]) {
  // a teleport or a reset (the car somewhere its speed can't explain), or a long pause: no history to compare with
  if (!hist_.empty()) {
    const Sample& last = hist_.back();
    double dt = now - last.t;
    float could = 5.f + std::fabs(speedKmh) / 3.6f * static_cast<float>(std::max(dt, 0.0)) * 2.f;
    if (dt > 0.5 || dt < 0 || std::hypot(p.pos.x - last.pos.x, p.pos.y - last.pos.y, p.pos.z - last.pos.z) > could) reset();
  }
  Vec3 right = rotate(p.rot, {1, 0, 0}), fwd = rotate(p.rot, {0, 1, 0}), up = rotate(p.rot, {0, 0, 1});
  Sample s{};
  s.t = now;
  s.pos = p.pos;
  s.vz = p.vel.z;
  s.pitch = (p.angVel.x * right.x + p.angVel.y * right.y + p.angVel.z * right.z) * kRadToDeg;
  s.heading = std::atan2(-fwd.x, fwd.y) * kRadToDeg;
  if (s.heading < 0) s.heading += 360.f;
  s.roadZ = rideHeight > 0 ? p.pos.z - rideHeight * up.z : NAN;
  for (int i = 0; i < 4; i++) s.surface[i] = surface[i];
  hist_.push_back(s);
  while (hist_.size() > 2 && hist_[1].t <= now - kBumpWindow) hist_.pop_front();  // keep one just past the window

  std::optional<Bump> out;
  const Sample& then = hist_.front();
  if (now - then.t >= kBumpWindow - 1e-6 && std::fabs(speedKmh) >= kBumpFromKmh) {
    float g = (s.vz - then.vz) / static_cast<float>(now - then.t) / kGravity;
    float nose = s.pitch - then.pitch;
    float score = std::max(std::fabs(g) / kBumpG, std::fabs(nose) / kBumpNoseDegS);
    if (score >= 1.f) {
      lastJolt_ = now;
      if (!peak_ || score > peakScore_) {
        // where: the car's middle halfway through the change
        const Sample* mid = &hist_.back();
        for (const Sample& h : hist_)
          if (std::fabs(h.t - (now - kBumpWindow / 2)) < std::fabs(mid->t - (now - kBumpWindow / 2))) mid = &h;
        Bump b{};
        b.pos = mid->pos;
        b.speedKmh = std::fabs(speedKmh);
        b.headingDeg = mid->heading;
        b.g = g;
        b.noseDegS = nose;
        b.roadZ = mid->roadZ;
        for (int i = 0; i < 4; i++) b.surface[i] = mid->surface[i];
        peak_ = b;
        peakScore_ = score;
        peakAt_ = now;
      }
      return out;
    }
  }
  if (peak_ && now - lastJolt_ > kBumpQuiet) {
    if (peakAt_ - lastLogged_ >= kBumpGap && logged_ < kBumpMostPerSession) {
      out = peak_;
      lastLogged_ = peakAt_;
      logged_++;
    }
    peak_.reset();
    peakScore_ = 0;
  }
  return out;
}

std::string bumpText(const Bump& b, bool haveGtaGround, float gtaGroundZ) {
  static const char* kNames[] = {"?", "road", "kerb", "grass", "gravel", "sand", "snow", "ice", "other"};
  auto name = [](uint8_t c) { return c < sizeof kNames / sizeof kNames[0] ? kNames[c] : "?"; };
  char line[256];
  int n = std::snprintf(line, sizeof line, "at %.1f, %.1f, %.1f  %.0f km/h heading %.0f  %s %.1f g  nose %s %.0f deg/s"
                        "  wheels %s %s %s %s", b.pos.x, b.pos.y, b.pos.z, b.speedKmh, b.headingDeg,
                        b.g < 0 ? "dropped" : "kicked up", std::fabs(b.g), b.noseDegS < 0 ? "down" : "up",
                        std::fabs(b.noseDegS), name(b.surface[0]), name(b.surface[1]), name(b.surface[2]),
                        name(b.surface[3]));
  std::string t(line, static_cast<size_t>(std::max(n, 0)) < sizeof line ? static_cast<size_t>(std::max(n, 0)) : sizeof line - 1);
  if (haveGtaGround && std::isfinite(b.roadZ)) {
    float d = gtaGroundZ - b.roadZ;
    std::snprintf(line, sizeof line, "  GTA's road %.2f m %s AC's", std::fabs(d), d >= 0 ? "above" : "below");
    t += line;
  }
  return t;
}
