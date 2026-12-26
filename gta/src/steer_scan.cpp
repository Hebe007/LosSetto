#include "steer_scan.hpp"
#include <algorithm>
#include <cmath>

void SteerScan::reset(int lists, int wheels) {
  lists_ = std::clamp(lists, 0, kMaxLists);
  wheels_ = std::clamp(wheels, 0, kMaxWheels);
  stats_.assign(static_cast<size_t>(lists_ * wheels_ * kSlots * 2), Stat{});
  samples_[0] = samples_[1] = 0;
}

size_t SteerScan::index(int list, int wheel, int slot, bool moving) const {
  return static_cast<size_t>(((list * wheels_ + wheel) * kSlots + slot) * 2 + (moving ? 1 : 0));
}

void SteerScan::add(int list, int wheel, int slot, float asked, float value, bool moving) {
  if (list < 0 || list >= lists_ || wheel < 0 || wheel >= wheels_ || slot < 0 || slot >= kSlots) return;
  if (!std::isfinite(value) || std::fabs(value) > 10.f || !std::isfinite(asked)) return;
  Stat& s = stats_[index(list, wheel, slot, moving)];
  double x = asked, y = value;
  s.n++;
  s.sx += x;
  s.sy += y;
  s.sxx += x * x;
  s.syy += y * y;
  s.sxy += x * y;
}

SteerScan::Hit SteerScan::at(int list, int wheel, int slot, bool moving) const {
  Hit h{list, wheel, slot};
  if (list < 0 || list >= lists_ || wheel < 0 || wheel >= wheels_ || slot < 0 || slot >= kSlots) return h;
  const Stat& s = stats_[index(list, wheel, slot, moving)];
  h.n = static_cast<long>(s.n);
  if (s.n < 10) return h;
  double vx = s.sxx / s.n - (s.sx / s.n) * (s.sx / s.n);
  double vy = s.syy / s.n - (s.sy / s.n) * (s.sy / s.n);
  double cov = s.sxy / s.n - (s.sx / s.n) * (s.sy / s.n);
  if (vx < 1e-6) return h;  // you haven't steered yet
  h.slope = cov / vx;
  if (vy < 1e-8) return h;  // the slot doesn't change: not following
  h.corr = cov / std::sqrt(vx * vy);
  return h;
}

std::vector<SteerScan::Hit> SteerScan::best(bool moving, double minCorr, size_t count) const {
  std::vector<Hit> out;
  for (int l = 0; l < lists_; l++)
    for (int w = 0; w < wheels_; w++)
      for (int k = 0; k < kSlots; k++) {
        Hit h = at(l, w, k, moving);
        if (std::fabs(h.corr) >= minCorr) out.push_back(h);
      }
  std::sort(out.begin(), out.end(), [](const Hit& a, const Hit& b) { return std::fabs(a.corr) > std::fabs(b.corr); });
  if (out.size() > count) out.resize(count);
  return out;
}
