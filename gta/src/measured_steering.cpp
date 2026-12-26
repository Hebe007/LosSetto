#include "measured_steering.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

WheelSlot findWheelAngle(const SteerScan& scan, bool moving) {
  WheelSlot best;
  double bestCorr = 0;
  for (int l = 0; l < scan.lists(); l++) {
    for (int k = 0; k < SteerScan::kSlots; k++) {
      std::vector<int> follow;
      int still = 0, sign = 0;
      double corrSum = 0, slopeSum = 0;
      bool mixed = false;
      for (int w = 0; w < scan.wheels(); w++) {
        SteerScan::Hit h = scan.at(l, w, k, moving);
        if (h.n == 0) continue;  // no such wheel in this list
        double a = std::fabs(h.slope);
        if (std::fabs(h.corr) >= 0.97 && a >= 0.1 && a <= 3.0) {
          int sg = h.slope > 0 ? 1 : -1;
          if (sign && sg != sign) mixed = true;
          sign = sg;
          follow.push_back(w);
          corrSum += std::fabs(h.corr);
          slopeSum += h.slope;
        } else if (std::fabs(h.corr) < 0.5) {
          still++;
        }
      }
      int wheels = static_cast<int>(follow.size()) + still;
      size_t need = wheels >= 4 ? 2 : 1;
      if (mixed || follow.size() < need || still < 1) continue;
      double corr = corrSum / static_cast<double>(follow.size());
      if (follow.size() > best.front.size() || (follow.size() == best.front.size() && corr > bestCorr + 1e-9)) {
        best.list = l;
        best.slot = k;
        best.front = follow;
        best.share = static_cast<float>(slopeSum / static_cast<double>(follow.size()));
        bestCorr = corr;
      }
    }
  }
  return best;
}

std::string slotToText(const WheelSlot& s) {
  char b[64];
  std::snprintf(b, sizeof b, "%d,%d,%.3f,", s.list, s.slot, s.share);
  std::string out = b;
  for (size_t i = 0; i < s.front.size(); i++) out += (i ? ";" : "") + std::to_string(s.front[i]);
  return out;
}

bool slotFromText(const std::string& text, WheelSlot& s) {
  WheelSlot r;
  int list = -1, slot = -1, used = 0;
  float share = 0;
  if (std::sscanf(text.c_str(), "%d,%d,%f,%n", &list, &slot, &share, &used) < 3 || used == 0) return false;
  r.list = list;
  r.slot = slot;
  r.share = share;
  std::string rest = text.substr(static_cast<size_t>(used));
  size_t a = 0;
  while (a < rest.size()) {
    size_t b = rest.find(';', a);
    std::string part = rest.substr(a, b == std::string::npos ? std::string::npos : b - a);
    if (!part.empty()) r.front.push_back(std::atoi(part.c_str()));
    if (b == std::string::npos) break;
    a = b + 1;
  }
  if (!r.valid() || !(std::fabs(r.share) > 0.05f)) return false;
  s = r;
  return true;
}

void MeasuredSteering::start(int vehicle, double now, bool standing, int knownListOffset, int knownSlot,
                             const WheelSlot* saved) {
  stop();
  veh_ = vehicle;
  int lists = g_.wheelLists(vehicle);
  if (lists <= 0) return;  // nothing to measure: steering as before
  // measured before (this model, the slot GTA still uses): straight to found
  if (saved && saved->valid() && saved->slot == knownSlot && saved->list < lists && knownListOffset != 0 &&
      g_.wheelListOffset(vehicle, saved->list) == knownListOffset) {
    bool ok = true;
    for (int w : saved->front) ok = ok && w >= 0 && w < g_.wheelCount(vehicle, saved->list);
    if (ok) {
      accept(*saved);
      changed_ = false;  // nothing new to save
      lastFind_ = now;
      return;
    }
  }
  int most = 0;
  bool known = false;
  for (int l = 0; l < lists; l++) {
    most = std::max(most, g_.wheelCount(vehicle, l));
    if (knownSlot >= 0 && knownListOffset != 0 && g_.wheelListOffset(vehicle, l) == knownListOffset) known = true;
  }
  scan_.reset(lists, most);
  if (standing) {
    phase_ = kSweep;
    sweepLen_ = known ? kSweepSeconds / 2 : kSweepSeconds;  // a slot found before only needs confirming
    sweepStart_ = now;
    sweepUntil_ = now + sweepLen_;
  } else {
    phase_ = kLearn;  // moving already: from your own steering
  }
  lastFind_ = now;
}

void MeasuredSteering::stop() {
  phase_ = kIdle;
  veh_ = 0;
  slot_ = {};
  share_ = 0;
  standingStuck_ = writing_ = writeOff_ = wrote_ = gaveUp_ = false;
  badReads_ = 0;
  inMin_[0] = inMin_[1] = inMax_[0] = inMax_[1] = 0;
  lastT_ = -1;
}

float MeasuredSteering::sweepInput(double now) const {
  double x = (now - sweepStart_) / sweepLen_;
  if (x <= 0 || x >= 1) return 0;
  if (x < 0.25) return static_cast<float>(x / 0.25);                    // 0 -> +1
  if (x < 0.75) return static_cast<float>(1.0 - (x - 0.25) / 0.25);     // +1 -> -1
  return static_cast<float>(-1.0 + (x - 0.75) / 0.25);                  // -1 -> 0
}

void MeasuredSteering::accept(const WheelSlot& s) {
  slot_ = s;
  share_ = std::fabs(s.share);
  phase_ = kFound;
  changed_ = true;
}

void MeasuredSteering::tick(int vehicle, double now, float input, float lock, float speedMs, float wantedRad) {
  if (phase_ == kIdle || vehicle != veh_) return;
  double dt = lastT_ < 0 ? 0 : std::min(0.1, now - lastT_);
  lastT_ = now;
  bool moving = speedMs >= kStandingMs;
  float asked = input * lock;
  // watch every float of every wheel against what was asked (learning: only driving, standing frames don't count)
  if (phase_ == kSweep || (phase_ == kLearn && moving)) {
    float vals[SteerScan::kSlots];
    for (int l = 0; l < scan_.lists(); l++)
      for (int w = 0; w < g_.wheelCount(vehicle, l); w++) {
        int got = g_.wheelFloats(vehicle, l, w, vals, SteerScan::kSlots);  // one read per wheel
        for (int k = 0; k < got; k++) scan_.add(l, w, k, asked, vals[k], moving);
      }
    scan_.frameDone(moving);
    int b = moving ? 1 : 0;
    inMin_[b] = std::min(inMin_[b], input);
    inMax_[b] = std::max(inMax_[b], input);
  }
  auto bothWays = [&](int b) { return inMax_[b] >= 0.3f && inMin_[b] <= -0.3f; };  // a real range of steering
  if (phase_ == kSweep && now >= sweepUntil_) {
    WheelSlot s = bothWays(0) ? findWheelAngle(scan_, false) : WheelSlot{};
    if (s.valid()) {
      accept(s);
    } else {
      phase_ = kLearn;          // nothing followed the sweep: GTA doesn't update its wheels standing still
      standingStuck_ = bothWays(0);
      lastFind_ = now;
    }
    return;
  }
  if (phase_ == kLearn) {
    if (now - lastFind_ >= 1.0) {
      lastFind_ = now;
      WheelSlot s = bothWays(1) ? findWheelAngle(scan_, true) : WheelSlot{};
      if (s.valid()) accept(s);
      else if (scan_.samples(true) > kGiveUpFrames) { phase_ = kIdle; gaveUp_ = true; }  // stop looking
    }
    return;
  }
  // found: what GTA draws now, in the sign of our input
  float sign = slot_.share < 0 ? -1.f : 1.f, drawn = 0;
  int n = 0;
  for (int w : slot_.front) {
    float v = 0;
    if (g_.wheelFloat(vehicle, slot_.list, w, slot_.slot, v)) { drawn += v; n++; }
  }
  if (n == 0) return;
  drawn = drawn / static_cast<float>(n) * sign;
  if (wrote_) {  // last frame's write: did GTA keep it?
    wrote_ = false;
    if (std::fabs(drawn - wroteValue_ * sign) > 0.01f) {
      if (++badReads_ >= 2) { writeOff_ = true; writing_ = false; }
    } else {
      badReads_ = 0;
    }
  }
  bool standing = !moving;
  if (!writing_ && std::fabs(asked) > 0.05f && (moving || !standingStuck_)) {  // this car's share, smoothed
    float ratio = drawn / asked;
    if (ratio > 0.05f && ratio < 3.f && dt > 0) share_ += static_cast<float>(std::min(1.0, dt / 1.0)) * (ratio - share_);
  }
  // standing still and GTA not showing what it was asked: write the wheels' angle ourselves (not just because more
  // is wanted than GTA's lock allows - driving it can't show more either)
  bool off = standingStuck_ || std::fabs(drawn - share_ * asked) > 0.05f;
  if (standing && off && !writeOff_) {
    float v = wantedRad * sign;
    bool ok = false;
    for (int w : slot_.front) ok = g_.setWheelFloat(vehicle, slot_.list, w, slot_.slot, v) || ok;
    writing_ = ok;
    wrote_ = ok;
    wroteValue_ = v;
    if (ok) standingStuck_ = true;  // once we write, GTA's own standing value no longer counts
  } else if (!standing) {
    writing_ = false;
  }
}

std::string MeasuredSteering::status() const {
  char b[120];
  switch (phase_) {
    case kIdle: return gaveUp_ ? "steering not measured (nothing found)" : "steering not measured";
    case kSweep: return "calibrating steering";
    case kLearn: return "steering: learning from your steering";
    case kFound:
      std::snprintf(b, sizeof b, "steering measured (slot +0x%X, GTA shows x%.2f%s)", slot_.slot * 4, share_,
                    writing_ ? ", set standing still" : "");
      return b;
  }
  return "";
}
