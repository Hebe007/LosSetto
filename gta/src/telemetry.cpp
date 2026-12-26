#include "telemetry.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
Rgb mix(Rgb a, Rgb b, float t) {
  t = std::clamp(t, 0.f, 1.f);
  return {static_cast<int>(a.r + (b.r - a.r) * t), static_cast<int>(a.g + (b.g - a.g) * t),
          static_cast<int>(a.b + (b.b - a.b) * t)};
}
constexpr double kSampleEvery = 1.0 / 60;  // graph points per second: 60
constexpr double kUpright = 0.047;         // s: a piece straight up or down spans at most this much (as wide as the line)
constexpr float kLevel = 0.07f;            // pedal share: a level piece rises or falls at most this much
constexpr double kGap = 0.25;              // s without a sample: the line starts afresh
constexpr size_t kMostPieces = 130;        // both lines together. GTA likely draws only so many rectangles for all
                                           // scripts together (no source found for the number): other menus sometimes
                                           // lost their backdrops when ours drew 250-1000
}  // namespace

Rgb tyreColour(float c) {
  const Rgb cold{40, 110, 255}, ok{40, 210, 70}, warm{255, 160, 0}, hot{235, 30, 30};
  if (c < 60) return cold;
  if (c < 75) return mix(cold, ok, (c - 60) / 15);
  if (c < 100) return ok;
  if (c < 115) return mix(ok, warm, (c - 100) / 15);
  return mix(warm, hot, (c - 115) / 15);
}

Rgb rpmColour(float s) {
  if (s < 0.85f) return {40, 210, 70};
  if (s < 0.95f) return {255, 200, 0};
  return {235, 30, 30};
}

void Telemetry::sample(double now, float gas, float brake) {
  now_ = now;
  if (sampled_ >= 0 && now >= sampled_ && now - sampled_ < kSampleEvery) return;
  const bool fresh = sampled_ < 0 || now < sampled_ || now - sampled_ > kGap;
  if (now < sampled_) line_[0].clear(), line_[1].clear();  // the clock went back: a new game
  sampled_ = now;
  for (int k = 0; k < 2; k++) {
    auto& line = line_[k];
    const float v = std::clamp(k ? brake : gas, 0.f, 1.f);
    if (fresh || line.empty()) { line.push_back({now, now, v, v, v}); continue; }
    Piece& p = line.back();
    const float lo = std::min(p.lo, v), hi = std::max(p.hi, v);
    if (hi - lo <= kLevel || now - p.from <= kUpright) p = {p.from, now, lo, hi, v};
    else line.push_back({p.to, now, std::min(p.end, v), std::max(p.end, v), v});  // from where the last one ended
    size_t old = 0;
    while (old + 1 < line.size() && now - line[old].to > 10.0) old++;  // keep 10 s at most
    if (old) line.erase(line.begin(), line.begin() + static_cast<long>(old));
  }
}

void Telemetry::draw(Canvas& c, const LinkFrame& f, const TelemetryOptions& o) const {
  // layout in panel units from its top-left corner, then scaled by size around the panel's centre
  const float W = 0.20f, H = 0.33f, s = std::clamp(o.size, 0.3f, 2.f);
  auto X = [&](float u) { return o.x + (u - W / 2) * s; };
  auto Y = [&](float v) { return o.y + (v - H / 2) * s; };
  auto box = [&](float u, float v, float w, float h, int r, int g, int b, int a) { c.rect(X(u), Y(v), w * s, h * s, r, g, b, a); };
  auto text = [&](float u, float v, const std::string& t, float sc) { c.label(X(u), Y(v), t, sc * s); };
  char b[64];
  box(W / 2, H / 2, W, H, 0, 0, 0, 140);

  // gear and speed
  std::string gear = f.gear < 0 ? "R" : f.gear == 0 ? "N" : std::to_string(f.gear);
  text(0.04f, 0.005f, gear, 1.1f);
  std::snprintf(b, sizeof b, "%.0f", f.speedKmh / 3.6f * o.units);
  text(0.135f, 0.012f, b, 0.75f);
  text(0.135f, 0.058f, o.unitName, 0.3f);
  if (f.absActive) text(0.085f, 0.012f, "ABS", 0.32f);
  if (f.tcActive) text(0.085f, 0.040f, "TC", 0.32f);

  // rpm bar
  float limit = f.rpmLimiter > 1000 ? f.rpmLimiter : 7500.f;
  float share = std::clamp(f.rpm / limit, 0.f, 1.f);
  const float barW = W - 0.02f, barV = 0.095f;
  box(W / 2, barV, barW, 0.014f, 60, 60, 60, 200);
  Rgb rc = rpmColour(share);
  box(0.01f + barW * share / 2, barV, barW * share, 0.014f, rc.r, rc.g, rc.b, 230);
  std::snprintf(b, sizeof b, "%.0f rpm", f.rpm);
  text(W / 2, barV + 0.008f, b, 0.28f);

  // throttle (green) and brake (red) over the last few seconds, newest on the right
  const float gTop = 0.125f, gH = 0.05f;
  box(W / 2, gTop + gH / 2, barW, gH, 30, 30, 30, 200);
  box(W / 2, gTop + gH / 2, barW, 0.0015f, 70, 70, 70, 200);  // half-way line
  const float line = 0.0025f;
  const double from = now_ - o.graphSeconds;
  auto at = [&](double when) { return 0.01f + barW * std::clamp(static_cast<float>((when - from) / o.graphSeconds), 0.f, 1.f); };
  // the newest pieces of both lines; with both pedals hammered at once the oldest bit, on the left, may not fit
  double since = from;
  std::vector<double> ends;
  for (auto& l : line_) for (auto& p : l) if (p.to > from) ends.push_back(p.to);
  if (ends.size() > kMostPieces) {
    std::sort(ends.begin(), ends.end());
    since = ends[ends.size() - kMostPieces - 1];
  }
  for (int k = 0; k < 2; k++) {
    for (auto& p : line_[k]) {
      if (p.to <= since && &p != &line_[k].back()) continue;
      const double to = &p == &line_[k].back() ? now_ : p.to;
      if (to <= from) continue;
      const float ua = at(p.from), ub = at(to), top = gTop + gH * (1 - p.hi), bottom = gTop + gH * (1 - p.lo);
      box((ua + ub) / 2, (top + bottom) / 2, std::max(ub - ua, line * 0.6f), std::max(bottom - top, line), k ? 240 : 40,
          k ? 40 : 220, k ? 40 : 70, 255);
    }
  }

  // tyres: front left, front right / rear left, rear right
  for (int i = 0; i < 4; i++) {
    float cu = W / 2 + (i % 2 ? 0.045f : -0.045f), cv = 0.225f + (i / 2) * 0.052f;
    Rgb t = tyreColour(f.tyreTempC[i]);
    bool blown = (f.tyresBlown >> i) & 1u;
    box(cu, cv, 0.085f, 0.046f, blown ? 90 : t.r, blown ? 90 : t.g, blown ? 90 : t.b, 170);
    if (blown) { text(cu, cv - 0.012f, "FLAT", 0.35f); continue; }
    std::snprintf(b, sizeof b, "%.0f C  %.1f psi", f.tyreTempC[i], f.tyrePsi[i]);
    text(cu, cv - 0.019f, b, 0.26f);
    std::snprintf(b, sizeof b, "%.0f%%", std::clamp(100.f * (1.f - f.tyreWear[i]), 0.f, 100.f));
    text(cu, cv, b, 0.26f);
  }

  // fuel and boost
  const float fuelV = H - 0.022f;
  if (f.maxFuel > 0) {
    float fs = std::clamp(f.fuel / f.maxFuel, 0.f, 1.f);
    bool low = fs < 0.12f;
    box(W / 2, fuelV + 0.012f, barW, 0.006f, 60, 60, 60, 200);
    box(0.01f + barW * fs / 2, fuelV + 0.012f, barW * fs, 0.006f, low ? 235 : 230, low ? 30 : 200, low ? 30 : 60, 230);
    std::snprintf(b, sizeof b, "fuel %.1f L", f.fuel);
    text(W / 2 - 0.045f, fuelV - 0.012f, b, 0.28f);
  }
  if (f.turboBoost > 0.05f) {
    std::snprintf(b, sizeof b, "boost %.2f bar", f.turboBoost);
    text(W / 2 + 0.05f, fuelV - 0.012f, b, 0.28f);
  }
}
