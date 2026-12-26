#include "fuel.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

float Fuel::update(double now, float fuel, float maxFuel, float speedKmh, Vec3 pos) {
  hud_.clear();
  if (maxFuel <= 0) return 0;
  float share = fuel / maxFuel;
  char b[128];

  // pay for what actually went into the tank
  if (filling_ && lastFuel_ >= 0 && fuel > lastFuel_) {
    float got = fuel - lastFuel_;
    added_ += got;
    unpaid_ += got * opt_.pricePerLitre;
    cost_ += got * opt_.pricePerLitre;
    int whole = static_cast<int>(unpaid_);
    if (whole > 0 && w_.money() >= 0) { w_.addMoney(-whole); unpaid_ -= whole; }
  }
  lastFuel_ = fuel;

  if (now - lastLook_ > 0.5) { nearPump_ = w_.nearPump(pos, opt_.pumpRadius); lastLook_ = now; }
  bool stopped = nearPump_ && speedKmh < 3.f;
  if (!stopped) {
    stoppedSince_ = -1;
    if (filling_) {  // drove off
      filling_ = false;
      std::snprintf(b, sizeof b, "Refuelled %.1f L for $%.0f", added_, cost_);
      done_ = b;
      doneUntil_ = now + 4;
    }
  } else if (stoppedSince_ < 0) {
    stoppedSince_ = now;
  }

  float add = 0;
  if (!filling_ && stoppedSince_ >= 0 && share < 0.98f) {
    if (now - stoppedSince_ > opt_.waitAtPump) { filling_ = true; added_ = 0; cost_ = 0; unpaid_ = 0; lastSend_ = 0; }
    else hud_.push_back("Gas station: stay stopped to refuel");
  }
  if (filling_) {
    float room = maxFuel - fuel;
    int cash = w_.money();
    bool broke = opt_.pricePerLitre > 0 && cash >= 0 && cash < opt_.pricePerLitre;
    if (room < 0.1f || broke) {
      filling_ = false;
      std::snprintf(b, sizeof b, "%s %.1f L for $%.0f", broke ? "Out of money - refuelled" : "Tank full - refuelled", added_, cost_);
      done_ = b;
      doneUntil_ = now + 5;
    } else {
      if (now - lastSend_ >= 0.25) { add = std::min(room, opt_.litresPerSecond * 0.25f); lastSend_ = now; }
      std::snprintf(b, sizeof b, "Refuelling  %.1f / %.0f L   $%.0f   (drive off to stop)", fuel, maxFuel, cost_);
      hud_.push_back(b);
    }
  }
  if (now < doneUntil_) hud_.push_back(done_);

  // low fuel: where's the nearest station
  bool low = share < opt_.lowShare && !filling_;
  if (low) {
    Vec3 st;
    if (w_.nearestStation(pos, st)) {
      std::snprintf(b, sizeof b, "%s  %.1f L left - nearest gas station %.1f km (flashing on the map)",
                    fuel < 0.2f ? "OUT OF FUEL" : "LOW FUEL", fuel, std::hypot(st.x - pos.x, st.y - pos.y) / 1000.f);
    } else {
      std::snprintf(b, sizeof b, "%s  %.1f L left", fuel < 0.2f ? "OUT OF FUEL" : "LOW FUEL", fuel);
    }
    hud_.push_back(b);
  }
  if (low != flashing_) { w_.flashStation(low); flashing_ = low; }
  return add;
}
