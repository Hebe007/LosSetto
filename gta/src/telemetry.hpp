// Telemetry panel on GTA's screen: gear, speed, real rpm with shift colours, a throttle/brake graph, tyre
// temperatures (coloured), pressures and wear, fuel, ABS/TC lights, turbo boost. Drawn from what AC sends.
#pragma once
#include <string>
#include <vector>
#include "link_client.hpp"

class Canvas {
 public:
  virtual ~Canvas() = default;
  // rectangle by its centre and size, screen 0..1; colour 0..255
  virtual void rect(float cx, float cy, float w, float h, int r, int g, int b, int a) = 0;
  virtual void label(float x, float y, const std::string& s, float scale) = 0;  // centred text
};

struct Rgb { int r, g, b; };
Rgb tyreColour(float celsius);   // blue cold .. green working .. orange/red hot
Rgb rpmColour(float share);      // green .. yellow near the limit .. red at it

struct TelemetryOptions {
  float x = 0.90f, y = 0.80f;    // panel centre, screen 0..1 (telemetry_x, telemetry_y)
  float size = 0.75f;            // 1 = the original size (telemetry_size)
  float units = 3.6f;            // m/s -> shown speed: 3.6 km/h, 2.237 mph
  const char* unitName = "km/h";
  double graphSeconds = 4.0;     // how much throttle/brake history the graph shows
};

class Telemetry {
 public:
  void sample(double now, float gas, float brake);  // every frame
  void draw(Canvas& c, const LinkFrame& f, const TelemetryOptions& o) const;

 private:
  // A pedal's line, in pieces made as the samples come in (so they never change while the graph scrolls). A piece goes on
  // as long as it's no thicker than the line, one way or the other: nearly level, or straight up or down.
  struct Piece { double from, to; float lo, hi, end; };
  std::vector<Piece> line_[2];  // throttle, brake
  double sampled_ = -1;
  double now_ = 0;
};
