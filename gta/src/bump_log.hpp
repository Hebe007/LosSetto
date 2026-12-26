// Bumps the AC car meets: a sudden jolt up or down (or of the nose) at speed. Each one goes into
// Documents\GtaAcLink\gta_link_bumps.txt, so a drive over a bad spot says exactly where AC's wheels met something,
// what was under them and whether GTA's road is at the same height there (round 26: the track builder's deck at both
// reported bridges measured smooth, so the bumps still felt had to be caught where they happen).
#pragma once
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include "link_math.hpp"

constexpr float kBumpFromKmh = 30.f;    // slower than this: nothing logged (parking, crawling over kerbs)
constexpr float kBumpG = 0.8f;          // up/down speed changing this fast (in g, over kBumpWindow): a jolt
constexpr float kBumpNoseDegS = 40.f;   // ... or the nose's pitching speed changing this much (deg/s) over it
constexpr double kBumpWindow = 0.1;     // s
constexpr double kBumpQuiet = 0.25;     // s without a jolt: the bump is over (a rough patch is one line)
constexpr double kBumpGap = 1.0;        // s between two logged bumps at least
constexpr int kBumpMostPerSession = 300;

struct Bump {
  Vec3 pos;           // the car's middle (GTA) at the bump
  float speedKmh;
  float headingDeg;   // GTA heading (0 north, 90 west)
  float g;            // up/down speed's change, in g: + kicked up, - dropped
  float noseDegS;     // pitching speed's change (deg/s): + nose up, - nose down
  float roadZ;        // AC's road under the car there (NaN: unknown)
  uint8_t surface[4];  // under the wheels FL, FR, RL, RR (LinkSurface codes)
};

class BumpWatch {
 public:
  // Every frame the car follows AC. A bump comes out once it's over (its hardest moment).
  std::optional<Bump> feed(double now, const Pose& p, float speedKmh, float rideHeight, const uint8_t surface[4]);
  void reset();  // linked anew, teleported, reset: start over

 private:
  struct Sample { double t; Vec3 pos; float vz, pitch, heading, roadZ; uint8_t surface[4]; };
  std::deque<Sample> hist_;
  std::optional<Bump> peak_;
  float peakScore_ = 0;
  double peakAt_ = -1, lastJolt_ = -1, lastLogged_ = -100;
  int logged_ = 0;
};

// The line for the log (without the time): where, how fast, which way, how hard, the wheels, and GTA's road there.
std::string bumpText(const Bump& b, bool haveGtaGround, float gtaGroundZ);
