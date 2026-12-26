// Car matching: the GTA car that looks most like your AC car (Shift+F8, or F8 with F6 "GTA car like the AC car").
// A lookalike list (the player's own Documents\GtaAcLink\car_match.txt first, then the built-in one), else a GTA car
// of the same kind (drift, rally, truck, classic, race, muscle, super, compact, sports), the same one every time.
#pragma once
#include <string>
#include <vector>

struct CarInfo {  // what the AC app tells about the AC car (its ui_car.json)
  std::string id, name, brand, tags;  // folder, shown name, brand, "class,tag,tag" (lowercase)
  float bhp = 0, kg = 0;              // 0 = unknown
  int year = 0;
};
struct MatchRule {
  std::vector<std::string> words;  // all of them in "brand name folder" (lowercase words)
  std::string model;               // the GTA model
};
// one rule per line: "words ... = gta_model"; '#' starts a comment; bad lines are skipped
std::vector<MatchRule> parseMatchList(const std::string& text);
const std::vector<MatchRule>& builtInMatchList();
struct CarMatch {
  std::string model, why;  // why: "list: bmw m3 e30" or "kind: drift"
};
// own: the player's rules (searched first); then the built-in list; then the kind
CarMatch matchCar(const CarInfo& car, const std::vector<MatchRule>& own);
std::string carKind(const CarInfo& car);
