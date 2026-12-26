// Looking for where GTA keeps each wheel's own steering angle (for GTA V Enhanced nobody has published where it
// is). Every frame, every float slot of every wheel (of every list of wheels the vehicle seems to have) is compared
// with the steering we ask GTA for: a slot holding a front wheel's angle follows it closely. Kept apart for standing
// still and for moving, to see whether GTA updates its wheels while the car stands. Test tool (F6 "Steering test").
#pragma once
#include <cstddef>
#include <vector>

class SteerScan {
 public:
  static constexpr int kSlots = 256;  // floats looked at per wheel (offsets 0x000 .. 0x3FC)
  static constexpr int kMaxLists = 4, kMaxWheels = 8;
  void reset(int lists, int wheels);
  int lists() const { return lists_; }
  int wheels() const { return wheels_; }
  // asked: the steering angle we asked for (radians); value: what's in that slot now
  void add(int list, int wheel, int slot, float asked, float value, bool moving);
  long samples(bool moving) const { return samples_[moving ? 1 : 0]; }
  void frameDone(bool moving) { samples_[moving ? 1 : 0]++; }
  struct Hit {
    int list = 0, wheel = 0, slot = 0;
    double corr = 0, slope = 0;  // how closely it follows (-1..1), and how much of the asked angle it shows
    long n = 0;
  };
  Hit at(int list, int wheel, int slot, bool moving) const;
  // the slots that follow the steering best (|corr| >= minCorr, the slot actually changing), best first
  std::vector<Hit> best(bool moving, double minCorr, size_t count) const;

 private:
  struct Stat { double n = 0, sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0; };
  size_t index(int list, int wheel, int slot, bool moving) const;
  int lists_ = 0, wheels_ = 0;
  std::vector<Stat> stats_;
  long samples_[2] = {0, 0};
};
