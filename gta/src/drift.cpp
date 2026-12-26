#include "drift.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
float dot3(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 flat(Vec3 v, Vec3 up) {  // v without its part along up
  float d = dot3(v, up);
  return {v.x - up.x * d, v.y - up.y * d, v.z - up.z * d};
}
float len3(Vec3 v) { return std::sqrt(dot3(v, v)); }
}  // namespace

std::string thousands(double p) {
  long long n = static_cast<long long>(std::llround(p));
  std::string s = std::to_string(n < 0 ? -n : n);
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), ",");
  return (n < 0 ? "-" : "") + s;
}

void Drift::reset(double now) {
  if (active_) bank(now);  // what you drifted counts (it used to be dropped, e.g. on the teleport to a race start)
  active_ = false;
  combo_ = 0;
  mult_ = 1;
  speeds_.clear();
  overSince_ = -1;
  lastT_ = -1;
}

void Drift::bank(double now) {
  if (combo_ >= 1) {
    total_ += combo_;
    totalChanged_ = true;
    flash_ = "+" + thousands(combo_) + " banked";
    if (combo_ > best_) { best_ = combo_; bestChanged_ = true; flash_ += "  NEW BEST COMBO!"; }
    flashUntil_ = now + 2.5;
  }
  active_ = false;
  combo_ = 0;
  mult_ = 1;
}

void Drift::lose(double now, const std::string& why) {
  if (active_ && combo_ >= 1) { flash_ = why + " - " + thousands(combo_) + " lost"; flashUntil_ = now + 4; }
  active_ = false;
  combo_ = 0;
  mult_ = 1;
}

void Drift::update(double now, Vec3 vel, Vec3 fwd, Vec3 up) {
  double dt = lastT_ < 0 ? 0 : now - lastT_;
  lastT_ = now;
  if (dt > 0.5) dt = 0;  // a hitch or pause: don't score it

  // crash: most of the speed gone at once (the fastest of the last half second against now)
  float ground = len3(flat(vel, up));
  if (speeds_.empty() || now - speeds_.back().first >= 0.1) {
    speeds_.push_back({now, ground});
    while (!speeds_.empty() && now - speeds_.front().first > 0.5) speeds_.erase(speeds_.begin());
    float top = 0;
    for (auto& s : speeds_) top = std::max(top, s.second);
    float lost = top - ground;
    if (lost >= opt_.crashMs && lost >= opt_.crashShare * top) {
      speeds_.clear();
      lose(now, "Crashed");
      return;
    }
  }

  Vec3 v = flat(vel, up), f = flat(fwd, up);
  float speed = len3(v), fl = len3(f);
  angle_ = 0;
  if (speed > 0.5f && fl > 0.1f) {
    float c = std::clamp(dot3(v, f) / (speed * fl), -1.f, 1.f);
    Vec3 cr{f.y * v.z - f.z * v.y, f.z * v.x - f.x * v.z, f.x * v.y - f.y * v.x};
    angle_ = std::acos(c) * 57.29578f * (dot3(cr, up) >= 0 ? 1.f : -1.f);
  }
  float a = std::fabs(angle_);
  // starting needs a real slide; once drifting, smaller angles (and transitions through straight) keep it going
  float need = active_ ? opt_.minAngleDeg : opt_.startAngleDeg;
  bool drifting = speed * 3.6f >= opt_.minSpeedKmh && a >= need && a <= opt_.spinAngleDeg;

  // a spin: round past the spin angle for a while (a scrape flicking the car round for a moment isn't one)
  bool over = a > opt_.spinAngleDeg && speed * 3.6f >= opt_.minSpeedKmh;
  if (!over) overSince_ = -1;
  else if (overSince_ < 0) overSince_ = now;
  if (active_ && over && now - overSince_ >= opt_.spinSeconds) { lose(now, "Spun out"); return; }
  if (active_ && over) { lastDrift_ = now; return; }  // round for a moment: the combo waits
  if (drifting) {
    int side = angle_ > 0 ? 1 : -1;
    if (!active_) {
      active_ = true;
      combo_ = 0;
      mult_ = 1;
      driftingSince_ = lastStep_ = now;
      side_ = side;
    } else if (side != side_) {  // a transition: straight into the other direction
      side_ = side;
      if (now - lastDrift_ < opt_.holdSeconds) mult_ = std::min(opt_.maxMultiplier, mult_ + 1);
      lastStep_ = now;
    }
    if (now - lastStep_ >= opt_.stepSeconds) { mult_ = std::min(opt_.maxMultiplier, mult_ + 1); lastStep_ = now; }
    combo_ += std::min(a, opt_.maxScoredAngle) * speed * 0.3 * mult_ * bonus_ * dt;
    lastDrift_ = now;
  } else if (active_ && now - lastDrift_ > opt_.holdSeconds) {
    bank(now);
  }
}

std::vector<std::string> Drift::hud(double now) const {
  std::vector<std::string> out;
  if (active_ && combo_ >= 1) {
    char b[96];
    std::snprintf(b, sizeof b, "DRIFT  %s  x%d   %.0f deg", thousands(combo_).c_str(), mult_, std::fabs(angle_));
    out.push_back(b);
  }
  if (now < flashUntil_) out.push_back(flash_);
  if (!out.empty() || total_ > 0) {
    out.push_back("drift total " + thousands(total_) + "   best combo " + thousands(best_));
  }
  return out;
}
