#include "race.hpp"
#include "drift.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace {
float dist2d(Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.y - b.y); }
constexpr double kCountdown = 3.0;
constexpr double kResultsSeconds = 15.0;
constexpr double kWaitAfterPlayer = 25.0;     // after you finish, how long the rest get to finish
constexpr double kWaitAfterRacers = 120.0;    // after all AI finished, how long you get
constexpr double kMaxRace = 45 * 60.0;
constexpr size_t kPaceWindow = 25;         // your pace: path points looked at ahead of the last one you passed ...
constexpr float kPaceNear = 30.f;          // ... and how near counts as passing one
constexpr float kZoneShowMeters = 200.f;  // drift zones within this are drawn on the road ...
constexpr float kZoneDotEvery = 6.f;      // ... a dot about this often along them
constexpr float kHalfLane = 1.75f;       // a narrow road's own lane: this far right of its centre
constexpr double kYieldSeconds = 2.5;    // ... where it stays this long after seeing a car on the centre line
constexpr int kOncomingOk = 512;         // GTA driving flag: may drive into oncoming lanes (narrow roads)
constexpr float kBailClear = 2.5f;       // a car this close to a moved line's spot ahead (oncoming): back in
constexpr float kHoldBehind = 12.f;      // this close behind you, on your line and unable to pass: your speed
constexpr float kOffroadPace = 0.85f;    // opponents' speed where the course leaves the road (you're on gravel)
constexpr float kWholeRoadMax = 5.f;     // no traffic, a wide road: the line up to this far over to its middle
constexpr float kStraightAhead = 80.f;   // no traffic: on a straight (no bend over this far ahead ...
constexpr float kStraightDeg = 12.f;     // ... sharper than this) an opponent is driven straight to its own line
constexpr float kGridSnap = 12.f;        // a grid place off the road moves to a road node this close
constexpr float kGridCarLength = 6.f, kGridCarWidth = 2.8f;  // two grid places closer than this: touching
constexpr float kDefendRange = 20.f;     // you closing on it from this close: it covers your line
constexpr float kDefendLaneMax[4] = {0.f, 2.f, 3.f, 3.f};  // ... at most this far off the racing line (easy: never,
                                                             // round 19: "they don't leave space to pass")
constexpr float kPassLane = 3.5f, kPassLaneMax = 4.5f;  // passing: this far beside the car ahead
constexpr float kLaneRate[4] = {0.6f, 0.8f, 1.0f, 1.5f};  // m/s a line moves sideways: easy .. chaotic
constexpr float kLaneRedrive = 0.25f;    // a new drive order once the line has moved this much ...
constexpr double kLaneRedriveEvery = 0.25;  // ... at most this often (re-tasking GTA's AI every frame stutters)
constexpr float kFightMinSpeed = 5.f;      // you slower than this (crashed, stopped): nobody defends or passes you
constexpr float kBackwardsCos = -0.5f;      // an opponent pointing over 120 degrees away from its next point ...
constexpr double kBackwardsSeconds = 2.0;   // ... this long is turned round (not a hairpin: those take less)
constexpr float kDotEvery = 20.f;          // a recorded route's line on the map: a dot every 20 m along it ...
constexpr float kDotsAhead = 2000.f;       // ... this far ahead of you ...
constexpr size_t kLineRedraw = 5;          // ... drawn again every this many points you pass (the same spots)
constexpr float kDriftDotsAhead = 600.f;   // a drift track's: only this far ahead (it winds round itself)
// traffic (spec 2026-12-02-race-traffic-design.md)
constexpr float kSeeSeconds = 3.f, kSeeMin = 20.f, kSeeMax = 70.f;  // in its way: closing on it within 3 s (20-70 m)
constexpr float kCarHalf = 1.f, kSideMargin = 0.4f;  // an opponent's half width, and room to spare beside a thing
constexpr float kDodgeLane = 3.5f, kDodgeMax = 5.5f;  // round it: a lane this far beside it (at most this far out)
constexpr float kDodgeRate = 3.f, kDodgeBackRate = 2.f;  // m/s sideways round it, and back onto its line after
constexpr float kDodgePast = 8.f;           // back once the thing is this far behind it
constexpr float kLaneClose = 6.f;           // a lane is free: nobody in it comes this close while it gets past ...
constexpr float kLanePast = 15.f;           // ... up to this far past the thing
constexpr float kLaneKeep = 4.f;            // ... and once going round, on unless one comes this close (no flip-flop)
constexpr float kFollowKeep = 70.f;         // following something: while it's closer than this
constexpr float kFollowBrake = 6.f;         // m/s2: following starts where it can still slow down like this
constexpr double kFollowMax = 6.0;          // at most this long behind the same thing standing still (then GTA's AI
                                            // steers round it, and the stuck rules)
constexpr float kCreep = 4.5f;              // m/s behind something standing still with no lane free: on slowly (GTA's
                                            // AI steers round it; 2 Dec: waiting there looked like stopping for nothing)
constexpr float kWhereItIs = 1.f;           // in its way: on its line, and within this much more of where it really is
// two opponents: the one further along the course goes first; level within kLevelTie (m), the quicker by more than
// kLevelSpeed (m/s), else the one higher on the grid. Level and touching (within kBesideAlong along, beside within
// the cars' widths), the other gives way.
constexpr float kLevelTie = 3.f, kLevelSpeed = 0.5f, kBesideAlong = 5.f;
constexpr float kStartRadius = 60.f;          // how close to a route's start you must be
constexpr float kArrivedRadius = 25.f;        // after a teleport to the start: there (the car is held still meanwhile)
constexpr float kRejoinBehind = 200.f;        // an opponent this far behind you ...
constexpr double kRejoinSeconds = 4.0;        // ... for this long is put back into the race ...
constexpr float kRejoinGap = 100.f;           // ... this far behind you, on its path (out of sight in first person)
constexpr float kRejoinAway = 90.f;
constexpr float kRejoinStuckSpeed = 5.f;      // ... only if it's stuck there (slower than this), not just slow           // ... and never closer to you than this in a straight line
constexpr double kArriveSeconds = 3.0;        // ... and long enough for the AC car to be moved there too
constexpr float kCircuitRadius = 80.f;        // a route that ends this close to its start is a circuit
constexpr float kRecordTurnDeg = 40.f;        // a turn this sharp drops a checkpoint early
constexpr float kRecordMinGap = 30.f;
}  // namespace

std::string raceTime(double s) {
  if (s < 0) return "DNF";
  int m = static_cast<int>(s / 60);
  char b[32];
  std::snprintf(b, sizeof b, "%d:%04.1f", m, s - m * 60);
  return b;
}

static std::string deltaTime(double d) {
  char b[32];
  std::snprintf(b, sizeof b, "%+.2f", d);
  return b;
}

std::string routesToText(const std::vector<Route>& routes) {
  std::string out;
  char b[64];
  for (auto& r : routes) {
    out += r.name + "|";
    for (size_t i = 0; i < r.pts.size(); i++) {
      std::snprintf(b, sizeof b, "%s%.1f,%.1f,%.1f", i ? ";" : "", r.pts[i].x, r.pts[i].y, r.pts[i].z);
      out += b;
    }
    if (r.drift) {  // a third field: "drift:" and its zones as point index ranges, each with its width ("@14")
      out += "|drift:";
      for (size_t i = 0; i < r.zones.size(); i++) {
        out += (i ? ";" : "") + std::to_string(r.zones[i].first) + "-" + std::to_string(r.zones[i].second);
        std::snprintf(b, sizeof b, "@%.0f", i < r.widths.size() ? r.widths[i] : kZoneWidth);
        out += b;
      }
    }
    out += "\n";
  }
  return out;
}

std::vector<Route> routesFromText(const std::string& text) {
  std::vector<Route> out;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    size_t bar = line.find('|');
    if (bar == std::string::npos || bar == 0) continue;
    Route r{line.substr(0, bar), {}};
    std::string rest = line.substr(bar + 1), extra;
    size_t bar2 = rest.find('|');
    if (bar2 != std::string::npos) { extra = rest.substr(bar2 + 1); rest = rest.substr(0, bar2); }
    if (extra.rfind("drift:", 0) == 0) {
      r.drift = true;
      std::istringstream zs(extra.substr(6));
      std::string z;
      while (std::getline(zs, z, ';')) {
        unsigned long a = 0, b = 0;
        float wd = kZoneWidth;
        int got = std::sscanf(z.c_str(), "%lu-%lu@%f", &a, &b, &wd);
        if (got >= 2 && b > a) {
          r.zones.push_back({a, b});
          r.widths.push_back(got == 3 ? std::clamp(wd, kZoneWidthMin, kZoneWidthMax) : kZoneWidth);
        }
      }
    }
    std::istringstream pts(rest);
    std::string p;
    while (std::getline(pts, p, ';')) {
      Vec3 v{};
      if (std::sscanf(p.c_str(), "%f,%f,%f", &v.x, &v.y, &v.z) == 3) r.pts.push_back(v);
    }
    if (r.pts.size() >= 2) out.push_back(r);
  }
  return out;
}

std::vector<GridSpot> startingGrid(int opponents, int mine, bool singleFile) {
  std::vector<GridSpot> out;
  int perRow = singleFile ? 1 : 2;
  int myRow = mine / perRow, myCol = mine % perRow;
  for (int k = 0, placed = 0; placed < opponents; k++) {
    if (k == mine) continue;
    int row = k / perRow, col = k % perRow;
    out.push_back({(myRow - row) * kGridRow, (col - myCol) * kGridSide});  // column 1 is the left one
    placed++;
  }
  return out;
}

std::vector<Vec3> checkpointsOf(Vec3 start, const std::vector<Vec3>& path, float spacing) {
  std::vector<Vec3> out;
  float since = 0;
  for (size_t i = 0; i < path.size(); i++) {
    since += dist2d(i ? path[i - 1] : start, path[i]);
    if (i + 1 == path.size() || since >= spacing) { out.push_back(path[i]); since = 0; }
  }
  return out;
}

std::vector<Vec3> routeDots(const std::vector<Vec3>& path, size_t from, float every, float ahead) {
  std::vector<Vec3> out;
  if (path.empty() || every <= 0.f || from >= path.size()) return out;
  float start = 0;  // metres along to path[from]
  for (size_t i = 1; i <= from; i++) start += dist2d(path[i - 1], path[i]);
  float next = std::ceil(start / every - 1e-4f) * every, end = start + ahead;
  if (from + 1 == path.size()) {
    if (next <= start + 1e-3f) out.push_back(path[from]);
    return out;
  }
  float walked = start;
  for (size_t i = from + 1; i < path.size() && next <= end; i++) {
    Vec3 a = path[i - 1], b = path[i];
    float len = dist2d(a, b);
    while (len > 0.f && next <= walked + len && next <= end) {
      float t = std::max(0.f, (next - walked) / len);
      out.push_back({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t});
      next += every;
    }
    walked += len;
  }
  return out;
}

// The dots left while you're still driving: at least the end. (None at all brings GTA's own GPS line back, the
// shortest way instead of the route's: 25 Dec.)
static std::vector<Vec3> dotsLeft(const std::vector<Vec3>& path, size_t from, float ahead) {
  auto d = routeDots(path, from, kDotEvery, ahead);
  if (d.empty() && !path.empty()) d.push_back(path.back());
  return d;
}

std::string recordsToText(const std::vector<Record>& recs) {
  std::string out;
  char b[48];
  for (auto& r : recs) {
    std::snprintf(b, sizeof b, "|%.2f|", r.total);
    out += r.course + b;
    for (size_t i = 0; i < r.splits.size(); i++) {
      std::snprintf(b, sizeof b, "%s%.2f", i ? ";" : "", r.splits[i]);
      out += b;
    }
    std::snprintf(b, sizeof b, "|%.2f\n", r.bestLap);
    out += b;
  }
  return out;
}

std::vector<Record> recordsFromText(const std::string& text) {
  std::vector<Record> out;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::vector<std::string> f;
    std::istringstream parts(line);
    std::string x;
    while (std::getline(parts, x, '|')) f.push_back(x);
    if (f.size() != 4 || f[0].empty()) continue;
    Record r;
    r.course = f[0];
    r.total = std::atof(f[1].c_str());
    std::istringstream sp(f[2]);
    while (std::getline(sp, x, ';')) if (!x.empty()) r.splits.push_back(std::atof(x.c_str()));
    r.bestLap = std::atof(f[3].c_str());
    out.push_back(r);
  }
  return out;
}

Driving drivingFor(int d, const RaceOptions& o) {
  // easy and medium don't overtake on the wrong side and aren't pushy; their cars have less power and top speed
  // (GTA's AI corners far better than most AC cars can)
  switch (d) {
    case 0: return {786468, 0.35f, 0.f, 0.65f, o.catchUp * 0.2f, 0.7f, "easy"};
    case 1: return {786468, 0.6f, 0.45f, 0.8f, o.catchUp * 0.5f, 0.85f, "medium"};  // (0.25 hung back in traffic)
    case 2: return {o.drivingStyle, 0.85f, 0.6f, 0.92f, o.catchUp * 0.8f, 0.95f, "hard"};
    default: return {o.drivingStyle, 1.f, 1.f, 1.f, o.catchUp, 1.f, "chaotic"};  // everything it has
  }
}

const std::vector<CarGroup>& carGroups() {
  static const std::vector<CarGroup> groups = [] {
    std::vector<CarGroup> g{
        {"tuners", {"futo", "sultan", "zr350", "euros", "calico", "remus", "rt3000", "vectre", "comet6", "cypher",
                    "growler", "jester4", "dominator7", "tailgater2", "previon", "sultan3", "futo2", "elegy",
                    "jester3", "kuruma"}},
        {"sports", {"elegy2", "jester", "comet2", "banshee", "carbonizzare", "coquette", "feltzer2", "massacro",
                    "ninef", "rapidgt", "surano", "schwarzer", "buffalo2", "fusilade", "khamelion", "alpha", "pariah",
                    "specter", "seven70", "bestiagts"}},
        {"muscle", {"dominator", "gauntlet", "buccaneer", "dukes", "phoenix", "sabregt", "vigero", "ruiner", "stalion",
                    "blade", "faction", "ellie", "dominator3", "gauntlet3", "virgo", "tampa", "hotknife"}},
        {"super", {"adder", "entityxf", "zentorno", "t20", "osiris", "turismor", "cheetah", "infernus", "vacca", "fmj",
                   "reaper", "nero", "tempesta", "italigtb", "xa21", "pfister811", "tyrus", "sheava", "le7b",
                   "bullet"}},
    };
    CarGroup all{"everything", {}};
    for (auto& group : g) all.cars.insert(all.cars.end(), group.cars.begin(), group.cars.end());
    g.push_back(all);
    return g;
  }();
  return groups;
}

Race::Race(RaceWorld& w, RaceOptions o)
    : w_(w), opt_(std::move(o)), rng_(opt_.seed ? opt_.seed : std::random_device{}()) {
  car_ = static_cast<int>(opt_.cars.size()) + 1;  // mixed sports: a different field every race
}

std::vector<std::string> carChoices() {
  std::vector<std::string> out;
  for (const auto& g : carGroups()) {
    if (g.name == "everything") continue;
    for (const auto& c : g.cars)
      if (std::find(out.begin(), out.end(), c) == out.end()) out.push_back(c);
  }
  return out;
}

std::string Race::carName(int i) const {
  if (i < static_cast<int>(opt_.cars.size())) return opt_.cars[static_cast<size_t>(i)];
  return "mixed " + carGroups()[static_cast<size_t>(i) - opt_.cars.size()].name;
}

std::vector<std::string> Race::pickCars() {
  if (car_ < static_cast<int>(opt_.cars.size())) return {opt_.cars[static_cast<size_t>(car_)]};
  std::vector<std::string> pool = carGroups()[static_cast<size_t>(car_) - opt_.cars.size()].cars;
  std::shuffle(pool.begin(), pool.end(), rng_);
  return pool;  // opponent i gets pool[i]; the rest are spares if a model won't spawn
}

std::string Race::routeName(int i) const {
  if (i == 0) return "to the map waypoint";
  if (i <= static_cast<int>(routes_.size())) return routes_[i - 1].name;
  if (i == static_cast<int>(routes_.size()) + 1) return "record a new drift track";
  return "record a new route";
}

bool Race::isCircuit(int i) const {
  if (i < 1 || i > static_cast<int>(routes_.size())) return false;
  const Route& r = routes_[i - 1];
  return r.pts.size() >= 3 && dist2d(r.pts.front(), r.pts.back()) < kCircuitRadius;
}

std::vector<Race::Item> Race::items() const {
  std::vector<Item> v{kRoute};
  if (isDrift(route_)) {  // no laps, nobody to race; its zones can be edited
    v.push_back(kEditZones);
    v.push_back(kRename);
    v.push_back(kDelete);
    return v;
  }
  if (isCircuit(route_)) v.push_back(kLaps);
  v.push_back(kOpponents);
  if (opt_.opponents > 0) { v.push_back(kCar); v.push_back(kDriving); v.push_back(kStart); }
  if (route_ >= 1 && route_ <= static_cast<int>(routes_.size())) { v.push_back(kRename); v.push_back(kDelete); }
  return v;
}

Record* Race::findRecord(const std::string& course) {
  for (auto& r : records_) if (r.course == course) return &r;
  return nullptr;
}

void Race::tick(double now) {
  if (w_.keyPressed(RaceWorld::kPolice)) police(now);
  if (chase_ && (w_.wanted() == 0 || w_.playerDeadOrArrested())) chase_ = 0;  // lost them, busted, wasted, ...
  bool raceKey = w_.keyPressed(RaceWorld::kRace);
  switch (state_) {
    case State::Idle:
      if (raceKey) {
        if (!loaded_) {
          routes_ = w_.loadRoutes();
          records_ = recordsFromText(w_.loadRecords());
          std::istringstream in(w_.loadPace());
          std::string line, key;
          Pace p;
          while (std::getline(in, line)) if (paceFromLine(line, key, p)) paces_.push_back({key, p});
          std::istringstream db(w_.loadDriftBest());
          while (std::getline(db, line)) {
            size_t bar = line.rfind('|');
            if (bar != std::string::npos && bar > 0) driftBest_.push_back({line.substr(0, bar), std::atof(line.c_str() + bar + 1)});
          }
          loaded_ = true;
        }
        state_ = State::Menu;
        item_ = 0;
        menu(now);
      }
      break;
    case State::Menu:
      if (raceKey) state_ = State::Idle;
      else menu(now);
      break;
    case State::Arriving: {  // teleported to a route's start: wait for the ground and the AC car, then start
      if (raceKey) { state_ = State::Idle; editAfterArrive_ = false; say("Race cancelled", now); break; }
      const Route& r = routes_[static_cast<size_t>(route_ - 1)];
      if (dist2d(w_.playerPos(), r.pts[0]) < kArrivedRadius && now - arriveAt_ > kArriveSeconds && w_.playerSettled()) {
        if (editAfterArrive_) { editAfterArrive_ = false; startEditing(now); }  // the zone editor, at the start
        else begin(now);
      } else if (now - arriveAt_ > 20.0) {
        w_.target(r.pts[0], true);
        state_ = State::Idle;
        editAfterArrive_ = false;
        say("Couldn't get you to the start - drive there (yellow blip), then " + opt_.raceKey + " again", now);
      }
      break;
    }
    case State::Recording:
      if (raceKey) { state_ = State::Idle; say("Recording cancelled", now); break; }
      record(now);
      break;
    case State::EditingZones:  // F11: the zones stay as they were
      if (raceKey) { state_ = State::Idle; w_.routeLine({}); say("Zone changes cancelled", now); break; }
      editZones(now);
      break;
    case State::Naming:  // GTA's keyboard is open; F11 leaves the name as it was
      if (raceKey) { state_ = afterNaming_; break; }
      naming(now);
      break;
    case State::Countdown:
    case State::Racing:
      if (raceKey) { end(true); say("Race cancelled", now); break; }
      if (w_.playerDeadOrArrested()) { end(true); say("Race over", now); break; }  // wasted or busted
      racing(now);
      break;
    case State::Results:
      if (raceKey || now > resultsUntil_) { end(false); break; }
      racing(now);
      break;
  }
  if (now < msgUntil_ && state_ != State::Naming) w_.text(0.5f, 0.2f, msg_);
}

void Race::police(double now) {
  int stars = chase_ ? w_.wanted() : 0;  // a GTA wanted level of your own doing: F10 starts a chase on top
  int next = stars == 0 ? 3 : stars < 4 ? 4 : stars < 5 ? 5 : 0;
  w_.setWanted(next);
  chase_ = next;
  say(next ? "Police chase: " + std::to_string(next) + " stars (" + opt_.policeKey + " for more / to end)"
           : "Police chase over", now);
}

void Race::menu(double now) {
  w_.blockPhone();
  int nCars = static_cast<int>(opt_.cars.size() + carGroups().size());  // + the mixed groups
  int nRoutes = static_cast<int>(routes_.size()) + 3;  // + waypoint, + record a drift track, + record a route
  std::vector<Item> its = items();
  int n = static_cast<int>(its.size());
  item_ = std::clamp(item_, 0, n - 1);
  bool up = w_.keyPressed(RaceWorld::kUp), down = w_.keyPressed(RaceWorld::kDown);
  if (up) item_ = (item_ + n - 1) % n;
  if (down) item_ = (item_ + 1) % n;
  int d = (w_.keyPressed(RaceWorld::kRight) ? 1 : 0) - (w_.keyPressed(RaceWorld::kLeft) ? 1 : 0);
  if (up || down || d) confirmDelete_ = false;  // "Delete" needs its two Enters in a row
  Item at = its[item_];
  if (d && at == kRoute) route_ = (route_ + d + nRoutes) % nRoutes;
  if (d && at == kLaps) opt_.laps = std::clamp(opt_.laps + d, 1, 20);
  if (d && at == kOpponents) opt_.opponents = std::clamp(opt_.opponents + d, 0, 7);
  if (d && at == kCar) car_ = (car_ + d + nCars) % nCars;
  if (d && at == kDriving) opt_.difficulty = (opt_.difficulty + d + kDifficulties) % kDifficulties;
  if (d && at == kStart) opt_.startPos = (opt_.startPos + d + 3) % 3;
  its = items();  // the choice may have added or removed lines
  n = static_cast<int>(its.size());
  item_ = std::min(item_, n - 1);

  bool recordNew = route_ == nRoutes - 1, recordDrift = route_ == nRoutes - 2;
  Vec3 me = w_.playerPos(), wp;
  bool haveWp = w_.waypoint(wp);
  char line[160];
  // drawn like the F6 settings menu: a panel on the left, the race colour on top, the chosen row highlighted
  using A = RaceWorld::Align;
  const float x0 = 0.03f, pw = 0.30f, cx = x0 + pw / 2, rowH = 0.034f;
  float y = 0.10f;
  // a drift track in the drift zones' orange, a race in red (2 Dec: which one it is should show at a glance)
  bool driftMenu = isDrift(route_) || recordDrift;
  int ar = driftMenu ? 235 : 210, ag = driftMenu ? 120 : 55, ab = driftMenu ? 20 : 55;
  w_.box(cx, y + 0.025f, pw, 0.05f, ar, ag, ab, 240);
  w_.textStyled(cx, y + 0.006f, driftMenu ? "DRIFT TRACK" : "STREET RACE", 0.55f, A::kAlignCentre, 255, 255, 255);
  y += 0.05f;
  for (int i = 0; i < n; i++, y += rowH) {
    std::string label, value;
    switch (its[i]) {
      case kRoute:
        label = isDrift(route_) ? "Drift track" : route_ >= 1 && route_ <= static_cast<int>(routes_.size()) ? "Race route"
                                                                                                       : "Route";
        value = routeName(route_);
        break;
      case kLaps: label = "Laps"; value = std::to_string(opt_.laps); break;
      case kOpponents: label = "Opponents"; value = opt_.opponents == 0 ? "none - time trial" : std::to_string(opt_.opponents); break;
      case kCar: label = "Their car"; value = carName(car_); break;
      case kDriving: label = "Their driving"; value = drivingFor(opt_.difficulty, opt_).name; break;
      case kStart:
        label = "Your start";
        value = opt_.startPos == 0 ? "back of the grid" : opt_.startPos == 1 ? "middle" : "front";
        break;
      case kRename: label = "Rename this route"; value = "Enter"; break;
      case kDelete: label = "Delete this route"; value = confirmDelete_ ? "Enter again to delete" : "Enter"; break;
      case kEditZones: label = "Edit its zones"; value = "Enter"; break;
    }
    bool chosen = i == item_;
    bool action = its[i] == kRename || its[i] == kDelete || its[i] == kEditZones;
    int c = chosen ? 235 : 0, t = chosen ? 20 : 255;
    w_.box(cx, y + rowH / 2, pw, rowH, c, c, c, chosen ? 235 : 175);
    w_.box(x0 + 0.002f, y + rowH / 2, 0.004f, rowH, ar, ag, ab, 255);
    w_.textStyled(x0 + 0.012f, y + 0.005f, label, 0.36f, A::kAlignLeft, t, t, t);
    int vr = t, vg = t, vb = t;
    if (its[i] == kDelete && confirmDelete_) { vr = 210; vg = 40; vb = 40; }
    w_.textStyled(x0 + pw - 0.008f, y + 0.005f, chosen && !action ? "< " + value + " >" : value, 0.36f, A::kAlignRight,
                  vr, vg, vb);
  }
  std::string info;
  Item at2 = its[item_];
  if (at2 == kEditZones) {
    info = "Enter, then drive along it: Up starts/ends a zone (in one: removes it), Left/Right its width, Enter saves";
  } else if (at2 == kRename) {
    info = "Enter: type a new name for " + routeName(route_) + " (its best times stay with it)";
  } else if (at2 == kDelete) {
    info = confirmDelete_ ? "Enter again deletes " + routeName(route_) + " and its best times for good"
                          : "Enter: delete " + routeName(route_) + " (asks once more)";
  } else if (recordNew) {
    info = "Enter, then drive the route; Enter again at the finish saves it (end at the start for a circuit)";
  } else if (recordDrift) {
    info = "Enter, then drive the track: Up starts and ends a drift zone (points x2); Enter at the finish saves it";
  } else if (route_ == 0) {
    if (haveWp) { std::snprintf(line, sizeof line, "Finish: %.1f km away (straight line)", dist2d(wp, me) / 1000.f); info = line; }
    else info = "No waypoint: set one on the map first (Esc, Map)";
  } else if (isDrift(route_)) {
    const Route& r = routes_[route_ - 1];
    double best = -1;
    for (auto& kb : driftBest_) if (kb.first == withCar(r.name)) best = kb.second;
    std::snprintf(line, sizeof line, "drift track, %zu zone%s (x2), start %.0f m from you%s%s", r.zones.size(),
                  r.zones.size() == 1 ? "" : "s", dist2d(r.pts[0], me), best >= 0 ? "   best " : "",
                  best >= 0 ? thousands(best).c_str() : "");
    info = line;
  } else {
    const Route& r = routes_[route_ - 1];
    std::string key = withCar(r.name + (isCircuit(route_) ? " x" + std::to_string(opt_.laps) : ""));
    const Record* rec = findRecord(key);
    std::snprintf(line, sizeof line, "%s, %zu checkpoints, start %.0f m from you%s%s", isCircuit(route_) ? "circuit" : "sprint",
                  checkpointsOf(r.pts[0], std::vector<Vec3>(r.pts.begin() + 1, r.pts.end()), opt_.checkpointSpacing).size(),
                  dist2d(r.pts[0], me), rec ? "   best " : "", rec ? raceTime(rec->total).c_str() : "");
    info = line;
  }
  w_.box(cx, y + 0.034f, pw, 0.068f, 0, 0, 0, 220);
  w_.textStyled(cx, y + 0.006f, info, 0.28f, A::kAlignCentre, 230, 230, 230);
  w_.textStyled(cx, y + 0.038f, "Up/Down choose   Left/Right change   Enter start   " + opt_.raceKey + " close", 0.28f,
                A::kAlignCentre, 190, 190, 190);
  if (!w_.keyPressed(RaceWorld::kEnter)) return;
  if (at2 == kRename) { startNaming(static_cast<size_t>(route_ - 1), State::Menu, now); return; }
  if (at2 == kEditZones) { startEditing(now); return; }
  if (at2 == kDelete) {
    if (!confirmDelete_) { confirmDelete_ = true; return; }
    std::string gone = routeName(route_);
    deleteRoute(static_cast<size_t>(route_ - 1));
    say("Deleted " + gone, now);
    return;
  }
  begin(now);
}

void Race::begin(double now) {
  int nRoutes = static_cast<int>(routes_.size()) + 3;
  bool recordNew = route_ == nRoutes - 1 || route_ == nRoutes - 2;  // a route, or a drift track
  Vec3 me = w_.playerPos(), wp;
  bool haveWp = w_.waypoint(wp);
  if (recordNew) {
    recording_ = {"", {me}};
    zoneW_ = kZoneWidth;
    recording_.drift = route_ == nRoutes - 2;
    zoneOpen_ = false;
    recPrev_ = me;
    recDirOk_ = false;
    state_ = State::Recording;
    return;
  }
  lapsThisRace_ = 1;
  driftRun_ = isDrift(route_);
  zoneFrac_.clear();
  zoneHalf_.clear();
  if (route_ == 0) {
    if (!haveWp) { say("Set a waypoint on the map first", now); return; }
    if (dist2d(wp, me) < 100.f) { say("The waypoint is too close", now); return; }
    // the waypoint has no height: take the road there (on hills the AI otherwise aims under the hill)
    Vec3 road;
    float h;
    wp.z = w_.approxHeight(wp.x, wp.y);
    if (w_.roadNode(wp, road, h) && dist2d(road, wp) < 60.f) wp = road;
    courseName_ = "to the waypoint";
    char key[64];
    std::snprintf(key, sizeof key, "waypoint %.0f,%.0f", std::round(wp.x / 50) * 50, std::round(wp.y / 50) * 50);
    courseKey_ = withCar(key);
    course_ = {wp};
    perLap_ = 1;
    // the opponents follow the GPS line you're shown (their own pathfinding takes other roads)
    aiPath_.clear();
    if (w_.gpsRoute(wp, opt_.recordSpacing, aiPath_) && !aiPath_.empty()) {
      if (dist2d(aiPath_.back(), wp) > 20.f) aiPath_.push_back(wp);
      else aiPath_.back() = wp;
    } else {
      aiPath_ = {wp};
    }
  } else {
    const Route& r = routes_[route_ - 1];
    // take you there, facing along the route - also from close by (round 22: "always teleport you even if you're
    // close"); the race starts once you (and the AC car) have arrived
    if (dist2d(r.pts[0], me) > kStartRadius || (opt_.teleportToStart && state_ != State::Arriving)) {
      Vec3 dir = r.pts.size() > 1 ? Vec3{r.pts[1].x - r.pts[0].x, r.pts[1].y - r.pts[0].y, 0} : Vec3{0, 1, 0};
      if (opt_.teleportToStart && state_ != State::Arriving && w_.teleportPlayer(r.pts[0], roadHeading(r.pts[0], dir))) {
        state_ = State::Arriving;
        arriveAt_ = now;
        say("Taking you to the start of " + r.name + "...", now);
        return;
      }
      if (dist2d(r.pts[0], me) > kStartRadius) {  // (close by with no teleport: from where you are, as before)
        w_.target(r.pts[0], true);
        state_ = State::Idle;
        say("Drive to the start of " + r.name + " (yellow blip), then " + opt_.raceKey + " again", now);
        return;
      }
    }
    course_.clear();
    aiPath_.clear();
    std::vector<Vec3> lap(r.pts.begin() + 1, r.pts.end());  // every recorded point: the opponents' path
    std::vector<Vec3> cps = checkpointsOf(r.pts[0], lap, opt_.checkpointSpacing);  // yours: about every 150 m
    perLap_ = cps.size();
    if (r.drift) {  // its zones as distances along the points you recorded (your place is found on them too)
      driftPts_ = r.pts;
      driftZones_ = r.zones;
      driftAlongPts_.assign(r.pts.size(), 0.f);
      for (size_t i = 1; i < r.pts.size(); i++)
        driftAlongPts_[i] = driftAlongPts_[i - 1] + dist2d(r.pts[i - 1], r.pts[i]);
      driftWidths_.clear();
      zoneHalf_.clear();
      for (size_t i = 0; i < r.zones.size(); i++) {
        float wd = i < r.widths.size() ? r.widths[i] : kZoneWidth;
        driftWidths_.push_back(wd);
        if (r.zones[i].second < r.pts.size()) {
          zoneFrac_.push_back({driftAlongPts_[r.zones[i].first], driftAlongPts_[r.zones[i].second]});
          zoneHalf_.push_back(wd / 2);
        }
      }
      driftSeg_ = 0;
      driftAlong_ = 0;
    }
    if (isCircuit(route_) && !r.drift) {
      lapsThisRace_ = opt_.laps;
      for (int n = 0; n < lapsThisRace_; n++) {
        course_.insert(course_.end(), cps.begin(), cps.end());
        aiPath_.insert(aiPath_.end(), lap.begin(), lap.end());
      }
      courseName_ = r.name + ", " + std::to_string(lapsThisRace_) + (lapsThisRace_ == 1 ? " lap" : " laps");
      courseKey_ = withCar(r.name + " x" + std::to_string(lapsThisRace_));
    } else {
      course_ = cps;
      aiPath_ = lap;
      courseName_ = r.name;
      courseKey_ = withCar(r.name);
    }
  }
  start(now);
}

void Race::record(double now) {
  Vec3 me = w_.playerPos();
  auto& p = recording_.pts;
  float gap = dist2d(me, p.back());
  // a checkpoint every recordSpacing metres, and right where you turn (direction of travel vs. at the last one)
  if (dist2d(me, recPrev_) > 2.f) {
    float dir = std::atan2(me.y - recPrev_.y, me.x - recPrev_.x);
    recPrev_ = me;
    if (!recDirOk_) { recDir_ = dir; recDirOk_ = true; }
    bool turn = gap > kRecordMinGap && std::fabs(std::remainder(dir - recDir_, 6.2831853f)) * 57.29578f > kRecordTurnDeg;
    if (turn || gap > opt_.recordSpacing) { p.push_back(me); recDir_ = dir; }
  }
  float km = 0;
  for (size_t i = 1; i < p.size(); i++) km += dist2d(p[i - 1], p[i]) / 1000.f;
  km += gap / 1000.f;
  bool loop = km > 0.5f && dist2d(me, p.front()) < kCircuitRadius;
  bool drift = recording_.drift;
  if (drift) {  // Up: a drift zone starts here / ends here
    w_.blockPhone();
    if (w_.keyTapped(RaceWorld::kUp)) {  // once per press (held, the menus' repeat would toggle it again)
      if (dist2d(me, p.back()) > 2.f) p.push_back(me);
      if (!zoneOpen_) {
        zoneStart_ = p.size() - 1;
        zoneOpen_ = true;
        say("Drift zone starts here (Up again where it ends; Left/Right: narrower/wider)", now);
      } else {
        if (p.size() - 1 > zoneStart_) { recording_.zones.push_back({zoneStart_, p.size() - 1}); recording_.widths.push_back(zoneW_); }
        zoneOpen_ = false;
        say("Drift zone ends here", now);
      }
    }
    int dw = (w_.keyPressed(RaceWorld::kRight) ? 1 : 0) - (w_.keyPressed(RaceWorld::kLeft) ? 1 : 0);
    if (dw && zoneOpen_) zoneW_ = std::clamp(zoneW_ + dw * kZoneWidthStep, kZoneWidthMin, kZoneWidthMax);
  }
  // what's recorded so far on top, the keys on a smaller line under it (2 Dec: one line ran off the header)
  char line[160], keys[120];
  size_t cps = checkpointsOf(p[0], std::vector<Vec3>(p.begin() + 1, p.end()), opt_.checkpointSpacing).size() + (gap > 20.f);
  if (drift) {
    char in[40] = "";
    if (zoneOpen_) std::snprintf(in, sizeof in, " (in a zone, %.0f m wide)", zoneW_);
    std::snprintf(line, sizeof line, "RECORDING DRIFT TRACK  %.1f km, %zu zones%s", km,
                  recording_.zones.size() + (zoneOpen_ ? 1 : 0), in);
    std::snprintf(keys, sizeof keys, "Up: zone start/end   Left/Right: its width   Enter: save here as the finish   %s: cancel",
                  opt_.raceKey.c_str());
  } else {
    std::snprintf(line, sizeof line, "RECORDING ROUTE  %.1f km, %zu checkpoints%s", km, cps,
                  loop ? " (circuit: you're back at the start)" : "");
    std::snprintf(keys, sizeof keys, "Enter: save here as the finish   %s: cancel", opt_.raceKey.c_str());
  }
  w_.text(0.5f, 0.06f, line, 0.45f);
  w_.text(0.5f, 0.095f, keys, 0.35f);
  if (!w_.keyPressed(RaceWorld::kEnter)) return;
  if (gap > 20.f || (drift && zoneOpen_ && dist2d(me, p.back()) > 2.f)) p.push_back(me);
  if (km < 0.3f || p.size() < 2) { say("Too short for a race - keep driving", now); return; }
  if (drift && zoneOpen_ && p.size() - 1 > zoneStart_) {
    recording_.zones.push_back({zoneStart_, p.size() - 1});
    recording_.widths.push_back(zoneW_);
  }
  zoneOpen_ = false;
  // the next number that's free: after a route was deleted, the count alone gives one that's in use (best times go by
  // the name)
  std::string name;
  for (size_t n = routes_.size() + 1;; n++) {
    char b[64];
    int numbered = std::snprintf(b, sizeof b, "%s %zu (", drift ? "Drift track" : loop ? "Circuit" : "Route", n);
    bool used = false;
    for (auto& r : routes_) used = used || r.name.compare(0, static_cast<size_t>(numbered), b) == 0;
    if (used) continue;
    name = b;
    std::snprintf(b, sizeof b, "%.1f km)", km);
    name += b;
    break;
  }
  recording_.name = name;
  routes_.push_back(recording_);
  w_.saveRoutes(routes_);
  route_ = static_cast<int>(routes_.size());  // selected next time
  state_ = State::Idle;
  say("Saved " + name + (loop ? " - race it with " : " - drive back to its start and race it with ") +
          opt_.raceKey, now);
  startNaming(routes_.size() - 1, State::Idle, now);  // give it a name of your own (GTA's keyboard), if you like
}

std::string cleanRouteName(const std::string& typed) {
  std::string out;
  for (char c : typed) out += c == '|' || c == ';' ? '-' : c == '\n' || c == '\r' || c == '\t' ? ' ' : c;
  size_t a = out.find_first_not_of(' '), b = out.find_last_not_of(' ');
  out = a == std::string::npos ? "" : out.substr(a, b - a + 1);
  return out.size() > 40 ? out.substr(0, 40) : out;
}

void Race::startNaming(size_t route, State back, double now) {
  if (route >= routes_.size()) return;
  if (!w_.askText(routes_[route].name, 40)) {  // no keyboard: the name stays
    if (back == State::Menu) say("Can't open GTA's keyboard here", now);
    state_ = back;
    return;
  }
  naming_ = route;
  afterNaming_ = back;
  state_ = State::Naming;
}

void Race::naming(double now) {
  w_.blockPhone();
  std::string typed;
  int r = w_.textResult(typed);
  if (r == 0) {
    w_.text(0.5f, 0.22f, "Name this route (Enter when done, Esc keeps the name)", 0.45f);
    return;
  }
  state_ = afterNaming_;
  std::string name = cleanRouteName(typed);
  if (r != 1 || name.empty() || naming_ >= routes_.size() || name == routes_[naming_].name) return;
  for (size_t i = 0; i < routes_.size(); i++)  // two routes can't share a name (best times go by it)
    if (i != naming_ && routes_[i].name == name) { say("There's a route called " + name + " already", now); return; }
  renameRoute(naming_, name);
  say("Route renamed: " + name, now);
}

// a course key is the route's name, with " xN" for N laps of a circuit and " @ car" for the AC car it was driven in
static bool courseOf(const std::string& course, const std::string& route, std::string* rest = nullptr) {
  if (course.size() < route.size() || course.compare(0, route.size(), route) != 0) return false;
  std::string r = course.substr(route.size());
  size_t at = r.find(" @ ");
  std::string laps = at == std::string::npos ? r : r.substr(0, at);
  bool lapsOk = laps.empty() || (laps.size() > 2 && laps.compare(0, 2, " x") == 0 &&
                                 laps.find_first_not_of("0123456789", 2) == std::string::npos);
  if (!lapsOk) return false;
  if (rest) *rest = r;
  return true;
}

std::string Race::withCar(const std::string& course) const {
  return acCar_.empty() ? course : course + " @ " + acCar_;
}

void Race::renameRoute(size_t i, const std::string& name) {
  std::string old = routes_[i].name, laps;
  routes_[i].name = name;
  w_.saveRoutes(routes_);
  bool changed = false;
  for (auto& r : records_)
    if (courseOf(r.course, old, &laps)) { r.course = name + laps; changed = true; }
  if (changed) w_.saveRecords(recordsToText(records_));
  changed = false;  // your pace on it (race_pace.txt) goes with it too
  for (auto& kp : paces_)
    if (courseOf(kp.first, old, &laps)) { kp.first = name + laps; changed = true; }
  if (changed) savePaces();
  changed = false;  // and its best drift scores (a drift track)
  for (auto& kb : driftBest_)
    if (courseOf(kb.first, old, &laps)) { kb.first = name + laps; changed = true; }
  if (changed) saveDriftBest();
}

void Race::deleteRoute(size_t i) {
  if (i >= routes_.size()) return;
  std::string name = routes_[i].name;
  routes_.erase(routes_.begin() + static_cast<long>(i));
  w_.saveRoutes(routes_);
  size_t before = records_.size();
  records_.erase(std::remove_if(records_.begin(), records_.end(),
                                [&](const Record& r) { return courseOf(r.course, name); }),
                 records_.end());
  if (records_.size() != before) w_.saveRecords(recordsToText(records_));
  before = paces_.size();
  paces_.erase(std::remove_if(paces_.begin(), paces_.end(),
                              [&](const std::pair<std::string, Pace>& kp) { return courseOf(kp.first, name); }),
               paces_.end());
  if (paces_.size() != before) savePaces();
  before = driftBest_.size();
  driftBest_.erase(std::remove_if(driftBest_.begin(), driftBest_.end(),
                                  [&](const std::pair<std::string, double>& kb) { return courseOf(kb.first, name); }),
                   driftBest_.end());
  if (driftBest_.size() != before) saveDriftBest();
  route_ = static_cast<int>(i);  // the one before it (or the waypoint)
  confirmDelete_ = false;
  item_ = 0;
}

// Drive to the racer's next checkpoint; off-road checkpoints (airport, fields, beach: no road near) are driven to
// straight across, not by GTA's road map.
void Race::placeOnPath(Racer& r, size_t k) {
  Vec3 at = aiPath_[k];
  Vec3 to = k + 1 < aiPath_.size() ? aiPath_[k + 1] : at;
  float hdg = gtaHeadingDeg({to.x - at.x, to.y - at.y, 0});  // facing along its path
  Vec3 road;
  float h;
  if (w_.roadNode(at, road, h) && dist2d(road, at) < 20.f) at = road;
  w_.moveRacer(r.car, {at.x, at.y, at.z + 0.5f}, hdg);
}

void Race::drive(Racer& r, const Driving& dr) {
  size_t i = r.next;
  if (offroad_.size() != aiPath_.size()) offroad_.assign(aiPath_.size(), -1);
  if (offroad_[i] < 0) {
    Vec3 road;
    float h;
    offroad_[i] = w_.roadNode(aiPath_[i], road, h) && dist2d(road, aiPath_[i]) < 20.f ? 0 : 1;
  }
  int style = offroad_[i] || r.turning ? (dr.style | kIgnoreRoads) : dr.style;  // (turning round: straight there)
  float centre;
  if (!offroad_[i] && wholeRoadAt(i, centre)) {
    style |= kOncomingOk;  // the whole road (round 20; no traffic: 25)
    // no traffic above easy: on a straight, straight to its line's next point (round 26: "they swerve on the other
    // road, but stick to their own" - GTA's road-following keeps a car in its lane until it's nearly there); before
    // a bend or a junction GTA's road-following again
    if (opt_.noTraffic && opt_.difficulty >= 1 && straightFrom(i)) style |= kIgnoreRoads;
  }
  Vec3 l = pathLeft(i), dest{aiPath_[i].x + l.x * r.lane, aiPath_[i].y + l.y * r.lane, aiPath_[i].z};
  float cruise = r.target > 0 ? r.target : opt_.maxSpeed * dr.speed;
  if (r.speedCap >= 0) cruise = std::min(cruise, r.speedCap);  // held back behind you, or following traffic
  w_.driveRacer(r.car, dest, cruise, style);
  r.laneDriven = r.lane;
}

bool Race::wholeRoadAt(size_t i, float& centre) {
  if (roadLanes_.size() != aiPath_.size()) { roadLanes_.assign(aiPath_.size(), -1); roadCentre_.assign(aiPath_.size(), 0); }
  if (i >= aiPath_.size()) return false;
  if (roadLanes_[i] < 0) {
    Vec3 c;
    int lanes = 0;
    roadLanes_[i] = 0;
    if (w_.roadInfo(aiPath_[i], c, lanes) && lanes >= 1 && dist2d(c, aiPath_[i]) < 6.f) {
      Vec3 l = pathLeft(i);
      roadLanes_[i] = static_cast<signed char>(std::min(lanes, 100));
      roadCentre_[i] = (c.x - aiPath_[i].x) * l.x + (c.y - aiPath_[i].y) * l.y;
    }
  }
  int lanes = roadLanes_[i];
  if (lanes >= 1 && lanes <= 2) {  // one lane each way: its centre line
    centre = std::clamp(roadCentre_[i], -3.f, 3.f);
    return true;
  }
  if (lanes > 2 && opt_.noTraffic && opt_.difficulty >= 1) {  // no traffic: towards the middle of a wide road too
    centre = std::clamp(roadCentre_[i], -kWholeRoadMax, kWholeRoadMax);
    return true;
  }
  return false;
}

bool Race::straightFrom(size_t i) const {
  if (i == 0 || i >= aiPath_.size()) return false;
  auto heading = [&](size_t j) { return gtaHeadingDeg({aiPath_[j].x - aiPath_[j - 1].x, aiPath_[j].y - aiPath_[j - 1].y, 0}); };
  float h0 = heading(i);
  float walked = 0;
  for (size_t j = i > 1 ? i - 1 : i; j < aiPath_.size() && walked < kStraightAhead; j++) {  // (from just behind)
    float d = std::fabs(std::fmod(heading(j) - h0 + 540.f, 360.f) - 180.f);
    if (d > kStraightDeg) return false;
    if (j >= i) walked += dist2d(aiPath_[j - 1], aiPath_[j]);
  }
  return true;
}

float Race::roadHeading(Vec3 at, Vec3 dir) const {
  float want = gtaHeadingDeg(dir);
  Vec3 node;
  float h;
  if (!w_.roadNode(at, node, h) || dist2d(node, at) > kGridSnap) return want;
  float d = std::fmod(std::fabs(h - want), 360.f);
  if (std::min(d, 360.f - d) > 90.f) h = std::fmod(h + 180.f, 360.f);  // the road's other way is yours
  d = std::fmod(std::fabs(h - want), 360.f);
  return std::min(d, 360.f - d) <= 45.f ? h : want;  // a road crossing yours: your own way
}

Vec3 Race::pathLeft(size_t i) const {
  if (aiPath_.size() < 2) return {0, 0, 0};
  Vec3 a = aiPath_[i > 0 ? i - 1 : 0], b = aiPath_[i > 0 ? i : 1];
  float len = dist2d(a, b);
  return len > 0.1f ? Vec3{-(b.y - a.y) / len, (b.x - a.x) / len, 0} : Vec3{0, 0, 0};
}

// Traffic (2 Dec, "the race director ... missing a tab for opponents or traffic, objects"): what's in an
// opponent's way on its line ahead - GTA's cars (moving, parked, coming the other way) and things in the road - and
// round it in a lane that stays free while it gets past, else behind it at its speed (followSpeed; returns true).
bool Race::traffic(Racer& r, double now, size_t k, Vec3 rp, float speed, Vec3 me, float& followSpeed) {
  r.trafficGap = -1;
  w_.obstaclesNear(rp, kSeeMax + 20.f, seen_);
  struct Spot {
    const Obstacle* o;
    float along, side, vAlong;  // metres ahead of it along the path, to the left of the path; its speed along it
    Vec3 left, fwd;             // the path there
  };
  std::vector<Spot> spots, race;  // race: you and its race's other cars (not in its way: never into them, though)
  float theirLeft = remainingAi(rp, r.next);
  // you and the other race cars, going along the course
  others_.clear();
  others_.push_back({-1, me, {0, 0, 0}, kCarHalf});
  for (auto& x : racers_)
    if (&x != &r && x.finishedAt == -1 && w_.racerOk(x.car)) others_.push_back({x.car, w_.racerPos(x.car), {0, 0, 0}, kCarHalf});
  // the path piece nearest a spot, from the one before the opponent's (it heads for its next point from 30 m
  // before it: what's beside it is often still on the piece before) to 3 further
  auto nearest = [&](Vec3 p, float& d) {
    size_t best = 0;
    d = 1e9f;
    for (size_t j = k >= 2 ? k - 1 : 1; j < aiPath_.size() && j <= k + 3; j++) {
      Vec3 a = aiPath_[j - 1], b = aiPath_[j];
      float dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy;
      float t = len2 > 0.01f ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / len2, 0.f, 1.f) : 0.f;
      float dd = std::hypot(a.x + dx * t - p.x, a.y + dy * t - p.y);
      if (dd < d) { d = dd; best = j; }
    }
    return best;
  };
  auto place = [&](const Obstacle& o, std::vector<Spot>& into, float alongSpeed) {
    float bestD;
    size_t best = nearest(o.pos, bestD);
    if (best == 0 || bestD > 12.f) return;  // not on its road
    Vec3 l = pathLeft(best), f{l.y, -l.x, 0};
    float side = (o.pos.x - aiPath_[best].x) * l.x + (o.pos.y - aiPath_[best].y) * l.y;
    float v = alongSpeed >= 0 ? alongSpeed : o.vel.x * f.x + o.vel.y * f.y;
    into.push_back({&o, theirLeft - remainingAi(o.pos, best), side, v, l, f});
  };
  for (auto& o : seen_) {
    bool ours = false;  // the race's own cars: the race lines know about them
    for (auto& x : racers_) ours = ours || x.car == o.id;
    if (!ours) place(o, spots, -1);
  }
  for (auto& o : others_) place(o, race, o.id == -1 ? w_.playerSpeed() : w_.racerSpeed(o.id));
  auto width = [](const Spot& s) { return s.o->halfWidth + kCarHalf + kSideMargin; };
  // the lane at `side` stays free while it gets kLanePast past something `upTo` ahead going vPast: nobody in it
  // comes within kLaneClose of it meanwhile (a car coming the other way, a slower or parked one further on)
  auto laneFree = [&](float side, float upTo, float vPast, float close) {
    float v = std::max(speed, vPast + 5.f);
    float secs = (std::max(upTo, 0.f) + kLanePast) / std::max(v - vPast, 5.f);
    for (auto* list : {&spots, &race})
      for (auto& s : *list) {
        if (std::fabs(s.side - side) >= width(s)) continue;
        float a0 = s.along, a1 = s.along + (s.vAlong - v) * secs;  // from it: now, and once it's past
        if (std::max(a0, a1) > -close && std::min(a0, a1) < close) return false;
      }
    return true;
  };
  if (r.givenUp) {  // a thing it gave up on counts again once it's gone, behind it, or driving on
    const Spot* g = nullptr;
    for (auto& s : spots) if (s.o->id == r.givenUp) g = &s;
    if (!g || g->along < 0 || std::fabs(g->vAlong) > 2.f) r.givenUp = 0;
  }
  if (r.move == Racer::kDodge) {  // going round something: on until it's well behind
    const Spot* d = nullptr;
    for (auto& s : spots) if (s.o->id == r.dodging) d = &s;
    if (!d || d->along < -kDodgePast || (d->along > 5.f && !laneFree(r.laneWant, d->along, d->vAlong, kLaneKeep))) {
      // past it, or a car turned up in that lane before it got there: back onto its line (quickly then)
      r.backQuick = d && d->along >= -kDodgePast;
      r.move = Racer::kNone;
      r.dodging = 0;
      r.dodgeBack = true;
    } else {
      r.trafficGap = std::max(d->along, 0.f);
    }
  }
  // the nearest thing in its way: on its line and where it really is (beside its line on the starting grid, three
  // opponents side by side all took the same car for theirs and all stopped, 2 Dec)
  float dNow;
  size_t kNow = nearest(rp, dNow);
  Vec3 lk = pathLeft(kNow ? kNow : k);
  const Vec3& pk = aiPath_[kNow ? kNow : k];
  float sideNow = (rp.x - pk.x) * lk.x + (rp.y - pk.y) * lk.y;
  const Spot* block = nullptr;
  for (auto& s : spots) {
    if (s.along <= 0.f || std::fabs(s.side - r.lane) >= width(s)) continue;
    if (std::fabs(s.side - sideNow) >= width(s) + kWhereItIs) continue;
    if (s.o->id == r.givenUp || (r.move == Racer::kDodge && s.o->id == r.dodging)) continue;
    float closing = speed - s.vAlong;
    bool kept = s.o->id == r.followId && s.along < kFollowKeep;
    if (!kept && s.along > std::clamp(closing * kSeeSeconds, kSeeMin, kSeeMax)) continue;
    if (!kept && closing < 0.5f && s.along > kSeeMin / 2) continue;  // pulling away from it
    if (!block || s.along < block->along) block = &s;
  }
  // a slower opponent ahead on its line it isn't passing (round 23: with no way past they ran into each other): not
  // something to go round here (the race lines pass), but followed like traffic. Which of two goes first is measured
  // the same way for both (round 24: level, each took the other for the one ahead - they slowed down for each other
  // in turns, and still hit): only the one behind waits, and level and touching, the one that doesn't go first.
  bool raceCar = false;
  if (r.move != Racer::kPass) {
    auto leftAt = [&](Vec3 p) {  // metres left along the course from p's place on it
      float d;
      size_t j = nearest(p, d);
      if (j == 0) return remainingAi(p, std::min(k, aiPath_.size() - 1));
      Vec3 a = aiPath_[j - 1], b = aiPath_[j];
      float dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy;
      float t = len2 > 0.01f ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / len2, 0.f, 1.f) : 0.f;
      return (1.f - t) * std::sqrt(len2) + aiAfter_[j];
    };
    float myLeft = leftAt(rp);
    size_t mine = static_cast<size_t>(&r - racers_.data());
    for (auto& s : race) {
      if (s.o->id == -1) continue;  // (you: holding back)
      size_t its = 0;
      while (its < racers_.size() && racers_[its].car != s.o->id) its++;
      float ahead = myLeft - leftAt(s.o->pos);  // how far it's ahead of this one
      bool goesFirst = std::fabs(ahead) > kLevelTie                 ? ahead > 0
                       : std::fabs(s.vAlong - speed) > kLevelSpeed ? s.vAlong > speed
                                                                    : its < mine;
      if (!goesFirst) continue;  // it waits for this one, not the other way round
      bool touching = std::fabs(ahead) < kBesideAlong && std::fabs(s.side - sideNow) < width(s);
      if (!touching) {
        if (ahead <= 0.f || std::fabs(s.side - r.lane) >= width(s)) continue;
        if (std::fabs(s.side - sideNow) >= width(s) + kWhereItIs) continue;
        float closing = speed - s.vAlong;
        if (closing < 0.5f || ahead > std::clamp(closing * kSeeSeconds, kSeeMin, kSeeMax)) continue;
      }
      if (!block || s.along < block->along) { block = &s; raceCar = true; }
    }
  }
  if (!block) {
    r.followId = 0;
    return false;
  }
  r.trafficGap = std::max(block->along, 0.f);
  float first = r.lane >= block->side ? 1.f : -1.f;  // round it on the side nearer its line first
  for (float sd : {first, -first}) {
    if (raceCar) break;  // (an opponent: passing is the race lines' job)
    float want = std::clamp(block->side + kDodgeLane * sd, -kDodgeMax, kDodgeMax);
    if (std::fabs(want - block->side) < width(*block)) continue;  // no room that side of the course
    Vec3 at{block->o->pos.x + block->left.x * (want - block->side), block->o->pos.y + block->left.y * (want - block->side),
            block->o->pos.z};
    Vec3 before{at.x - block->fwd.x * 8.f, at.y - block->fwd.y * 8.f, at.z};
    if (!w_.onRoad(at) || !w_.onRoad(before) || !laneFree(want, block->along, block->vAlong, kLaneClose)) continue;
    r.move = Racer::kDodge;
    r.dodging = block->o->id;
    r.laneWant = want;
    r.dodgeBack = false;
    r.lastMove = now;
    r.followId = 0;
    return false;
  }
  // coming the other way in its line (out overtaking, round 22: a group out to pass all stopped for one): nothing to
  // follow - back into its own lane, quickly, and behind what's there
  if (block->vAlong < -1.f) {
    if (r.move == Racer::kDodge || r.move == Racer::kPass) { r.move = Racer::kNone; r.dodging = 0; }
    r.dodgeBack = true;
    r.backQuick = true;
    r.followId = 0;
    // ... and at the speed of what's in that lane already (round 23: it went back in at full speed, into the back
    // of the car it was going to pass)
    const Spot* there = nullptr;
    for (auto* list : {&spots, &race})
      for (auto& s : *list) {
        if (s.o->id == -1 || s.along <= 0.f || s.vAlong < -1.f || std::fabs(s.side) >= width(s)) continue;
        float c = std::max(speed - s.vAlong, 0.f);
        if (s.along < std::max(12.f, c * c / (2 * kFollowBrake) + c * 0.5f + 6.f) && (!there || s.along < there->along))
          there = &s;
      }
    if (!there) return false;
    followSpeed = std::max(0.f, there->vAlong - 1.f);
    return true;
  }
  // no way round: behind it at its speed, from where it can still slow down to that
  float closing = std::max(speed - block->vAlong, 0.f);
  float brakeAt = std::max(12.f, closing * closing / (2 * kFollowBrake) + closing * 0.5f + 6.f);
  if (block->o->id != r.followId && block->along >= brakeAt) return false;
  if (block->o->id != r.followId) { r.followId = block->o->id; r.followSince = now; }
  if (std::fabs(block->vAlong) > 1.f) r.followSince = now;  // still going: it's traffic, follow on
  if (now - r.followSince > kFollowMax) {  // stood still for good: GTA's AI steers round it (and the stuck rules)
    r.givenUp = r.followId;
    r.followId = 0;
    return false;
  }
  // traffic going along, however slowly (a jam): its speed; something standing (parked, a queue at the lights):
  // slowly on (GTA's AI steers round it)
  followSpeed = std::fabs(block->vAlong) < 0.5f ? kCreep : std::max(0.f, block->vAlong - 1.f);
  return true;
}

// Defending and passing by moving the race line (round 18: the old moves were a jerk to a point and back). An
// opponent you're closing on (6-20 m back) moves its line slowly onto yours and holds it while you're there - one
// move: if you switch sides it doesn't come back across. One right behind you (or behind another opponent) and at
// least as quick moves out beside it to pass, and back onto the racing line once past. Never into a car.
void Race::raceLines(double now, Vec3 me, float myLeft, bool youRacing) {
  Driving drv = drivingFor(opt_.difficulty, opt_);
  DirectorLevel lvl = directorFor(opt_.difficulty);
  int level = std::clamp(opt_.difficulty, 0, 3);
  float rate = kLaneRate[level], cover = kDefendLaneMax[level];
  double dt = lastLanes_ < 0 ? 0 : std::clamp(now - lastLanes_, 0.0, 0.25);
  lastLanes_ = now;
  float mySpeed = w_.playerSpeed();
  for (auto& r : racers_) {
    if (r.finishedAt != -1 || !w_.racerOk(r.car)) continue;
    size_t k = std::min(r.next, aiPath_.size() - 1);
    Vec3 rp = w_.racerPos(r.car), l = pathLeft(k), base = aiPath_[k];
    auto lat = [&](Vec3 p) { return (p.x - base.x) * l.x + (p.y - base.y) * l.y; };  // + = left of the course
    float theirLeft = remainingAi(rp, r.next), speed = w_.racerSpeed(r.car);
    float gap = myLeft - theirLeft;  // > 0: it's that far ahead of you
    bool withYou = playerFinish_ < 0 && youRacing;
    // the car ahead it could pass: you, or the nearest opponent just ahead of it
    int aheadCar = -1;
    float aheadGap = 1e9f, aheadLat = 0, aheadSpeed = 0;
    if (withYou && gap < 0 && -gap <= kAttackRange) { aheadCar = 0; aheadGap = -gap; aheadLat = lat(me); aheadSpeed = mySpeed; }
    for (auto& o : racers_) {
      if (&o == &r || o.finishedAt != -1 || !w_.racerOk(o.car)) continue;
      float g = theirLeft - remainingAi(w_.racerPos(o.car), o.next);
      if (g > 0 && g <= kAttackRange && g < aheadGap) {
        aheadCar = o.car; aheadGap = g; aheadLat = lat(w_.racerPos(o.car)); aheadSpeed = w_.racerSpeed(o.car);
      }
    }
    if (r.move == Racer::kNone && now - r.lastMove >= lvl.fightEvery) {
      if (withYou && cover > 0 && gap >= kDefendMinGap && gap <= kDefendRange && mySpeed > speed + 0.5f) {
        r.move = Racer::kDefend;  // cover your line
        r.laneWant = std::clamp(lat(me), -cover, cover);
        r.moveSide = r.laneWant >= r.lane ? 1.f : -1.f;
        r.lastMove = now;
      } else if (aheadCar >= 0 && speed >= aheadSpeed - 1.f) {
        float side = r.passSide;
        r.passSide = -r.passSide;  // the other side next time
        for (float s : {side, -side}) {  // out beside it, on a side that's road with nobody there
          float want = std::clamp(aheadLat + kPassLane * s, -kPassLaneMax, kPassLaneMax);
          size_t j = std::min(k + 1, aiPath_.size() - 1);
          Vec3 lj = pathLeft(j), sp{aiPath_[j].x + lj.x * want, aiPath_[j].y + lj.y * want, aiPath_[j].z};
          if (!w_.onRoad(sp) || !w_.spaceFree(sp, kBailClear)) continue;
          r.move = Racer::kPass;
          r.passing = aheadCar;
          r.laneWant = want;
          r.lastMove = now;
          break;
        }
      }
    } else if (r.move == Racer::kDefend) {
      if (!withYou || gap < 2.f || gap > kDefendRange + 10.f) {
        r.move = Racer::kNone;  // you're past or gone: back onto the racing line
      } else if (gap >= kDefendMinGap) {  // you move further over: it may follow that way, never back across
        float want = std::clamp(lat(me), -cover, cover);
        if ((want - r.laneWant) * r.moveSide > 0) r.laneWant = want;
      }
    } else if (r.move == Racer::kPass) {  // until it's 8 m past the car, or dropped well back
      float g = -1e9f;  // how far the car it's passing is ahead of it
      if (r.passing == 0) {
        if (withYou) g = -gap;
      } else {
        for (auto& o : racers_)
          if (o.car == r.passing && o.finishedAt == -1 && w_.racerOk(o.car))
            g = theirLeft - remainingAi(w_.racerPos(o.car), o.next);
      }
      if (g < -8.f || g > kAttackRange + 10.f) r.move = Racer::kNone;
    }
    // traffic and things on its line ahead: round them (a dodge takes over from a defend or pass), or behind them
    float followSpeed = 0;
    bool follow = traffic(r, now, k, rp, speed, me, followSpeed);
    // a spot ahead in a moved line is clear: itself, you and the race's own cars (going the same way) don't count -
    // only others (traffic, oncoming). passingOnly: of the race's cars only the one being passed is let off.
    auto clear = [&](Vec3 sp, bool passingOnly) {
      if (dist2d(sp, rp) <= 8.f) return true;
      if (dist2d(sp, me) < kBailClear + 2.5f) return true;
      for (auto& o : racers_) {
        if (&o == &r || o.finishedAt != -1 || !w_.racerOk(o.car)) continue;
        if (passingOnly && o.car != r.passing) continue;
        if (dist2d(sp, w_.racerPos(o.car)) < kBailClear + 2.5f) return true;
      }
      return w_.spaceFree(sp, kBailClear);
    };
    // a car in the moved line ahead (traffic coming the other way, another car): give it up, back in
    if (r.move != Racer::kNone && r.move != Racer::kDodge && std::fabs(r.lane) > 0.3f) {
      for (size_t j = k; j <= std::min(k + 1, aiPath_.size() - 1); j++) {
        Vec3 lj = pathLeft(j), sp{aiPath_[j].x + lj.x * r.lane, aiPath_[j].y + lj.y * r.lane, aiPath_[j].z};
        if (!clear(sp, true)) { r.move = Racer::kNone; break; }
      }
    }
    // right behind you on your line with no way past: your speed, not a shove (round 20)
    // (once held it stays held while it's there - its speed drops below yours then; not while it moves out to pass)
    bool hold = withYou && gap < 0 && -gap < kHoldBehind && std::fabs(lat(me) - lat(rp)) < 2.f &&
                r.move != Racer::kPass && (speed > mySpeed || r.heldBack);
    if (hold || follow) {  // the slower of the two: your speed, the traffic's (new drive orders keep to it too)
      r.speedCap = std::min(hold ? std::max(3.f, mySpeed - 0.5f) : 1e9f, follow ? followSpeed : 1e9f);
      w_.setRacerSpeed(r.car, r.speedCap);
    } else if (r.heldBack || r.trafficHeld) {
      r.speedCap = -1;
      w_.setRacerSpeed(r.car, r.target);
    }
    r.heldBack = hold;
    r.trafficHeld = follow;
    // a narrow road (one lane each way), or any road with no traffic above easy (round 25): the whole road - its
    // centre - unless a car is coming the other way
    float line = 0, centre = 0;
    bool narrow = (k >= offroad_.size() || offroad_[k] != 1) && wholeRoadAt(k, centre);
    if (narrow) {
      for (size_t j = k; j <= std::min(k + 1, aiPath_.size() - 1); j++) {
        Vec3 lj = pathLeft(j), sp{aiPath_[j].x + lj.x * centre, aiPath_[j].y + lj.y * centre, aiPath_[j].z};
        if (!clear(sp, false)) r.yieldUntil = now + kYieldSeconds;  // only traffic counts as oncoming
      }
      line = now < r.yieldUntil ? centre - kHalfLane : centre;
    }
    float want = r.move == Racer::kNone ? line : r.laneWant;
    if (r.dodgeBack && (r.move != Racer::kNone || std::fabs(r.lane - want) < 0.05f)) r.dodgeBack = r.backQuick = false;
    // towards it at the level's pace (round traffic quicker), only into free road (a dodge checked its lane itself)
    float pace = r.move == Racer::kDodge || r.backQuick ? kDodgeRate : r.dodgeBack ? kDodgeBackRate : rate;
    float stepTo = r.lane + std::clamp(want - r.lane, -pace * static_cast<float>(dt), pace * static_cast<float>(dt));
    if (stepTo != r.lane) {
      Vec3 at{base.x + l.x * stepTo, base.y + l.y * stepTo, base.z};
      bool ok = std::fabs(stepTo) < std::fabs(r.lane) ||
                (w_.onRoad(at) && (r.move == Racer::kDodge || w_.spaceFree(at, kFightClear)));
      if (ok) r.lane = stepTo;
    }
    bool settle = r.lane == want && std::fabs(r.lane - r.laneDriven) > 0.02f;
    if ((std::fabs(r.lane - r.laneDriven) >= kLaneRedrive || settle) && now - r.lastDrive >= kLaneRedriveEvery) {
      r.lastDrive = now;
      drive(r, drv);
    }
  }
}

float Race::remaining(Vec3 pos, size_t next) const {
  if (next >= course_.size()) return 0;
  return dist2d(pos, course_[next]) + after_[next];
}

float Race::remainingAi(Vec3 pos, size_t next) const {
  if (next >= aiPath_.size()) return 0;
  return dist2d(pos, aiPath_[next]) + aiAfter_[next];
}

void Race::start(double now) {
  after_.assign(course_.size(), 0.f);
  for (size_t i = course_.size() - 1; i-- > 0;) after_[i] = after_[i + 1] + dist2d(course_[i], course_[i + 1]);
  if (aiPath_.empty()) aiPath_ = course_;
  aiAfter_.assign(aiPath_.size(), 0.f);
  for (size_t i = aiPath_.size() - 1; i-- > 0;) aiAfter_[i] = aiAfter_[i + 1] + dist2d(aiPath_[i], aiPath_[i + 1]);
  Vec3 p = w_.playerPos();
  float h = w_.playerHeadingDeg() * 3.14159265f / 180.f;
  Vec3 fwd{-std::sin(h), std::cos(h), 0}, left{-std::cos(h), -std::sin(h), 0};  // GTA forward is (-sin h, cos h)
  Driving dr = drivingFor(opt_.difficulty, opt_);
  racers_.clear();
  // a grid two wide, you at the back (or in the middle, or in front); a place beside you that isn't on the road
  // (a narrow street) goes to the other side, else one behind the other
  int opponents = driftRun_ ? 0 : opt_.opponents;  // a drift track: just you
  int mine = opt_.startPos == 0 ? opponents : opt_.startPos == 1 ? opponents / 2 : 0;
  std::vector<GridSpot> grid = startingGrid(opponents, mine);
  auto spot = [&](float ahead, float side) {
    return Vec3{p.x + fwd.x * ahead + left.x * side, p.y + fwd.y * ahead + left.y * side, p.z};
  };
  for (auto& g : grid) {
    if (g.left == 0 || w_.onRoad(spot(g.ahead, g.left))) continue;
    if (w_.onRoad(spot(g.ahead, -g.left))) { g.left = -g.left; continue; }  // the other side of you
    grid = startingGrid(opponents, mine, true);  // too narrow for two: one behind the other
    break;
  }
  // the way the course goes from here (the road's direction, your way): what the opponents face
  Vec3 courseDir = fwd;
  if (aiPath_.size() > 1 || (!aiPath_.empty() && dist2d(aiPath_[0], p) > 5.f)) {
    Vec3 to = dist2d(aiPath_[0], p) > 5.f ? aiPath_[0] : aiPath_[1];
    float l = dist2d(to, p);
    if (l > 1.f) courseDir = {(to.x - p.x) / l, (to.y - p.y) / l, 0};
  }
  std::vector<std::string> models = pickCars();
  std::vector<Vec3> used;  // grid places given out
  size_t nextSpare = static_cast<size_t>(opponents);  // mixed: a model that won't spawn is swapped for a spare
  for (int i = 0; i < opponents; i++) {
    std::string model = models[static_cast<size_t>(i) % models.size()];
    GridSpot g = grid[static_cast<size_t>(i)];
    // straight back from you it can miss the road (a bend, a house): onto the road nearby - but never onto a place
    // already taken (two places can share a road node): then a row further back, else where it was
    auto taken = [&](Vec3 q) {  // a car here would touch another (or you): its length ahead/behind, its width beside
      auto touches = [&](Vec3 u) {  // (round 25: a place moved onto the road landed 3 m in front of you)
        float dx = q.x - u.x, dy = q.y - u.y;
        return std::fabs(dx * fwd.x + dy * fwd.y) < kGridCarLength && std::fabs(dx * left.x + dy * left.y) < kGridCarWidth;
      };
      if (touches(p)) return true;
      for (auto& u : used) if (touches(u)) return true;
      return false;
    };
    Vec3 at = spot(g.ahead, g.left), first = at;
    for (int back = 0; back < 4; back++) {
      Vec3 q = spot(g.ahead - kGridRow * static_cast<float>(back), g.left);
      if (!w_.onRoad(q)) {
        Vec3 node;
        float nh;
        if (w_.roadNode(q, node, nh) && dist2d(node, q) < kGridSnap) q = {node.x, node.y, q.z};
      }
      if (!taken(q)) { at = q; break; }
      at = first;
    }
    used.push_back(at);
    float gz;
    at.z = w_.groundZ({at.x, at.y, p.z + 4.f}, gz) ? gz + 0.5f : p.z + 0.5f;
    float heading = roadHeading(at, courseDir);
    int car = w_.spawnRacer(model, at, heading);
    for (int tries = 0; !car && models.size() > 1 && tries < 3 && nextSpare < models.size(); tries++) {
      model = models[nextSpare++];
      car = w_.spawnRacer(model, at, heading);
    }
    if (car) {
      w_.setRacerSkill(car, dr.ability, dr.aggressiveness);
      Racer r{car, model};
      r.power = opt_.power * dr.power;
      w_.setRacerPower(car, r.power);
      racers_.push_back(r);
    }
  }
  if (opponents > 0 && racers_.empty()) {
    say("Couldn't make any opponent cars (check race_cars in gta_link.ini)", now);
    state_ = State::Idle;
    return;
  }
  offroad_.assign(aiPath_.size(), -1);
  roadLanes_.assign(aiPath_.size(), -1);  // a new course: its roads looked up again
  roadCentre_.assign(aiPath_.size(), 0.f);
  const Pace* best = nullptr;
  for (auto& kp : paces_) if (kp.first == courseKey_) best = &kp.second;
  director_.begin(aiPath_, best, directorFor(opt_.difficulty), opt_.catchUp, opt_.power * dr.power);
  myAi_ = 0;
  ownLine_ = route_ != 0;  // a recorded route or drift track: its own line on the map (a waypoint race: GTA's GPS)
  lineFrom_ = 0;
  lineAlong_ = 0;
  if (ownLine_ && !aiPath_.empty()) {  // from the countdown on
    w_.routeLine(driftRun_ ? routeDots(driftPts_, 0, kDotEvery, kDriftDotsAhead)
                            : routeDots(aiPath_, 0, kDotEvery, kDotsAhead));
    lineShown_ = true;
  }
  myNext_ = 0;
  mySplits_.clear();
  bestLapThisRace_ = -1;
  newRecord_ = newLapRecord_ = false;
  delta_.clear();
  w_.target(course_[0], true);
  raceKm_ = remaining(p, 0) / 1000.f;
  startAt_ = now + kCountdown;
  lapStart_ = 0;
  playerFinish_ = -1;
  lastTune_ = 0;
  state_ = State::Countdown;
}

void Race::racing(double now) {
  bool last = myNext_ + 1 >= course_.size();
  if (myNext_ < course_.size() && state_ != State::Results) w_.drawCheckpoint(course_[myNext_], last);
  Driving dr = drivingFor(opt_.difficulty, opt_);
  if (state_ == State::Countdown) {
    double left = startAt_ - now;
    if (left > 0) {
      w_.text(0.5f, 0.35f, std::to_string(static_cast<int>(std::ceil(left))), 1.2f);
      return;
    }
    for (auto& r : racers_) drive(r, dr);
    state_ = State::Racing;
    driftBase_ = driftNow_;  // a drift run counts from GO
  }
  double t = now - startAt_;
  if (t < 1.0) w_.text(0.5f, 0.35f, "GO!", 1.2f);
  const Record* rec = findRecord(courseKey_);

  // you: through your next checkpoint; splits against your best run; lap times
  Vec3 me = w_.playerPos();
  if (state_ == State::Racing && playerFinish_ < 0 && myNext_ < course_.size()) {
    float rad = myNext_ + 1 == course_.size() ? opt_.finishRadius : opt_.checkpointRadius;
    if (dist2d(me, course_[myNext_]) < rad) {
      mySplits_.push_back(t);
      if (course_.size() > 1) {  // your time here, and against your best run once there is one
        delta_ = "checkpoint " + std::to_string(myNext_ + 1) + "   " + raceTime(t);
        if (rec && myNext_ < rec->splits.size()) delta_ += "   " + deltaTime(t - rec->splits[myNext_]) + " vs best";
        deltaUntil_ = now + 3;
      }
      if (lapsThisRace_ > 1 && (myNext_ + 1) % perLap_ == 0) {  // a lap done
        double lap = t - lapStart_;
        lapStart_ = t;
        if (bestLapThisRace_ < 0 || lap < bestLapThisRace_) bestLapThisRace_ = lap;
        delta_ = "Lap " + raceTime(lap) + (rec && rec->bestLap > 0 ? "  (" + deltaTime(lap - rec->bestLap) + " vs best lap)" : "");
        deltaUntil_ = now + 4;
      }
      if (++myNext_ >= course_.size()) { playerFinish_ = t; w_.target(course_.back(), false); }
      else w_.target(course_[myNext_], true);
    }
  }
  float myLeft = playerFinish_ >= 0 ? 0.f : remaining(me, myNext_);
  myLeft_ = myLeft;
  if (driftRun_ && state_ == State::Racing && playerFinish_ < 0) {
    driftScore_ = std::max(0.0, driftNow_ - driftBase_);  // (the counter reset in F6 meanwhile: not below 0)
    // your place along the recorded track: the nearest of the next few segments (never back)
    float bestD = 1e9f;
    size_t from = driftSeg_;
    for (size_t i = from; i + 1 < driftPts_.size() && i < from + 4; i++) {
      Vec3 a = driftPts_[i], b = driftPts_[i + 1];
      float lx = b.x - a.x, ly = b.y - a.y, l2 = lx * lx + ly * ly;
      float tt = l2 > 1e-3f ? std::clamp(((me.x - a.x) * lx + (me.y - a.y) * ly) / l2, 0.f, 1.f) : 0.f;
      Vec3 q{a.x + lx * tt, a.y + ly * tt, 0};
      float dq = dist2d(q, me);
      if (dq < bestD) { bestD = dq; driftSeg_ = i; driftAlong_ = driftAlongPts_[i] + tt * std::sqrt(l2); }
    }
    driftOff_ = bestD;
  }
  if (state_ == State::Racing && playerFinish_ < 0) {  // your pace: your speed at each AI path point you pass
    float v = w_.playerSpeed();
    director_.seenSpeed(v);
    // the furthest point near you a little way ahead (a shortcut, a parallel street or a rewind doesn't stop it)
    size_t hit = aiPath_.size();
    for (size_t k = myAi_; k < aiPath_.size() && k < myAi_ + kPaceWindow; k++)
      if (dist2d(me, aiPath_[k]) < kPaceNear) hit = k;
    if (hit < aiPath_.size()) {
      for (size_t k = myAi_; k <= hit; k++)
        if (dist2d(me, aiPath_[k]) < kPaceNear) director_.yourSpeed(k, v);
      myAi_ = hit + 1;
    }
    // the route's own line on the map from here on (2 Dec: GTA's GPS went its own way, wrong in the docks), drawn
    // again every few points you pass
    // (a drift track: your place found along it the way its zones find it - its points are 2 m apart in the zones
    // and you drift wide of them, so the pace window above lost you there; round 26 "not good for drift")
    // Its points can also be 40 m apart: drawn again by metres, not points, or passed dots stayed 150 m behind you
    if (ownLine_ && driftRun_) {
      if (driftAlong_ >= lineAlong_ + kDotEvery) {
        lineAlong_ = driftAlong_;
        w_.routeLine(dotsLeft(driftPts_, driftSeg_, kDriftDotsAhead));
        lineShown_ = true;
      }
    } else if (ownLine_ && !aiPath_.empty() && myAi_ >= lineFrom_ + kLineRedraw) {
      lineFrom_ = myAi_;
      w_.routeLine(dotsLeft(aiPath_, std::min(myAi_, aiPath_.size() - 1), kDotsAhead));
      lineShown_ = true;
    }
  } else if (lineShown_ && state_ != State::Countdown) {
    w_.routeLine({});  // finished: off the map
    lineShown_ = false;
  }

  // the AI: next checkpoint, finish, stuck, catch-up
  bool tune = now - lastTune_ > 1.0;
  if (tune) lastTune_ = now;
  double lastAi = -1;
  bool aiDone = true;
  for (auto& r : racers_) {
    if (r.finishedAt == -1) {
      if (!w_.racerOk(r.car)) { r.finishedAt = -2; }  // wrecked or gone: DNF
      else {
        Vec3 rp = w_.racerPos(r.car);
        bool isFinal = r.next + 1 >= aiPath_.size();
        float here = dist2d(rp, aiPath_[r.next]);
        // past a point it went wide of: the next one is already closer, and near
        bool past = !isFinal && dist2d(rp, aiPath_[r.next + 1]) < here && here < 2 * opt_.checkpointRadius;
        if (here < (isFinal ? opt_.finishRadius : opt_.checkpointRadius) || past) {
          if (isFinal) r.finishedAt = t;
          else { ++r.next; drive(r, dr); }
        }
        if (r.finishedAt == -1 && state_ == State::Racing && t > 6) {
          if (w_.racerSpeed(r.car) > 3.f || r.trafficHeld) { r.slowSince = -1; r.unstuck = 0; }  // following: not stuck
          else if (r.slowSince < 0) r.slowSince = now;
          else if (now - r.slowSince > 3.0) {
            // stuck: drive on again; then put it back on the road a little ahead; then at its next point
            int n = r.unstuck++ % 3;
            Vec3 ahead = aiPath_[r.next];
            if (n == 1) {
              float len = dist2d(ahead, rp);
              Vec3 probe = len > 15 ? Vec3{rp.x + (ahead.x - rp.x) * 15 / len, rp.y + (ahead.y - rp.y) * 15 / len, rp.z} : ahead;
              Vec3 road;
              float hdg;
              // facing along its path (GTA's road node may point the other way: the car would turn round)
              if (w_.roadNode(probe, road, hdg))
                w_.moveRacer(r.car, {road.x, road.y, road.z + 0.5f}, gtaHeadingDeg({ahead.x - rp.x, ahead.y - rp.y, 0}));
            } else if (n == 2) {
              placeOnPath(r, r.next);
            }
            drive(r, dr);
            r.slowSince = now;
          }
          // turned round (spun in a crash, or GTA's pathfinding took it the other way, round 22): out of sight, put
          // back on its path; in sight, straight back to it (it turns there instead of finding a way round)
          Vec3 to{aiPath_[r.next].x - rp.x, aiPath_[r.next].y - rp.y, 0};
          float len = std::hypot(to.x, to.y);
          Vec3 f = w_.racerForward(r.car);
          bool backwards = len > 5.f && (f.x * to.x + f.y * to.y) / len < kBackwardsCos;
          if (!backwards) {
            r.backSince = -1;
            if (r.turning) { r.turning = false; drive(r, dr); }
          } else if (r.backSince < 0) {
            r.backSince = now;
          } else if (now - r.backSince > kBackwardsSeconds && !r.turning) {
            if (!w_.racerVisible(r.car)) {
              placeOnPath(r, r.next);
              r.backSince = -1;
            } else {
              r.turning = true;
            }
            drive(r, dr);
          }
        }
        float behind = remainingAi(rp, r.next) - myLeft;  // > 0: further from the finish than you
        if (tune && state_ == State::Racing) {  // the director: speed from the road ahead, your pace and the pack
          Order o = director_.order({r.next, behind, w_.racerSpeed(r.car), w_.racerVisible(r.car)}, now, r.target);
          // off the road: GTA's cars don't slide on loose ground like yours does
          bool off = r.next < offroad_.size() && offroad_[r.next] == 1;
          if (off) o.targetSpeed = std::min(o.targetSpeed, o.limit * kOffroadPace);
          r.target = o.targetSpeed;
          r.lastOrder = o;
          w_.setRacerSpeed(r.car, o.targetSpeed);
          if (std::fabs(o.power - r.power) > 0.03f) { r.power = o.power; w_.setRacerPower(r.car, o.power); }
        }
        // dropped far back (a crash, stuck in traffic) and out of sight: back into the race, some way behind you
        if (r.finishedAt == -1 && opt_.rejoin && state_ == State::Racing && t > 10 && playerFinish_ < 0) {
          if (behind < kRejoinBehind || w_.racerSpeed(r.car) >= kRejoinStuckSpeed) r.farSince = -1;  // slow: the director's
          else if (r.farSince < 0) r.farSince = now;
          else if (now - r.farSince > kRejoinSeconds && dist2d(rp, me) > kRejoinGap) {
            size_t k = r.next;
            while (k + 1 < aiPath_.size() && aiAfter_[k + 1] >= myLeft + kRejoinGap) k++;
            if (k > r.next && dist2d(aiPath_[k], me) > kRejoinAway) {
              placeOnPath(r, k);
              r.next = std::min(k + 1, aiPath_.size() - 1);
              drive(r, dr);
              r.slowSince = -1;
            }
            r.farSince = -1;
          }
        }
      }
    }
    if (r.finishedAt == -1) aiDone = false;
    lastAi = std::max(lastAi, r.finishedAt);
  }

  // defending and passing: the race lines
  if (state_ == State::Racing && t > 3) {
    float h = w_.playerHeadingDeg() * 3.14159265f / 180.f;
    Vec3 myHeading{-std::sin(h), std::cos(h), 0};
    // by the course's direction where you are, not the way your car points (spun after a crash it can point
    // backwards), and only while you're actually racing along it
    Vec3 myFwd = myHeading;
    if (!aiPath_.empty()) {
      size_t k = std::min(myAi_, aiPath_.size() - 1);
      Vec3 a = k > 0 ? aiPath_[k - 1] : me, b = aiPath_[k];
      float len = dist2d(a, b);
      if (len > 1.f) myFwd = {(b.x - a.x) / len, (b.y - a.y) / len, 0};
    }
    bool youRacing = w_.playerSpeed() > kFightMinSpeed && myHeading.x * myFwd.x + myHeading.y * myFwd.y > 0.5f;
    raceLines(now, me, myLeft, youRacing);
  }

  // standings: finished by time, then by distance left along the course
  struct Entry { std::string name; double time; float left; bool me; };
  std::vector<Entry> e{{"You", playerFinish_, myLeft, true}};
  for (auto& r : racers_)
    e.push_back({r.model, r.finishedAt >= 0 ? r.finishedAt : -1,
                 r.finishedAt == -2 || !w_.racerOk(r.car) ? 1e9f : remainingAi(w_.racerPos(r.car), r.next), false});
  std::stable_sort(e.begin(), e.end(), [](const Entry& a, const Entry& b) {
    bool fa = a.time >= 0, fb = b.time >= 0;
    if (fa != fb) return fa;
    return fa ? a.time < b.time : a.left < b.left;
  });
  int pos = 1;
  for (size_t i = 0; i < e.size(); i++) if (e[i].me) pos = static_cast<int>(i) + 1;

  char line[160];
  if (driftRun_) {  // a drift track: your score from GO to the finish, not a race
    if (state_ == State::Countdown || state_ == State::Racing) drawZones(me);
    double best = -1;
    for (auto& kb : driftBest_) if (kb.first == courseKey_) best = kb.second;
    if (state_ == State::Racing) {
      std::snprintf(line, sizeof line, "DRIFT TRACK  %s%s%s   %.1f km to go", thousands(driftScore_).c_str(),
                    best >= 0 ? "   best " : "", best >= 0 ? thousands(best).c_str() : "", myLeft / 1000.f);
      w_.text(0.5f, 0.06f, line, 0.5f);
      if (driftBonus() > 1) w_.text(0.5f, 0.10f, "DRIFT ZONE x2", 0.6f);
      if (playerFinish_ >= 0 || t > kMaxRace) {
        finishRace(now, t);
        w_.saveResults(courseName_ + ", drift score " + thousands(driftScore_) + (newRecord_ ? "  (new best)" : "") +
                       (acCar_.empty() ? "" : ", you in " + acCar_));
      }
    }
    if (state_ == State::Results) {
      std::vector<std::pair<std::string, std::string>> rows{
          {"Your score", playerFinish_ >= 0 ? thousands(driftScore_) : "not finished"}};
      for (auto& kb : driftBest_) if (kb.first == courseKey_) rows.push_back({"Best in this car", thousands(kb.second)});
      panel(newRecord_ ? "DRIFT TRACK - NEW BEST!" : "DRIFT TRACK", rows, 0,
            {courseName_ + (acCar_.empty() ? "" : "   " + acCar_), opt_.raceKey + " closes"});
    }
    return;
  }
  if (state_ == State::Racing) {
    std::string extra;
    if (lapsThisRace_ > 1)
      extra = "   lap " + std::to_string(std::min<size_t>(myNext_ / perLap_ + 1, lapsThisRace_)) + "/" + std::to_string(lapsThisRace_);
    else if (course_.size() > 1)
      extra = "   checkpoint " + std::to_string(std::min(myNext_ + 1, course_.size())) + "/" + std::to_string(course_.size());
    std::string where = racers_.empty() ? "TIME TRIAL" : "Position " + std::to_string(pos) + "/" + std::to_string(e.size());
    // the gaps to the cars just ahead and behind you, in seconds at your speed
    float ahead = 1e9f, back = 1e9f;
    for (auto& x : e) {
      if (x.me || x.time >= 0 || x.left >= 1e8f) continue;
      float d = myLeft - x.left;  // > 0: it's ahead of you
      if (d > 0) ahead = std::min(ahead, d);
      else back = std::min(back, -d);
    }
    float v = std::max(w_.playerSpeed(), 8.f);
    char gaps[64] = "";
    if (playerFinish_ < 0 && ahead < 1e8f) std::snprintf(gaps, sizeof gaps, "   ahead %.1f s", ahead / v);
    if (playerFinish_ < 0 && back < 1e8f)
      std::snprintf(gaps + std::strlen(gaps), sizeof gaps - std::strlen(gaps), "   behind %.1f s", back / v);
    where += gaps;
    std::snprintf(line, sizeof line, "%s   %s   %.1f km to go%s%s%s", where.c_str(),
                  raceTime(playerFinish_ >= 0 ? playerFinish_ : t).c_str(), myLeft / 1000.f, extra.c_str(),
                  rec ? "   best " : "", rec ? raceTime(rec->total).c_str() : "");
    w_.text(0.5f, 0.06f, line, 0.5f);
    if (now < deltaUntil_) w_.text(0.5f, 0.11f, delta_, 0.55f);
    if (opt_.directorInfo) {  // F6: what the director tells each opponent
      float iy = 0.42f;
      for (auto& r : racers_) {
        char b[200], tr[48] = "";
        if (r.trafficGap >= 0)
          std::snprintf(tr, sizeof tr, "  traffic %.0f m: %s", r.trafficGap,
                        r.move == Racer::kDodge ? "going round" : r.trafficHeld ? "following" : "no way round yet");
        std::snprintf(b, sizeof b, "%s: target %.0f km/h (limit ahead %.0f) pack x%.2f power %.2f%s%s", r.model.c_str(),
                      r.target * 3.6f, r.lastOrder.limit * 3.6f, r.lastOrder.factor, r.power,
                      w_.racerVisible(r.car) ? "" : " (out of sight)", tr);
        w_.text(0.5f, iy, b, 0.3f);
        iy += 0.025f;
      }
    }
    bool over = (playerFinish_ >= 0 && (aiDone || t - playerFinish_ > kWaitAfterPlayer)) ||
                (!racers_.empty() && aiDone && playerFinish_ < 0 && t - lastAi > kWaitAfterRacers) || t > kMaxRace;
    if (over) {
      finishRace(now, t);
      char head[160];
      std::snprintf(head, sizeof head, "%s, %.1f km, %zu opponents%s%s:", courseName_.c_str(), raceKm_, racers_.size(),
                    acCar_.empty() ? "" : ", you in ", acCar_.c_str());
      std::string all = head;
      for (size_t i = 0; i < e.size(); i++)
        all += "  " + std::to_string(i + 1) + ". " + e[i].name + " " + raceTime(e[i].time);
      if (newRecord_) all += "  (new record)";
      w_.saveResults(all);
    }
  }
  if (state_ == State::Results) {  // a panel like the menus: a row per car, yours highlighted
    std::vector<std::pair<std::string, std::string>> rows;
    int mine = -1;
    for (size_t i = 0; i < e.size() && i < 8; i++) {
      rows.push_back({std::to_string(i + 1) + ".  " + e[i].name, raceTime(e[i].time)});
      if (e[i].me) mine = static_cast<int>(i);
    }
    std::vector<std::string> info{courseName_ + (acCar_.empty() ? "" : "   " + acCar_)};
    rec = findRecord(courseKey_);
    if (rec) {
      std::snprintf(line, sizeof line, "best: %s%s%s%s", raceTime(rec->total).c_str(), rec->bestLap > 0 ? "   best lap: " : "",
                    rec->bestLap > 0 ? raceTime(rec->bestLap).c_str() : "", newLapRecord_ ? "  (new lap record)" : "");
      info.push_back(line);
    }
    // (GTA's text stops at a backslash: the path with /, and the key first)
    info.push_back(opt_.raceKey + " closes   saved to Documents/GtaAcLink/race_results.txt");
    panel(newRecord_ ? "RESULTS - NEW RECORD!" : "RESULTS", rows, mine, info);
  }
}

// A panel in the menus' style, in the middle of the screen: the race colour's title bar, rows (label on the left,
// value on the right; `mine` highlighted like a chosen menu row), and a dark box with lines of info under them.
void Race::panel(const std::string& title, const std::vector<std::pair<std::string, std::string>>& rows, int mine,
                 const std::vector<std::string>& info) {
  using A = RaceWorld::Align;
  const float pw = 0.34f, cx = 0.5f, x0 = cx - pw / 2, rowH = 0.034f;
  float y = 0.20f;
  int ar = driftRun_ ? 235 : 210, ag = driftRun_ ? 120 : 55, ab = driftRun_ ? 20 : 55;  // a drift track's orange
  w_.box(cx, y + 0.025f, pw, 0.05f, ar, ag, ab, 240);
  w_.textStyled(cx, y + 0.006f, title, 0.55f, A::kAlignCentre, 255, 255, 255);
  y += 0.05f;
  for (size_t i = 0; i < rows.size(); i++, y += rowH) {
    bool me = static_cast<int>(i) == mine;
    int c = me ? 235 : 0, t = me ? 20 : 255;
    w_.box(cx, y + rowH / 2, pw, rowH, c, c, c, me ? 235 : 175);
    w_.box(x0 + 0.002f, y + rowH / 2, 0.004f, rowH, ar, ag, ab, 255);
    w_.textStyled(x0 + 0.012f, y + 0.005f, rows[i].first, 0.36f, A::kAlignLeft, t, t, t);
    w_.textStyled(x0 + pw - 0.008f, y + 0.005f, rows[i].second, 0.36f, A::kAlignRight, t, t, t);
  }
  float ih = 0.012f + 0.026f * static_cast<float>(info.size());
  w_.box(cx, y + ih / 2, pw, ih, 0, 0, 0, 220);
  for (size_t i = 0; i < info.size(); i++)
    w_.textStyled(cx, y + 0.006f + 0.026f * static_cast<float>(i), info[i], 0.28f, A::kAlignCentre, 220, 220, 220);
}

// the drift zones near you on the road (round 21: they need to be visible): a gate at each end, a dot every ~6 m
// The zone editor (spec 2026-12-02-drift-zone-editor-design.md): drive along the track, Up starts/ends a zone where
// you are (inside one: removes it), Left/Right its width, Enter saves, F11 cancels.
constexpr float kEditNear = 15.f;  // presses count this close to the track's line

void Race::startEditing(double now) {
  editIndex_ = static_cast<size_t>(route_ - 1);
  const Route& r = routes_[editIndex_];
  // from its start (round 22): taken there first, then editing once the AC car is there too
  if (opt_.teleportToStart && state_ != State::Arriving && r.pts.size() > 1) {
    Vec3 dir{r.pts[1].x - r.pts[0].x, r.pts[1].y - r.pts[0].y, 0};
    if (w_.teleportPlayer(r.pts[0], roadHeading(r.pts[0], dir))) {
      editAfterArrive_ = true;
      state_ = State::Arriving;
      arriveAt_ = now;
      say("Taking you to the start of " + r.name + "...", now);
      return;
    }
  }
  edit_ = routes_[editIndex_];
  edit_.widths.resize(edit_.zones.size(), kZoneWidth);
  zoneOpen_ = false;
  zoneW_ = kZoneWidth;
  state_ = State::EditingZones;
  editView();
  w_.routeLine(routeDots(edit_.pts, 0, kDotEvery, kDotsAhead));
  say("Editing the zones of " + edit_.name + ": drive along it", now);
}

void Race::editView() {
  driftPts_ = edit_.pts;
  driftZones_ = edit_.zones;
  driftWidths_ = edit_.widths;
}

size_t Race::editPoint(Vec3 at) {
  auto& p = edit_.pts;
  size_t seg = 0;
  float best = 1e9f, bt = 0;
  for (size_t i = 0; i + 1 < p.size(); i++) {
    float lx = p[i + 1].x - p[i].x, ly = p[i + 1].y - p[i].y, l2 = lx * lx + ly * ly;
    float t = l2 > 1e-3f ? std::clamp(((at.x - p[i].x) * lx + (at.y - p[i].y) * ly) / l2, 0.f, 1.f) : 0.f;
    float d = std::hypot(p[i].x + lx * t - at.x, p[i].y + ly * t - at.y);
    if (d < best) { best = d; seg = i; bt = t; }
  }
  Vec3 q{p[seg].x + (p[seg + 1].x - p[seg].x) * bt, p[seg].y + (p[seg + 1].y - p[seg].y) * bt,
         p[seg].z + (p[seg + 1].z - p[seg].z) * bt};
  if (dist2d(q, p[seg]) < 1.f) return seg;  // a point already there
  if (dist2d(q, p[seg + 1]) < 1.f) return seg + 1;
  size_t at1 = seg + 1;  // on the line itself: the track keeps its shape
  p.insert(p.begin() + static_cast<long>(at1), q);
  for (auto& z : edit_.zones) {
    if (z.first >= at1) z.first++;
    if (z.second >= at1) z.second++;
  }
  if (zoneOpen_ && zoneStart_ >= at1) zoneStart_++;
  return at1;
}

void Race::editZones(double now) {
  w_.blockPhone();
  Vec3 me = w_.playerPos();
  auto& p = edit_.pts;
  std::vector<float> along(p.size(), 0.f);
  for (size_t i = 1; i < p.size(); i++) along[i] = along[i - 1] + dist2d(p[i - 1], p[i]);
  float mine = 0, off = 1e9f;  // where you are along the track, and how far from its line
  for (size_t i = 0; i + 1 < p.size(); i++) {
    float lx = p[i + 1].x - p[i].x, ly = p[i + 1].y - p[i].y, l2 = lx * lx + ly * ly;
    float t = l2 > 1e-3f ? std::clamp(((me.x - p[i].x) * lx + (me.y - p[i].y) * ly) / l2, 0.f, 1.f) : 0.f;
    float d = std::hypot(p[i].x + lx * t - me.x, p[i].y + ly * t - me.y);
    if (d < off) { off = d; mine = along[i] + t * std::sqrt(l2); }
  }
  int in = -1;  // the zone you're in
  for (size_t i = 0; i < edit_.zones.size(); i++)
    if (mine >= along[edit_.zones[i].first] - 3.f && mine <= along[edit_.zones[i].second] + 3.f) in = static_cast<int>(i);
  bool near = off <= kEditNear;
  bool upNow = w_.keyTapped(RaceWorld::kUp);
  if (upNow) {
    if (!near) {
      say("Drive onto the track (within 15 m of its line) to mark zones", now);
    } else if (zoneOpen_) {
      size_t end = editPoint(me);
      size_t a = std::min(zoneStart_, end), b = std::max(zoneStart_, end);  // driven back past its start: the other way
      zoneOpen_ = false;
      if (b > a) {
        edit_.zones.push_back({a, b});
        edit_.widths.push_back(zoneW_);
        say("Drift zone ends here", now);
      } else {
        say("Too short for a drift zone", now);
      }
    } else if (in >= 0) {
      edit_.zones.erase(edit_.zones.begin() + in);
      edit_.widths.erase(edit_.widths.begin() + in);
      say("Drift zone removed", now);
    } else {
      zoneStart_ = editPoint(me);
      zoneOpen_ = true;
      zoneW_ = kZoneWidth;
      say("Drift zone starts here (Up again where it ends; Left/Right: narrower/wider)", now);
    }
    // in the track's order
    std::vector<size_t> order(edit_.zones.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return edit_.zones[a].first < edit_.zones[b].first; });
    auto zs = edit_.zones;
    auto ws = edit_.widths;
    for (size_t i = 0; i < order.size(); i++) { edit_.zones[i] = zs[order[i]]; edit_.widths[i] = ws[order[i]]; }
    editView();
  }
  int dw = (w_.keyPressed(RaceWorld::kRight) ? 1 : 0) - (w_.keyPressed(RaceWorld::kLeft) ? 1 : 0);
  float shown = -1;
  if (zoneOpen_) {
    zoneW_ = std::clamp(zoneW_ + dw * kZoneWidthStep, kZoneWidthMin, kZoneWidthMax);
    shown = zoneW_;
  } else if (!upNow && in >= 0 && static_cast<size_t>(in) < edit_.widths.size()) {  // (not as Up changed them)
    float& wd = edit_.widths[static_cast<size_t>(in)];
    wd = std::clamp(wd + dw * kZoneWidthStep, kZoneWidthMin, kZoneWidthMax);
    shown = wd;
    if (dw) editView();
  }
  drawZones(me);
  char line[160], keys[160], in2[48] = "";
  if (shown > 0) std::snprintf(in2, sizeof in2, "   (%s, %.0f m wide)", zoneOpen_ ? "marking a zone" : "in a zone", shown);
  else if (!near) std::snprintf(in2, sizeof in2, "   (%.0f m from the track)", off);
  std::snprintf(line, sizeof line, "EDITING ZONES  %s, %zu zones%s", edit_.name.c_str(), edit_.zones.size() + (zoneOpen_ ? 1 : 0), in2);
  std::snprintf(keys, sizeof keys, "Up: zone start/end (in one: remove it)   Left/Right: its width   Enter: save   %s: cancel",
                opt_.raceKey.c_str());
  w_.text(0.5f, 0.06f, line, 0.45f);
  w_.text(0.5f, 0.095f, keys, 0.35f);
  if (!w_.keyPressed(RaceWorld::kEnter)) return;
  if (zoneOpen_) {  // an open zone ends where you are
    size_t end = near ? editPoint(me) : zoneStart_;
    size_t a = std::min(zoneStart_, end), b = std::max(zoneStart_, end);
    if (b > a) { edit_.zones.push_back({a, b}); edit_.widths.push_back(zoneW_); }
    zoneOpen_ = false;
  }
  routes_[editIndex_] = edit_;
  w_.saveRoutes(routes_);
  w_.routeLine({});
  state_ = State::Idle;
  say("Drift zones saved: " + std::to_string(edit_.zones.size()) + " on " + edit_.name, now);
}

void Race::drawZones(Vec3 me) {
  for (size_t zi = 0; zi < driftZones_.size(); zi++) {
    const auto& z = driftZones_[zi];
    if (z.second >= driftPts_.size()) continue;
    float wd = zi < driftWidths_.size() ? driftWidths_[zi] : kZoneWidth;
    bool near = false;
    for (size_t i = z.first; i <= z.second && !near; i++) near = dist2d(driftPts_[i], me) < kZoneShowMeters;
    if (!near) continue;
    w_.drawZoneMark(driftPts_[z.first], true, wd);  // a gate as wide as the zone at each end
    w_.drawZoneMark(driftPts_[z.second], true, wd);
    for (size_t i = z.first; i < z.second; i++) {  // dots along both its edges
      Vec3 a = driftPts_[i], b = driftPts_[i + 1];
      float len = dist2d(a, b);
      if (len < 0.01f) continue;
      Vec3 left{-(b.y - a.y) / len * wd / 2, (b.x - a.x) / len * wd / 2, 0};
      int n = std::max(1, static_cast<int>(len / kZoneDotEvery));
      for (int k = i == z.first ? 1 : 0; k < n; k++) {  // (a dot on the points between segments too)
        float f = static_cast<float>(k) / static_cast<float>(n);
        Vec3 p{a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.z + (b.z - a.z) * f};
        if (dist2d(p, me) >= kZoneShowMeters) continue;
        w_.drawZoneMark({p.x + left.x, p.y + left.y, p.z}, false, wd);
        w_.drawZoneMark({p.x - left.x, p.y - left.y, p.z}, false, wd);
      }
    }
  }
}

double Race::driftBonus() const {
  if (!driftRunning() || zoneFrac_.empty()) return 1;
  for (size_t i = 0; i < zoneFrac_.size(); i++) {  // metres along the recorded track, and within its width
    const auto& z = zoneFrac_[i];
    float half = i < zoneHalf_.size() ? zoneHalf_[i] : kZoneWidth / 2;
    if (driftAlong_ >= z.first - 3.f && driftAlong_ <= z.second + 3.f && driftOff_ <= half) return 2;
  }
  return 1;
}

void Race::finishRace(double now, double) {
  state_ = State::Results;
  resultsUntil_ = now + kResultsSeconds;
  w_.target(course_.back(), false);
  if (playerFinish_ < 0) return;
  if (driftRun_) {  // your best drift score on this track in this AC car
    std::pair<std::string, double>* had = nullptr;
    for (auto& kb : driftBest_) if (kb.first == courseKey_) had = &kb;
    if (!had || driftScore_ > had->second) {
      newRecord_ = true;
      if (had) had->second = driftScore_;
      else driftBest_.push_back({courseKey_, driftScore_});
      saveDriftBest();
    }
    return;
  }
  Record* rec = findRecord(courseKey_);
  if (!rec) { records_.push_back({courseKey_}); rec = &records_.back(); }
  if (rec->total < 0 || playerFinish_ < rec->total) {
    newRecord_ = true;
    rec->total = playerFinish_;
    rec->splits = mySplits_;
  }
  if (bestLapThisRace_ > 0 && (rec->bestLap < 0 || bestLapThisRace_ < rec->bestLap)) {
    newLapRecord_ = true;
    rec->bestLap = bestLapThisRace_;
  }
  w_.saveRecords(recordsToText(records_));
  // your best run with a pace on this course (or the first one: best times from before kept no pace): the
  // opponents go by it next time
  Pace* had = nullptr;
  for (auto& kp : paces_) if (kp.first == courseKey_) had = &kp.second;
  if (!had || had->total < 0 || playerFinish_ < had->total) {
    Pace p = director_.thisRun();
    p.total = playerFinish_;
    if (had) *had = p;
    else paces_.push_back({courseKey_, p});
    savePaces();
  }
}

void Race::saveDriftBest() {
  std::string text;
  char b[32];
  for (auto& kb : driftBest_) {
    std::snprintf(b, sizeof b, "|%.0f\n", kb.second);
    text += kb.first + b;
  }
  w_.saveDriftBest(text);
}

void Race::savePaces() {
  std::string text;
  for (auto& kp : paces_) text += paceToText(kp.first, kp.second) + "\n";
  w_.savePace(text);
}

void Race::end(bool remove) {
  for (auto& r : racers_) w_.releaseRacer(r.car, remove);
  racers_.clear();
  if (lineShown_) { w_.routeLine({}); lineShown_ = false; }
  if (!course_.empty()) w_.target(course_.back(), false);
  state_ = State::Idle;
}
