#include "director.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace {
float flat(Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.y - b.y); }
// the point `metres` along the path from i (negative: back), clamped to its ends
size_t along(const std::vector<Vec3>& p, size_t i, float metres) {
  float d = 0;
  if (metres < 0) {
    while (i > 0 && d < -metres) { d += flat(p[i], p[i - 1]); i--; }
  } else {
    while (i + 1 < p.size() && d < metres) { d += flat(p[i], p[i + 1]); i++; }
  }
  return i;
}
}  // namespace

std::vector<float> cornerRadius(const std::vector<Vec3>& path) {
  size_t n = path.size();
  std::vector<float> out(n, kStraightRadius);
  if (n < 3) return out;
  std::vector<Vec3> s(n);  // smoothed: the average of the points within ~10 m (GPS lines wobble)
  for (size_t i = 0; i < n; i++) {
    size_t a = along(path, i, -10.f), b = along(path, i, 10.f);
    size_t half = std::min(i - a, b - i);  // as many points either side (at the ends too)
    a = i - half;
    b = i + half;
    Vec3 sum{0, 0, 0};
    for (size_t k = a; k <= b; k++) { sum.x += path[k].x; sum.y += path[k].y; }
    float c = static_cast<float>(b - a + 1);
    s[i] = {sum.x / c, sum.y / c, path[i].z};
  }
  for (size_t i = 0; i < n; i++) {
    size_t a = along(s, i, -30.f), b = along(s, i, 30.f);
    if (a == i || b == i) continue;
    float back = 0, ahead = 0;  // near the ends there isn't 30 m either side: no corner to tell
    for (size_t k = a; k < i; k++) back += flat(s[k], s[k + 1]);
    for (size_t k = i; k < b; k++) ahead += flat(s[k], s[k + 1]);
    if (back < 25.f || ahead < 25.f) continue;
    float ab = flat(s[a], s[b]), ai = flat(s[a], s[i]), ib = flat(s[i], s[b]);
    float cross = (s[i].x - s[a].x) * (s[b].y - s[a].y) - (s[i].y - s[a].y) * (s[b].x - s[a].x);
    if (std::fabs(cross) < 1e-3f) continue;
    float r = ab * ai * ib / (2.f * std::fabs(cross));  // circumradius = abc / (4 area), area = |cross| / 2
    out[i] = std::min(kStraightRadius, r);
  }
  return out;
}

std::string paceToText(const std::string& key, const Pace& p) {
  std::string out = key;
  char b[32];
  std::snprintf(b, sizeof b, "|%.2f|", p.total);
  out += b;
  for (size_t i = 0; i < p.speed.size(); i++) {
    std::snprintf(b, sizeof b, "%s%.1f", i ? ";" : "", p.speed[i]);
    out += b;
  }
  return out;
}

bool paceFromLine(const std::string& line, std::string& key, Pace& p) {
  size_t a = line.find('|');
  size_t b = a == std::string::npos ? a : line.find('|', a + 1);
  if (a == std::string::npos || b == std::string::npos || a == 0) return false;
  key = line.substr(0, a);
  p = {};
  p.total = std::atof(line.substr(a + 1, b - a - 1).c_str());
  std::istringstream in(line.substr(b + 1));
  std::string v;
  while (std::getline(in, v, ';')) if (!v.empty()) p.speed.push_back(static_cast<float>(std::atof(v.c_str())));
  return !p.speed.empty();
}

DirectorLevel directorFor(int d) {
  switch (d) {
    case 0: return {0.94f, 0.85f, 0.6f, 1.0f, 12};
    case 1: return {0.98f, 0.95f, 0.5f, 0.5f, 8};
    case 2: return {1.01f, 1.05f, 0.4f, 0.5f, 5};
    default: return {1.04f, 1.15f, 0.25f, 0.f, 6};  // round 18: sharper moves, less often
  }
}

void Director::begin(const std::vector<Vec3>& aiPath, const Pace* yourBest, const DirectorLevel& lvl,
                     float packScale, float basePower) {
  path_ = aiPath;
  radius_ = cornerRadius(aiPath);
  haveBest_ = yourBest && yourBest->speed.size() == aiPath.size();  // a different path (waypoint race): not this one
  if (haveBest_) best_ = *yourBest;
  run_ = {};
  yourTop_ = 0;
  if (haveBest_) for (float v : best_.speed) yourTop_ = std::max(yourTop_, v);  // your top speed: from that run
  run_.speed.assign(aiPath.size(), 0.f);
  lvl_ = lvl;
  packScale_ = packScale;
  basePower_ = basePower;
}

void Director::yourSpeed(size_t i, float v) {
  if (i < run_.speed.size()) run_.speed[i] = v;
  yourTop_ = std::max(yourTop_, v);
}

float Director::pointLimit(size_t i) const {
  float grip = std::sqrt(lvl_.grip * 9.81f * radius_[i]);  // what a real car could do here
  // as fast as you were here - but a slow spot in that run (a crash, traffic) isn't copied: at least most of what
  // the corner and that run's top speed allow
  if (haveBest_ && best_.speed[i] > 1.f)
    return std::max(best_.speed[i] * lvl_.pace, kPaceFloor * std::min(grip, yourTop_ * lvl_.pace));
  return std::min(grip, std::max(kMinStraightCap, yourTop_) * lvl_.pace);
}

constexpr float kBehindPull = 0.3f;

Order Director::order(const OpponentView& o, double, float lastTarget) const {
  if (path_.empty()) return {std::max(kMinStraightCap, yourTop_), basePower_};
  // the slowest point in the stretch ahead (far enough to brake for it)
  float look = std::max(60.f, o.speed * 3.f), limit = 1e9f, d = 0;
  for (size_t i = std::min(o.next, path_.size() - 1);; i++) {
    limit = std::min(limit, pointLimit(i));
    if (i + 1 >= path_.size() || d >= look) break;
    d += flat(path_[i], path_[i + 1]);
  }
  // the pack: a car well ahead of you eases off by the level; one behind you keeps up on every level (else in
  // front you just drive away: round 16), up to +30% from 30 to 180 m back
  float ramp = std::clamp((o.behind - 30.f) / 150.f, -1.f, 1.f);
  float factor = 1.f + (ramp < 0 ? 0.15f * lvl_.pack : kBehindPull) * packScale_ * ramp;
  if (std::fabs(o.behind) > 200.f && !o.visible)  // a big gap out of your sight: behind you always closed up,
    factor *= o.behind < 0 ? 1.f - 0.35f * lvl_.gapClose : 1.15f;  // ahead of you by the level
  float target = limit * factor;
  if (lastTarget > 0) target = std::clamp(target, lastTarget - kMaxTargetStep, lastTarget + kMaxTargetStep);
  return {target, basePower_ * (1.f + std::max(0.f, factor - 1.f) * 2.f), limit, factor};
}

Fight fightFor(Vec3 pos, Vec3 fwd, float speed, Vec3 me, Vec3 myFwd, float mySpeed, float gapAhead,
               const DirectorLevel& lvl, double now, double lastFight, const std::function<bool(Vec3)>& onRoad,
               float preferSide) {
  Fight f;
  if (now - lastFight < lvl.fightEvery || gapAhead == 0 || gapAhead > kFightRange || -gapAhead > kAttackRange)
    return f;
  auto unit = [](Vec3 v) {
    float l = std::hypot(v.x, v.y);
    return l > 1e-3f ? Vec3{v.x / l, v.y / l, 0} : Vec3{0, 1, 0};
  };
  if (gapAhead > 0) {  // box in: you're closing on it - it cuts across to your side, ahead of itself
    if (mySpeed <= speed + 1.f) return f;
    Vec3 fw = unit(fwd), left{-fw.y, fw.x, 0};
    float side = (me.x - pos.x) * left.x + (me.y - pos.y) * left.y >= 0 ? 1.f : -1.f;
    Vec3 t{pos.x + fw.x * 25.f + left.x * 3.f * side, pos.y + fw.y * 25.f + left.y * 3.f * side, pos.z};
    if (!onRoad(t)) return f;
    return {true, t, now + 1.5};
  }
  // ram: it's right behind you - in beside you, its own side first, the other if that isn't road
  Vec3 mf = unit(myFwd), left{-mf.y, mf.x, 0};
  float own = preferSide != 0 ? (preferSide > 0 ? 1.f : -1.f)
              : (pos.x - me.x) * left.x + (pos.y - me.y) * left.y >= 0 ? 1.f : -1.f;
  for (float side : {own, -own}) {
    Vec3 t{me.x + mf.x * 15.f + left.x * 3.5f * side, me.y + mf.y * 15.f + left.y * 3.5f * side, me.z};
    if (onRoad(t)) return {true, t, now + 3.0};
  }
  return f;
}
