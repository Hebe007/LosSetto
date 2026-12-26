#include "link_math.hpp"
#include <algorithm>
#include <cmath>

namespace {
Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 mul(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(Vec3 a) { return std::sqrt(dot(a, a)); }
Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Vec3 normalize(Vec3 a) { float l = length(a); return l > 0 ? mul(a, 1.f / l) : a; }
Quat qmul(Quat a, Quat b) {
  return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
          a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
          a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
          a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
Quat qnormalize(Quat q) {
  float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
  return l > 0 ? Quat{q.x / l, q.y / l, q.z / l, q.w / l} : Quat{0, 0, 0, 1};
}
}  // namespace

Vec3 acToGta(Vec3 a) { return {a.x, -a.z, a.y}; }
Vec3 gtaToAc(Vec3 g) { return {g.x, g.z, -g.y}; }

Quat acBasisToGtaQuat(Vec3 acForward, Vec3 acUp) {
  Vec3 f = normalize(acToGta(acForward));
  Vec3 u = normalize(acToGta(acUp));
  Vec3 r = normalize(cross(f, u));
  u = cross(r, f);  // re-orthogonalise
  // Rotation matrix columns: local X -> r, local Y -> f, local Z -> u.
  float m00 = r.x, m01 = f.x, m02 = u.x;
  float m10 = r.y, m11 = f.y, m12 = u.y;
  float m20 = r.z, m21 = f.z, m22 = u.z;
  float tr = m00 + m11 + m22;
  Quat q;
  if (tr > 0) {
    float s = std::sqrt(tr + 1.f) * 2;
    q = {(m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, 0.25f * s};
  } else if (m00 > m11 && m00 > m22) {
    float s = std::sqrt(1.f + m00 - m11 - m22) * 2;
    q = {0.25f * s, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s};
  } else if (m11 > m22) {
    float s = std::sqrt(1.f + m11 - m00 - m22) * 2;
    q = {(m01 + m10) / s, 0.25f * s, (m12 + m21) / s, (m02 - m20) / s};
  } else {
    float s = std::sqrt(1.f + m22 - m00 - m11) * 2;
    q = {(m02 + m20) / s, (m12 + m21) / s, 0.25f * s, (m10 - m01) / s};
  }
  return qnormalize(q);
}

Pose predict(const Pose& p, float age) {
  age = std::clamp(age, 0.f, kMaxPredictSeconds);
  Pose out = p;
  out.pos = add(p.pos, mul(p.vel, age));
  float w = length(p.angVel);
  float angle = w * age;
  if (angle > 1e-6f) {
    Vec3 axis = mul(p.angVel, 1.f / w);
    float s = std::sin(angle / 2);
    Quat d{axis.x * s, axis.y * s, axis.z * s, std::cos(angle / 2)};
    out.rot = qnormalize(qmul(d, p.rot));  // world-space angular velocity: pre-multiply
  }
  return out;
}

std::optional<Impulse> hitImpulse(Vec3 vCmd, Vec3 vAfter, float dt, float massKg, Vec3 contactGta,
                                  float secondsSinceReset) {
  if (secondsSinceReset < kHitResetQuietSeconds) return std::nullopt;
  Vec3 dv = sub(vAfter, vCmd);
  // GTA's own gravity step is not a hit: in free fall dv.z = -g*dt, resting on the ground dv.z = 0.
  // Anything in between is "no vertical hit"; only the part beyond free fall counts downward.
  float g = kGravity * dt;
  if (dv.z < -g) dv.z += g;
  else if (dv.z < 0) dv.z = 0;
  float m = length(dv);
  if (m < kHitMinDv) return std::nullopt;
  if (m > kHitMaxDv) dv = mul(dv, kHitMaxDv / m);
  return Impulse{gtaToAc(contactGta), gtaToAc(mul(dv, massKg))};
}

Vec3 collisionDv(Vec3 vBefore, Vec3 vAfter, Vec3 vOther, float m1, float m2, Vec3 away, float e, Vec3 r1, Vec3 r2,
                 float mu, Vec3 body, bool* snag, bool otherIsBefore, Vec3 square, bool* turned) {
  if (snag) *snag = false;
  if (turned) *turned = false;
  if (m1 <= 0 || m2 <= 0) return {0, 0, 0};
  Vec3 push = sub(vAfter, vBefore);
  push.z = 0;  // car-to-car hits are sideways; GTA's gravity and suspension are in z
  Vec3 n = length(push) > 0.2f ? normalize(push) : normalize(Vec3{away.x, away.y, 0});
  // GTA's step pushed the other one too (momentum: m1 dv1 = -m2 dv2): its velocity before the hit
  float share = std::min(m1 / m2, 5.f);
  Vec3 otherBefore = otherIsBefore ? vOther : add(vOther, mul(push, share));
  body.z = 0;
  bool scraping = false;
  if (length(square) > 0.5f) {  // straight into each other, whatever way GTA's first push points
    Vec3 rel = sub(vBefore, otherBefore);
    if (dot(rel, n) > kSquareShare * dot(rel, square)) {  // (both < 0: moving into each other)
      n = square;
      if (turned) *turned = true;
    }
  } else if (length(body) > 0.5f) {
    body = normalize(body);
    // Only while the cars slide past each other (their relative motion runs along the touching sides). GTA's push is
    // then tiny and points anywhere: 20 degrees off, times 118 km/h between you, came out as a crash (26 Dec: 171 ->
    // 130 km/h and +245 deg/s from a scrape). Driving into a car, also diagonally into its rear quarter, keeps it.
    Vec3 rel = sub(vBefore, otherBefore);
    rel.z = 0;
    float rl = length(rel);
    bool passing = rl > 1.f && std::fabs(dot(rel, body)) < 0.5f * rl;
    if (length(n) < 0.5f) {
      n = body;
    } else if (passing) {  // push as the bodies do
      if (snag) *snag = dot(n, body) < 0.7071f;
      n = body;
      scraping = true;
    }
  }
  if (length(n) < 0.5f) return {0, 0, 0};
  float closing = dot(sub(vBefore, otherBefore), n);  // < 0: moving into each other
  if (closing >= 0) return {0, 0, 0};
  // When GTA shoves overlapping cars apart hard (the first frame of some impacts), that guess of the other's speed
  // before the hit comes out too high. Two cars can't close faster than their speeds added up.
  float most = length(Vec3{vBefore.x, vBefore.y, 0}) + length(Vec3{vOther.x, vOther.y, 0}) + 1.f;
  closing = std::max(closing, -most);
  // impulse of two bodies that can turn: j = (1+e) closing / (1/m1 + 1/m2 + (r1 x n)^2/I1 + (r2 x n)^2/I2)
  float rn1 = r1.x * n.y - r1.y * n.x, rn2 = r2.x * n.y - r2.y * n.x;
  float denom = 1 / m1 + 1 / m2 + rn1 * rn1 / (m1 * kYawInertiaPerKg) + rn2 * rn2 / (m2 * kYawInertiaPerKg);
  float j = -(1 + e) * closing / denom;
  Vec3 dv = mul(n, j / m1);
  // Scraping along each other: friction along the contact against the sliding, at most mu x the push apart
  // (Coulomb), and never more than it takes to stop the sliding. Cars coming at each other that touch snag like metal
  // corners do (round 23: catching an oncoming car's corner slid you past it with a speed boost)
  if (mu > 0 && dot(vBefore, otherBefore) < 0 && length(vBefore) > 3.f && length(otherBefore) > 3.f)
    mu = std::max(mu, kOncomingFriction);
  // your front into a car going your way catches on it the same (round 26: "the car still glides past opponent cars
  // too much ... when it hits the front"); a touch beside you is a scrape, the setting as it is
  float sp = std::hypot(vBefore.x, vBefore.y);
  if (mu > 0 && sp > 3.f && (r1.x * vBefore.x + r1.y * vBefore.y) / sp > kFrontArm) mu = std::max(mu, kOncomingFriction);
  if (mu > 0) {
    Vec3 rel = sub(vBefore, otherBefore);
    rel.z = 0;
    Vec3 slide = sub(rel, mul(n, dot(rel, n)));
    float s = length(slide);
    if (s > 0.1f) {
      Vec3 t = mul(slide, 1.f / s);
      float rt1 = r1.x * t.y - r1.y * t.x, rt2 = r2.x * t.y - r2.y * t.x;
      float dt = 1 / m1 + 1 / m2 + rt1 * rt1 / (m1 * kYawInertiaPerKg) + rt2 * rt2 / (m2 * kYawInertiaPerKg);
      float jt = mu * j;
      if (scraping) jt = std::max(jt, m1 * std::min(kScrapeMost, kScrapeDrag * mu * s));  // metal on metal
      jt = std::min(s / dt, jt);
      dv = sub(dv, mul(t, jt / m1));
    }
  }
  return dv;
}

OtherPush otherResponse(Vec3 ourDv, Vec3 push, float m1, float m2eff, float m2, Vec3 contact, Vec3 oc, float k) {
  if (m1 <= 0 || m2eff <= 0 || m2 <= 0 || k <= 0) return {{0, 0, 0}, 0};
  Vec3 target = mul(Vec3{ourDv.x, ourDv.y, 0}, -m1 / m2eff);
  float len = length(target);
  if (len < 1e-3f) return {{0, 0, 0}, 0};
  Vec3 n = mul(target, 1.f / len);
  Vec3 given = mul(Vec3{push.x, push.y, 0}, -std::min(m1 / m2eff, 5.f));
  float extra = std::max(0.f, dot(sub(target, given), n));  // never take back what GTA already gave it
  Vec3 r = sub(contact, oc);
  // yaw: (r x dv) . z over a typical car's inertia per kg ((4.6^2 + 1.9^2) / 12)
  float spin = (r.x * target.y - r.y * target.x) / kYawInertiaPerKg;
  return {mul(n, extra * k), spin * k};
}

Vec3 contactOnBox(Vec3 c, Quat q, Vec3 half, Vec3 o) {
  Quat inv{-q.x, -q.y, -q.z, q.w};
  Vec3 d = rotate(inv, sub(o, c));  // towards the other car, in our car's own axes
  d.z = 0;                          // hits are sideways: keep the point at the car's own height
  float s = 0;
  if (half.x > 0) s = std::max(s, std::fabs(d.x) / half.x);
  if (half.y > 0) s = std::max(s, std::fabs(d.y) / half.y);
  if (s <= 1e-6f) return c;
  return add(c, rotate(q, mul(d, 1.f / s)));
}

Vec3 touchPoint(Vec3 c1, Quat q1, Vec3 h1, Vec3 c2, Quat q2, Vec3 h2) {
  // the other car's outline in our car's own axes, cut off at each side of our box
  struct P { float x, y; };
  Quat inv{-q1.x, -q1.y, -q1.z, q1.w};
  P shape[12];  // 4 corners, and each cut adds one at most
  int n = 0;
  for (auto [i, j] : {P{1, 1}, P{-1, 1}, P{-1, -1}, P{1, -1}}) {
    Vec3 v = rotate(inv, sub(add(c2, rotate(q2, {i * h2.x, j * h2.y, 0})), c1));
    shape[n++] = {v.x, v.y};
  }
  for (int cut = 0; cut < 4; cut++) {
    float sign = cut < 2 ? 1.f : -1.f, limit = cut % 2 ? h1.y : h1.x;
    auto inside = [&](P v) { return limit - sign * (cut % 2 ? v.y : v.x); };
    P kept[12];
    int k = 0;
    for (int i = 0; i < n; i++) {
      P u = shape[i], v = shape[(i + 1) % n];
      float du = inside(u), dv = inside(v);
      if (du >= 0) kept[k++] = u;
      if ((du >= 0) != (dv >= 0)) {
        float t = du / (du - dv);
        kept[k++] = {u.x + (v.x - u.x) * t, u.y + (v.y - u.y) * t};
      }
    }
    n = k;
    std::copy(kept, kept + k, shape);
  }
  float area = 0, x = 0, y = 0;  // (twice the area; its middle)
  for (int i = 0; i < n; i++) {
    P u = shape[i], v = shape[(i + 1) % n];
    float a = u.x * v.y - u.y * v.x;
    area += a;
    x += (u.x + v.x) * a;
    y += (u.y + v.y) * a;
  }
  if (std::fabs(area) < 1e-3f) return contactOnBox(c1, q1, h1, c2);
  return add(c1, rotate(q1, {x / (3 * area), y / (3 * area), 0}));
}

Vec3 hitPoint(Vec3 c1, Quat q1, Vec3 h1, Vec3 c2, Quat q2, Vec3 h2, Vec3 square) {
  Vec3 fw = rotate(q1, {0, 1, 0});
  if (length(square) > 0.5f && dot(square, fw) < -0.7f) return contactOnBox(c1, q1, h1, c2);  // our nose met it
  return touchPoint(c1, q1, h1, c2, q2, h2);
}

float scrapeFriction(float mu, Vec3 c1, Vec3 c2, Vec3 rel, Vec3 square) {
  if (length(square) > 0.5f) return mu;
  bool leaving = (c2.x - c1.x) * rel.x + (c2.y - c1.y) * rel.y < 0;
  return leaving ? 0.f : mu;
}

Vec3 bodyNormal(Vec3 c1, Quat q1, Vec3 h1, Vec3 c2, Quat q2, Vec3 h2) {
  auto flat = [](Vec3 v) { v.z = 0; float l = length(v); return l > 1e-4f ? mul(v, 1.f / l) : Vec3{0, 0, 0}; };
  Vec3 ax[4] = {flat(rotate(q1, {1, 0, 0})), flat(rotate(q1, {0, 1, 0})), flat(rotate(q2, {1, 0, 0})),
                flat(rotate(q2, {0, 1, 0}))};
  Vec3 d{c1.x - c2.x, c1.y - c2.y, 0};
  float best = 1e9f;
  Vec3 n{0, 0, 0};
  for (const Vec3& a : ax) {
    if (length(a) < 0.5f) continue;
    float r1 = h1.x * std::fabs(dot(ax[0], a)) + h1.y * std::fabs(dot(ax[1], a));
    float r2 = h2.x * std::fabs(dot(ax[2], a)) + h2.y * std::fabs(dot(ax[3], a));
    float along = dot(d, a);
    float overlap = r1 + r2 - std::fabs(along);
    if (overlap < best) { best = overlap; n = along >= 0 ? a : mul(a, -1.f); }
  }
  return n;
}

Vec3 outwardPush(Vec3 push, Vec3 c1, Quat q1, Vec3 h1, Vec3 c2, Quat q2, Vec3 h2) {
  float hard = std::hypot(push.x, push.y);
  if (hard < 1e-3f) return push;
  auto flat = [](Vec3 v) { v.z = 0; float l = length(v); return l > 1e-4f ? mul(v, 1.f / l) : Vec3{0, 0, 0}; };
  Vec3 ax[4] = {flat(rotate(q1, {1, 0, 0})), flat(rotate(q1, {0, 1, 0})), flat(rotate(q2, {1, 0, 0})),
                flat(rotate(q2, {0, 1, 0}))};
  Vec3 d{c1.x - c2.x, c1.y - c2.y, 0};
  Vec3 p = mul(Vec3{push.x, push.y, 0}, 1.f / hard);
  bool cut = false;
  for (int round = 0; round < 3; round++) {  // (taking one part out can bring a little of another back)
    for (const Vec3& a : ax) {
      float reach = h1.x * std::fabs(dot(ax[0], a)) + h1.y * std::fabs(dot(ax[1], a)) +
                    h2.x * std::fabs(dot(ax[2], a)) + h2.y * std::fabs(dot(ax[3], a));
      float apart = dot(d, a);
      if (std::fabs(apart) < kBesideShare * reach) continue;  // not beside each other this way: any direction can be
      Vec3 out = apart >= 0 ? a : mul(a, -1.f);
      float in = dot(p, out);
      if (in < -1e-4f) { p = sub(p, mul(out, in)); cut = true; }
    }
  }
  if (!cut) return push;
  float left = length(p);
  Vec3 n = left > 0.05f ? mul(p, 1.f / left) : bodyNormal(c1, q1, h1, c2, q2, h2);  // all of it inwards: as bodies do
  return {n.x * hard, n.y * hard, push.z};
}

Vec3 passingNormal(Vec3 c1, Quat q1, Vec3 h1, Vec3 c2, Quat q2, Vec3 h2) {
  Vec3 f1 = rotate(q1, {0, 1, 0}), f2 = rotate(q2, {0, 1, 0});
  f1.z = f2.z = 0;
  if (length(f1) < 0.5f || length(f2) < 0.5f) return {0, 0, 0};
  f1 = normalize(f1);
  f2 = normalize(f2);
  if (std::fabs(dot(f1, f2)) < 0.906f) return {0, 0, 0};  // not parallel
  Vec3 n = bodyNormal(c1, q1, h1, c2, q2, h2);
  if (std::fabs(dot(n, f1)) > 0.5f) return {0, 0, 0};  // nose to tail, not side by side
  return n;
}

Vec3 squareNormal(Vec3 c1, Quat q1, Vec3 h1, Vec3 c2, Quat q2, Vec3 h2, Vec3 rel) {
  const Vec3 none{0, 0, 0};
  rel.z = 0;
  float speed = length(rel);
  if (speed < kSquareFrom) return none;
  auto flat = [](Vec3 v) { v.z = 0; float l = length(v); return l > 1e-4f ? mul(v, 1.f / l) : Vec3{0, 0, 0}; };
  Vec3 ax[4] = {flat(rotate(q1, {1, 0, 0})), flat(rotate(q1, {0, 1, 0})), flat(rotate(q2, {1, 0, 0})),
                flat(rotate(q2, {0, 1, 0}))};
  Vec3 d{c1.x - c2.x, c1.y - c2.y, 0};
  float over[4];  // how far the boxes overlap along each axis
  int met = -1;
  float since = 1e9f, closing = 0;  // s since they began to overlap across that side, at this speed
  Vec3 n = none;
  for (int i = 0; i < 4; i++) {
    if (length(ax[i]) < 0.5f) return none;
    float along = dot(d, ax[i]);
    over[i] = h1.x * std::fabs(dot(ax[0], ax[i])) + h1.y * std::fabs(dot(ax[1], ax[i])) +
              h2.x * std::fabs(dot(ax[2], ax[i])) + h2.y * std::fabs(dot(ax[3], ax[i])) - std::fabs(along);
    Vec3 out = along >= 0 ? ax[i] : mul(ax[i], -1.f);
    float in = -dot(rel, out);
    if (in > 0.1f && over[i] / in < since) { since = over[i] / in; met = i; closing = in; n = out; }
  }
  if (met < 0 || closing < 0.5f * speed) return none;             // not mainly towards that side
  if (over[met] > std::max(0.6f, 0.06f * closing)) return none;   // that side is long behind (a few frames at most)
  for (int i = 0; i < 4; i++)
    if (std::fabs(dot(ax[i], n)) < 0.5f && over[i] < kSquareBeside) return none;  // only corners or mirrors in the way
  return n;
}

bool isOffSurface(float carZ, float groundZ) { return carZ < groundZ - kOffSurfaceMeters; }

Vec3 angularVelocity(Quat from, Quat to, float dt) {
  if (dt <= 0) return {0, 0, 0};
  Quat inv{-from.x, -from.y, -from.z, from.w};
  Quat d = qmul(to, inv);  // world-space delta, matching predict()'s pre-multiply
  if (d.w < 0) d = {-d.x, -d.y, -d.z, -d.w};
  float s = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
  if (s < 1e-7f) return {0, 0, 0};
  float angle = 2 * std::atan2(s, d.w);
  return mul(Vec3{d.x / s, d.y / s, d.z / s}, angle / dt);
}

float gtaHeadingDeg(Vec3 f) {
  float h = std::atan2(-f.x, f.y) * 57.29577951f;
  return h < 0 ? h + 360.f : h;
}

bool validBasis(Vec3 f, Vec3 u) {
  float lf = length(f), lu = length(u);
  if (lf < 0.5f || lf > 1.5f || lu < 0.5f || lu > 1.5f) return false;
  return length(cross(f, u)) > 0.5f * lf * lu;
}

Vec3 rotate(Quat q, Vec3 v) {
  Quat p{v.x, v.y, v.z, 0};
  Quat r = qmul(qmul(q, p), Quat{-q.x, -q.y, -q.z, q.w});
  return {r.x, r.y, r.z};
}

Follow followVelocity(Vec3 target, Vec3 current, Vec3 targetVel, float gain, float snapMeters) {
  Vec3 err = sub(target, current);
  if (length(err) > snapMeters) return {true, targetVel};
  return {false, add(targetVel, mul(err, gain))};
}

bool scrapeSameWay(Vec3 v, Vec3 vOther, Vec3 body) {
  v.z = body.z = 0;
  float speed = length(v), across = length(body);
  if (speed < 3.f || across < 0.5f) return false;
  return dot(v, vOther) > speed * speed / 3 && std::fabs(dot(v, body)) < 0.35f * speed * across;
}

Vec3 calmCatchUp(Vec3 follow, Vec3 acVel, Vec3 taken, bool& calm, bool scrape) {
  float speed = std::hypot(acVel.x, acVel.y);
  if (speed < 0.5f) return follow;  // no way it goes to catch up along
  Vec3 way{acVel.x / speed, acVel.y / speed, 0};
  float extra = dot(sub(follow, acVel), way), most = scrape ? kScrapeCatchUp : kCatchUp + kCatchUpShare * speed;
  if (extra <= most) { calm = false; return follow; }
  return sub(follow, mul(way, std::max(0.f, extra - most - std::max(0.f, dot(taken, way)))));
}

float steerInputValue(float bias) { return std::clamp(0.5f - 0.5f * bias, 0.f, 1.f); }
