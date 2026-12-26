#include "link_client.hpp"
#include <cstdio>

LinkFrame LinkClient::update(const volatile LinkState* raw, double now) {
  LinkFrame f;
  if (!raw) return f;
  LinkState s{};
  if (!seqRead(raw, s)) {
    if (!have_) { f.problem = "writer busy (seq " + std::to_string(static_cast<uint32_t>(raw->seq)) + ")"; return f; }
    s = last_;  // writer busy this instant: reuse the last good state
  }
  if (s.magic != LINK_MAGIC) { f.problem = "wrong magic " + std::to_string(s.magic); return f; }
  if (s.version != LINK_VERSION) { f.problem = "version " + std::to_string(s.version) + ", expected " + std::to_string(LINK_VERSION); return f; }
  Vec3 fwd{s.fwd[0], s.fwd[1], s.fwd[2]}, up{s.up[0], s.up[1], s.up[2]};
  if (!validBasis(fwd, up)) {
    char b[128];
    std::snprintf(b, sizeof b, "bad direction fwd %.2f %.2f %.2f up %.2f %.2f %.2f", fwd.x, fwd.y, fwd.z, up.x, up.y, up.z);
    f.problem = b;
    return f;
  }

  stale_.onRead(s.seq, now);
  if (!have_ || s.seq != last_.seq) {
    Quat r = acBasisToGtaQuat(fwd, up);
    // Angular velocity from successive orientations: needs no assumption about AC's axis handedness.
    bool sameRun = have_ && s.resetCounter == last_.resetCounter;
    angVel_ = sameRun ? angularVelocity(rot_, r, static_cast<float>(now - changedAt_)) : Vec3{0, 0, 0};
    rot_ = r;
    changedAt_ = now;
    last_ = s;
    have_ = true;
  }

  f.connected = true;
  f.fresh = !stale_.stale(now);
  Pose p{acToGta({last_.pos[0], last_.pos[1], last_.pos[2]}), rot_,
         acToGta({last_.vel[0], last_.vel[1], last_.vel[2]}), angVel_};
  f.pose = f.fresh ? predict(p, static_cast<float>(now - changedAt_)) : p;
  f.headingDeg = gtaHeadingDeg(acToGta({last_.fwd[0], last_.fwd[1], last_.fwd[2]}));
  f.speedKmh = last_.speedKmh;
  f.rpm = last_.rpm;
  f.massKg = last_.massKg;
  f.gear = last_.gear;
  f.resetCounter = last_.resetCounter;
  f.rideHeight = last_.rideHeight;
  f.steerDeg = last_.steerDeg;
  f.steerLockDeg = last_.steerLockDeg;
  f.gas = last_.gas;
  f.brake = last_.brake;
  f.teleportAck = last_.teleportAck;
  f.teleportStatus = last_.teleportStatus;
  f.tyresBlown = last_.tyresBlown;
  f.fuel = last_.fuel;
  f.maxFuel = last_.maxFuel;
  f.rpmLimiter = last_.rpmLimiter;
  f.turboBoost = last_.turboBoost;
  for (int i = 0; i < 4; i++) {
    f.tyreTempC[i] = last_.tyreTempC[i];
    f.tyrePsi[i] = last_.tyrePsi[i];
    f.tyreWear[i] = last_.tyreWear[i];
  }
  f.wheelAngleDeg = last_.wheelAngleDeg > -90.f && last_.wheelAngleDeg < 90.f ? last_.wheelAngleDeg : NAN;
  for (int i = 0; i < kCarNameChars; i++) {  // printable characters up to the first 0
    char c = static_cast<char>((last_.carName[i / 4] >> (8 * (i % 4))) & 0xFF);
    if (c == 0) break;
    f.carName += c >= 32 && c < 127 && c != '|' ? c : '_';
  }
  auto unpack = [](const uint32_t* w, int n) {  // printable characters up to the first 0
    std::string out;
    for (int i = 0; i < n * 4; i++) {
      char c = static_cast<char>((w[i / 4] >> (8 * (i % 4))) & 0xFF);
      if (c == 0) break;
      out += c >= 32 && c < 127 && c != '|' ? c : '_';
    }
    return out;
  };
  f.carTitle = unpack(last_.carTitle, 12);
  f.carBrand = unpack(last_.carBrand, 6);
  f.carTags = unpack(last_.carTags, 16);
  f.carBhp = last_.carBhp > 0 && last_.carBhp < 5000 ? last_.carBhp : 0;
  f.carKg = last_.carKg > 0 && last_.carKg < 100000 ? last_.carKg : 0;
  f.carYear = last_.carYear < 3000 ? static_cast<int>(last_.carYear) : 0;
  for (int i = 0; i < 4; i++) {
    f.surfaceGrip[i] = last_.surfaceGrip[i] > 0.f && last_.surfaceGrip[i] < 5.f ? last_.surfaceGrip[i] : 0.f;
    f.surfaceType[i] = static_cast<uint8_t>((last_.surfaceTypes >> (8 * i)) & 0xFFu);
  }
  f.absActive = (last_.flags & 1u) != 0;
  f.tcActive = (last_.flags & 2u) != 0;
  f.velAc = {last_.vel[0], last_.vel[1], last_.vel[2]};
  f.fwdAc = {last_.fwd[0], last_.fwd[1], last_.fwd[2]};
  f.upAc = {last_.up[0], last_.up[1], last_.up[2]};
  return f;
}
