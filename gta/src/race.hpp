// Police chase key and street races against GTA AI drivers.
//   F10: police chase: no chase -> 3 stars -> 4 stars -> off
//   F11: race menu: route (to the map waypoint, a saved route, or record a new one by driving it), opponents,
//        their car; Enter starts; F11 during a race (or recording) cancels it. A saved route can be renamed (GTA's
//        on-screen keyboard; a new one is named right after recording) or deleted (Enter twice) from the menu.
// Routes are checkpoints dropped while you drive, so a race follows the roads you took (curvy ones too), not GTA's
// fastest way. The GTA side is behind RaceWorld so the logic is testable without the game.
#pragma once
#include <cmath>
#include <random>
#include <string>
#include <vector>
#include "director.hpp"
#include "link_math.hpp"

struct Route {
  std::string name;
  std::vector<Vec3> pts;  // pts[0] = start; the rest are checkpoints, the last one is the finish
  bool drift = false;     // a drift track: no opponents, your best drift score on it is kept
  std::vector<std::pair<size_t, size_t>> zones;  // drift zones (points count x2): from pts[first] to pts[second]
  std::vector<float> widths;  // ... and each one's width (m; missing: kZoneWidth)
};
constexpr float kZoneWidth = 14.f, kZoneWidthMin = 4.f, kZoneWidthMax = 30.f, kZoneWidthStep = 2.f;

// Something on the road near an opponent (spec 2026-12-02-race-traffic-design.md): a GTA vehicle (moving, parked,
// coming the other way) or an object standing in the road. vel: m/s (0 for objects); halfWidth: metres.
struct Obstacle {
  int id;
  Vec3 pos, vel;
  float halfWidth;
};

class RaceWorld {
 public:
  virtual ~RaceWorld() = default;
  enum Key { kPolice, kRace, kUp, kDown, kLeft, kRight, kEnter, kSettings };
  virtual bool keyPressed(Key k) = 0;           // edge-triggered (arrows repeat while held, for the menus)
  virtual bool keyTapped(Key k) { return keyPressed(k); }  // edge-triggered, never repeats
  virtual void blockPhone() = 0;                // call every frame the menu is open (arrow keys open GTA's phone)
  // to choose a new key with (the settings menu): the key held down now (a Windows key code; Esc, or one with a name
  // in keys.hpp), 0 = none; and GTA itself does nothing with any key or button this frame
  virtual int heldKey() { return 0; }
  virtual void blockControls() {}
  virtual int wanted() = 0;
  virtual void setWanted(int stars) = 0;        // 0 clears
  virtual bool waypoint(Vec3& out) = 0;         // the map waypoint (its height is unknown), false if none
  virtual Vec3 playerPos() = 0;
  virtual float playerHeadingDeg() = 0;
  virtual bool groundZ(Vec3 above, float& z) = 0;
  virtual float approxHeight(float x, float y) = 0;  // terrain height anywhere on the map (rough)
  virtual bool roadNode(Vec3 near, Vec3& out, float& headingDeg) = 0;  // closest road point for cars
  // The GPS route from you to dest (the yellow line to the map waypoint), a point every `step` metres; false if GTA
  // has none. Opponents follow it in waypoint races, so they take the roads you're shown.
  virtual bool gpsRoute(Vec3 dest, float step, std::vector<Vec3>& out) = 0;
  // A car of `model` with an AI driver, frozen in place; 0 if it couldn't be made.
  virtual int spawnRacer(const std::string& model, Vec3 pos, float headingDeg) = 0;
  virtual void driveRacer(int car, Vec3 dest, float maxSpeed, int drivingStyle) = 0;  // unfreeze, drive there
  virtual void setRacerPower(int car, float mult) = 0;  // 1 = the car's own power (catch-up when far behind)
  virtual void setRacerSkill(int car, float ability, float aggressiveness) = 0;  // 0..1 each
  virtual void moveRacer(int car, Vec3 pos, float headingDeg) = 0;  // put a stuck car back on the road
  virtual bool racerOk(int car) = 0;            // car and driver still there
  virtual Vec3 racerPos(int car) = 0;
  virtual float racerSpeed(int car) = 0;        // m/s
  virtual void releaseRacer(int car, bool remove) = 0;  // remove: delete now; else drive off and despawn later
  virtual void target(Vec3 pos, bool show) = 0;  // your next checkpoint: map blip with route; show=false removes it
  // a recorded route's own line on the map and minimap (instead of GTA's GPS to the blip, which takes GTA's idea of
  // the roads): a dot at each of these spots (routeDots); dots already on one of them stay, the rest go; empty:
  // all taken off again
  virtual void routeLine(const std::vector<Vec3>& /*dots*/) {}
  virtual void drawCheckpoint(Vec3 pos, bool finish) = 0;  // marker in the world, every frame
  virtual void text(float x, float y, const std::string& s, float scale = 0.45f) = 0;
  // For menus: a filled box (centre, size; screen 0..1; colour 0..255) and coloured text, left/centre/right aligned
  // at x (right: x is where the text ends). The defaults draw no box and plain centred text.
  enum Align { kAlignCentre, kAlignLeft, kAlignRight };
  virtual void box(float /*cx*/, float /*cy*/, float /*w*/, float /*h*/, int /*r*/, int /*g*/, int /*b*/, int /*a*/) {}
  virtual void textStyled(float x, float y, const std::string& s, float scale, Align /*a*/, int /*r*/, int /*g*/, int /*b*/) {
    text(x, y, s, scale);
  }
  virtual void saveResults(const std::string& oneLine) = 0;  // appended to the results file with the date
  virtual std::vector<Route> loadRoutes() = 0;
  virtual void saveRoutes(const std::vector<Route>& routes) = 0;
  virtual std::string loadRecords() = 0;             // best times file (see recordsToText)
  // Move you (and your car) there, facing headingDeg. False if it can't (then you're asked to drive there).
  virtual bool teleportPlayer(Vec3 /*pos*/, float /*headingDeg*/) { return false; }
  virtual bool playerSettled() { return true; }  // false while a teleport is still being carried out (AC car)
  virtual bool playerDeadOrArrested() { return false; }  // wasted or busted: chases and races end
  virtual bool playerUpsideDown() { return false; }  // your car on its roof or side
  virtual bool onRoad(Vec3 /*pos*/) { return true; }  // a car can stand there (for the starting grid)
  virtual bool spaceFree(Vec3 /*pos*/, float /*radius*/) { return true; }  // no car there (traffic, an opponent)
  // GTA's vehicles and objects in the road within `radius` of `at` (your car left out; the race's own cars may be in)
  virtual void obstaclesNear(Vec3 /*at*/, float /*radius*/, std::vector<Obstacle>& out) { out.clear(); }
  // the road at a spot: its centre (GTA's road node) and how many lanes it has (both ways); false = not known
  virtual bool roadInfo(Vec3 /*near*/, Vec3& /*centre*/, int& /*lanes*/) { return false; }
  // The race director: an opponent's cruise speed now (its drive task keeps going), whether you can see it, and
  // your pace per course (race_pace.txt, one course per line).
  virtual void setRacerSpeed(int /*car*/, float /*ms*/) {}
  virtual bool racerVisible(int /*car*/) { return true; }
  virtual Vec3 racerForward(int /*car*/) { return {0, 1, 0}; }  // which way it points (flat, length 1)
  virtual void pushRacer(int /*car*/, float /*ms*/) {}  // set its speed along where it points (out of your sight)
  virtual std::string loadPace() { return ""; }
  virtual std::string loadDriftBest() { return ""; }  // drift tracks: your best score per track + AC car
  virtual void saveDriftBest(const std::string& /*text*/) {}
  // a drift zone on the road: a gate (size: its width) at its ends, dots along its edges
  virtual void drawZoneMark(Vec3 /*at*/, bool /*gate*/, float /*size*/) {}
  virtual void savePace(const std::string& /*text*/) {}
  // Police pursuit (pursuit.hpp). A pursuit car is a racer too: racerOk, racerPos, setRacerPower, releaseRacer.
  virtual int spawnCop(Vec3 /*pos*/, float /*headingDeg*/) { return 0; }  // police car, officer, siren; 0 = failed
  virtual void chasePlayer(int /*car*/) {}                // after you: ram you, box you in
  virtual void setCopSpeed(int /*car*/, float /*ms*/) {}  // how fast it may go while chasing
  virtual void gtaPolice(bool /*cars*/, bool /*helisAndRoadblocks*/) {}  // GTA's own police on (true) or kept away
  virtual float playerSpeed() { return 0; }               // m/s
  virtual void policeSeeYou() {}  // GTA's own wanted level mustn't start "searching" (and end the chase) by itself
  // a police car can see you: close enough (150 m) and nothing in the way (the default: distance only)
  virtual bool copSeesYou(int car) {
    Vec3 c = racerPos(car), m = playerPos();
    return std::hypot(c.x - m.x, c.y - m.y) < 150.f;
  }
  virtual void searchArea(Vec3 /*centre*/, float /*radius*/, bool /*show*/) {}  // the search circle on the map
  // damage to a police car: 0..1 its engine (it slows and smokes), 1 wrecked, more than 1 on fire (it explodes)
  virtual void damageRacer(int /*car*/, float /*level*/) {}
  // a roadblock: police cars across the road at `at` (the road running along headingDeg), a gap in the middle with a
  // spike strip there if `spikes`; 0 if it couldn't be placed
  virtual int spawnRoadblock(Vec3 /*at*/, float /*headingDeg*/, bool /*spikes*/) { return 0; }
  virtual void removeRoadblock(int /*id*/) {}
  virtual void spikePlayer() {}  // you drove over a spike strip: burst your front tyres (AC gets them too)
  virtual bool pointOnScreen(Vec3 /*p*/) { return false; }  // a spot in your view (a car put there would pop up)
  virtual void saveRecords(const std::string& text) = 0;
  // GTA's on-screen keyboard, to name a route: askText opens it with `start` filled in (false if it can't);
  // textResult every frame after: 0 still typing, 1 done (out = the text), 2 cancelled.
  virtual bool askText(const std::string& /*start*/, int /*maxLength*/) { return false; }
  virtual int textResult(std::string& /*out*/) { return 2; }
};

// Groups of GTA cars about as fast as each other, for mixed fields (a new random pick every race): tuners, sports,
// muscle, super, and everything (all of them, fast and slow).
struct CarGroup {
  std::string name;
  std::vector<std::string> cars;
};
const std::vector<CarGroup>& carGroups();
std::vector<std::string> carChoices();  // the groups' cars once each (tuners, sports, muscle, super): F6's car chooser

struct RaceOptions {
  int opponents = 3;                   // 1..7
  std::vector<std::string> cars{"elegy2", "futo", "sultan", "jester", "zr350", "comet2", "banshee", "dominator"};
  float maxSpeed = 80.f;               // m/s the AI may go
  // GTA driving style flags: avoid cars/people/objects by steering round them, overtake on the wrong side, take the
  // shortest path; never stops for cars in front or for red lights.
  int drivingStyle = 787004;
  float finishRadius = 15.f;
  float checkpointRadius = 30.f;       // passing a checkpoint
  float recordSpacing = 40.f;          // metres between recorded route points (closer at turns): the AI follows them
  float checkpointSpacing = 150.f;     // your checkpoints: recorded points at least this far apart
  float catchUp = 1.5f;                // up to +150% power (and top speed) for opponents far behind you, "chaotic"
  int difficulty = 1;                  // 0 easy, 1 medium, 2 hard, 3 chaotic
  int laps = 3;                        // for circuits
  float power = 1.0f;                  // opponents' engine power, x difficulty
  bool teleportToStart = true;         // a route's start far away: take you there instead of asking you to drive
  bool rejoin = true;                  // opponents stuck far behind (out of sight) are put back in the race
  bool directorInfo = false;           // F6: a line per opponent (target speed, corner limit, pack, fight)
  int startPos = 0;                    // your place on the starting grid: 0 at the back, 1 in the middle, 2 in front
  bool noTraffic = false;              // F6 Traffic at 0: above easy, opponents use the whole road (round 25)
  unsigned seed = 0;                   // the random picks for mixed fields (0: different every race)
  std::string policeKey = "F10", raceKey = "F11";  // names for the on-screen hints
};

// Best times: per course (and lap count), the total, the time at each checkpoint (for live deltas) and the best lap.
struct Record {
  std::string course;          // route name + laps, or the waypoint's spot
  double total = -1;
  std::vector<double> splits;  // time at each checkpoint of the best run
  double bestLap = -1;
};

class Race {
 public:
  Race(RaceWorld& w, RaceOptions o = {});
  void tick(double now);

  enum class State { Idle, Menu, Arriving, Recording, Naming, Countdown, Racing, Results, EditingZones };
  State state() const { return state_; }
  // it has the keys (F6 stays shut meanwhile): its menu, naming, and recording or editing a drift track's zones
  bool menuOpen() const {
    return state_ == State::Menu || state_ == State::Naming || state_ == State::EditingZones ||
           (state_ == State::Recording && recording_.drift);
  }
  RaceOptions& options() { return opt_; }
  int chaseStars() const { return chase_; }  // the F10 police chase: 0 none, else its stars
  // the AC car you drive (its folder name): best times are kept per car ("Route 1 x3 @ ks_bmw_m1")
  void setCar(const std::string& acCar) { acCar_ = acCar; }
  // hold your car still: no going before GO, and no rolling away after the teleport to a route's start (a slope)
  bool holding() const { return state_ == State::Countdown || state_ == State::Arriving; }
  size_t racerCount() const { return racers_.size(); }
  // drift tracks: main feeds the drift counter (total + running combo) every frame; while a run is on, the drift
  // counter runs and its points count driftBonus() times (2 in a zone)
  void driftFeed(double totalPlusCombo) { driftNow_ = totalPlusCombo; }
  bool driftRunning() const { return driftRun_ && state_ == State::Racing && playerFinish_ < 0; }
  double driftBonus() const;

 private:
  struct Racer {
    int car;
    std::string model;
    size_t next = 0;           // index into aiPath_ of the point it's driving to
    double finishedAt = -1;    // -1 racing, -2 DNF, else seconds
    double slowSince = -1;     // stuck detection
    double farSince = -1;      // far behind you since (rejoin)
    int unstuck = 0;
    float power = 1;
    float target = 0;         // the director's speed for it (m/s), 0 = not set yet
    Order lastOrder{0, 1};
    // its race line (round 18): metres to the left (+) or right (-) of the racing line. Defending moves it slowly
    // onto your line and holds it there; passing moves it out beside the car ahead; then slowly back to 0.
    enum Move { kNone, kDefend, kPass, kDodge };  // kDodge: round traffic (or a thing) in its line
    Move move = kNone;
    float lane = 0, laneWant = 0, laneDriven = 0;
    float moveSide = 0;        // defending: the side it moved to (one move only, never back across)
    int passing = 0;           // passing: the car it's passing (0 = you)
    double lastMove = -100, lastDrive = -100;
    bool heldBack = false;     // held to your speed right behind you
    double yieldUntil = -1;    // a narrow road with a car coming the other way: in its own lane until then
    float passSide = 1;  // the side its next pass tries first (+1 left, -1 right): it changes every pass
    // traffic (2 Dec): what's in its way on its line ahead and what it does about it
    int dodging = 0;           // kDodge: the thing it's going round
    bool dodgeBack = false;    // ... and since then on its way back onto its line (at the dodge's pace)
    bool backQuick = false;    // ... quickly: a car coming the other way in that lane
    double backSince = -1;     // pointing the wrong way along its path since
    bool turning = false;      // ... and driving straight back to it now (GTA's roads off: it turns round there)
    bool trafficHeld = false;  // following something at its speed (no way round)
    int followId = 0;          // ... that thing (0: none)
    double followSince = -1;
    int givenUp = 0;           // followed it 6 s with no way round: left to GTA's AI
    float trafficGap = -1;     // for F6's info line: metres to the thing in its way (-1 none)
    float speedCap = -1;       // held back (behind you, behind traffic): no faster than this (m/s; -1 none)
  };
  enum Item { kRoute, kLaps, kOpponents, kCar, kDriving, kStart, kRename, kDelete, kEditZones };
  void raceLines(double now, Vec3 me, float myLeft, bool youRacing);  // defending and passing (lanes)
  // traffic on its line ahead: goes round it in a free lane, or follows it; true while it follows (its speed cap)
  bool traffic(Racer& r, double now, size_t k, Vec3 rp, float speed, Vec3 me, float& followSpeed);
  std::vector<Obstacle> seen_, others_;  // obstaclesNear's answer; you and the race cars (kept: no new lists a frame)
  double lastLanes_ = -1;
  bool isDrift(int i) const { return i >= 1 && i <= static_cast<int>(routes_.size()) && routes_[i - 1].drift; }
  bool driftRun_ = false;    // this run is on a drift track
  double driftNow_ = 0, driftBase_ = 0, driftScore_ = 0;
  std::vector<std::pair<float, float>> zoneFrac_;  // its zones: metres along the recorded track (start, end)
  std::vector<float> zoneHalf_;                   // ... and half their widths
  float driftOff_ = 0;                            // how far you are from the track's line (m)
  std::vector<float> driftWidths_;                // the zones' widths (drawn)
  float zoneW_ = kZoneWidth;                      // the zone being marked: its width
  // the zone editor: the drift track being edited (a copy: F11 drops it) and which one it is
  Route edit_;
  size_t editIndex_ = 0;
  bool editAfterArrive_ = false;                  // taken to its start: the editor begins once there
  void startEditing(double now);
  void editZones(double now);
  void editView();                                // what drawZones shows: edit_'s zones
  size_t editPoint(Vec3 at);                      // a point of edit_ at `at` (put into its line), its index
  std::vector<Vec3> driftPts_;                    // the track's recorded points
  std::vector<std::pair<size_t, size_t>> driftZones_;  // ... and its zones (point indices)
  std::vector<float> driftAlongPts_;              // ... and the metres to each along it
  size_t driftSeg_ = 0;                           // the segment you're on
  float driftAlong_ = 0;                          // your metres along the track
  float lineAlong_ = 0;                           // ... where its map dots were last drawn
  std::vector<std::pair<std::string, double>> driftBest_;  // "track @ car" -> best score
  float myLeft_ = 0;         // your distance to the finish (last frame)
  bool zoneOpen_ = false;    // recording a drift track: a zone has started
  size_t zoneStart_ = 0;
  Vec3 pathLeft(size_t i) const;               // the left of the course at AI path point i (flat, length 1)
  float roadHeading(Vec3 at, Vec3 dir) const;  // the road's heading there, its direction nearest dir (else dir)
  // the road at path point i is the opponents' to use whole (its centre the line, GTA lets them over the centre
  // line): one lane each way (round 20), or any road with F6 Traffic at 0 above easy (round 25). centre: the road
  // centre's offset from the path point (m, + left)
  bool wholeRoadAt(size_t i, float& centre);
  bool straightFrom(size_t i) const;  // the path runs on straight from point i (no bend or turn just ahead)
  std::vector<signed char> roadLanes_;     // per AI path point: -1 not looked up yet, 0 no road found, else its lanes
  std::vector<float> roadCentre_;          // ... the road centre's offset from the path point (m, + left)
  void police(double now);
  void menu(double now);
  void begin(double now);  // Enter in the menu: start recording, or the race (teleporting to a route's start first)
  void record(double now);
  void start(double now);
  void racing(double now);
  void finishRace(double now, double t);
  void drive(Racer& r, const struct Driving& dr);
  void placeOnPath(Racer& r, size_t k);  // move it onto the road at its path point k, facing along the path
  void end(bool remove);
  float remaining(Vec3 pos, size_t next) const;    // metres along your checkpoints to the finish
  float remainingAi(Vec3 pos, size_t next) const;  // metres along the opponents' path to the finish
  std::string carName(int i) const;  // menu choice i: a car from the list, or a mixed group
  std::vector<std::string> pickCars();  // this race's opponents' models (mixed: a random pick, no repeats)
  std::string withCar(const std::string& course) const;  // a course's best times key for the AC car you drive
  std::string routeName(int i) const;
  bool isCircuit(int routeChoice) const;
  std::vector<Item> items() const;
  Record* findRecord(const std::string& course);
  void say(const std::string& s, double now) { msg_ = s; msgUntil_ = now + 3.5; }
  void startNaming(size_t route, State back, double now);  // GTA's keyboard for routes_[route]'s name
  void naming(double now);
  void renameRoute(size_t route, const std::string& name);  // its best times keep going with it
  void deleteRoute(size_t route);

  RaceWorld& w_;
  RaceOptions opt_;
  State state_ = State::Idle;
  int chase_ = 0;               // stars of the F10 police chase (0 = none)
  int item_ = 0;                // index into items()
  int car_ = 0;                 // index into cars; from cars.size() on: a mixed group (carGroups)
  std::mt19937 rng_;
  int route_ = 0;               // 0 = map waypoint, 1..n = saved routes, n+1 = record a new one
  std::vector<Route> routes_;
  bool loaded_ = false;
  std::string acCar_;           // the AC car you drive (empty: unknown)
  Director director_;
  std::vector<std::pair<std::string, Pace>> paces_;  // your best pace per course key
  size_t myAi_ = 0;             // the next AI path point you pass (for your pace)
  bool ownLine_ = false;        // this race shows its route's own line on the map (routeLine) ...
  bool lineShown_ = false;      // ... it's on the map now ...
  size_t lineFrom_ = 0;         // ... drawn from this AI path point
  void savePaces();
  void saveDriftBest();
  void drawZones(Vec3 me);
  void panel(const std::string& title, const std::vector<std::pair<std::string, std::string>>& rows, int mine,
             const std::vector<std::string>& info);  // results etc. in the menus' style
  size_t naming_ = 0;           // the route being named
  State afterNaming_ = State::Idle;
  bool confirmDelete_ = false;  // Enter once on "Delete": asks for a second Enter
  std::vector<Record> records_;
  Route recording_;
  Vec3 recPrev_{};
  float recDir_ = 0;
  bool recDirOk_ = false;
  std::string courseName_, courseKey_;
  std::vector<Vec3> course_;    // checkpoints to drive through (all laps), last = finish
  std::vector<float> after_;    // after_[i]: metres from checkpoint i to the finish
  std::vector<Vec3> aiPath_;    // what the opponents drive along (dense: every recorded or GPS point), last = finish
  std::vector<float> aiAfter_;  // aiAfter_[i]: metres from aiPath_[i] to the finish
  std::vector<int> offroad_;    // per aiPath_ point: -1 not checked yet, 0 on a road, 1 off-road
  size_t perLap_ = 0;           // checkpoints per lap (circuits), else course_.size()
  int lapsThisRace_ = 1;
  size_t myNext_ = 0;
  std::vector<double> mySplits_;  // your time at each checkpoint
  double lapStart_ = 0, bestLapThisRace_ = -1;
  bool newRecord_ = false, newLapRecord_ = false;
  std::string delta_;
  double deltaUntil_ = 0;
  std::vector<Racer> racers_;
  double startAt_ = 0, playerFinish_ = -1, resultsUntil_ = 0, lastTune_ = 0, arriveAt_ = 0;
  float raceKm_ = 0;
  std::string msg_;
  double msgUntil_ = 0;
};

std::string raceTime(double seconds);  // 83.4 -> "1:23.4"
// Routes file: one route per line, "name|x,y,z;x,y,z;..." (GTA coordinates).
// A typed route name made safe for the files ('|' and ';' become '-', line breaks spaces; trimmed; at most 40 long).
std::string cleanRouteName(const std::string& typed);
std::string routesToText(const std::vector<Route>& routes);
std::vector<Route> routesFromText(const std::string& text);
// The starting grid: two side by side (or one behind the other), kGridRow metres between rows, you in place `mine`
// (0 = front right .. opponents = the last). Each opponent's place as metres ahead of you (negative: behind) and to
// your left (negative: right).
constexpr float kGridRow = 8.f, kGridSide = 3.5f;
struct GridSpot { float ahead, left; };
std::vector<GridSpot> startingGrid(int opponents, int mine, bool singleFile = false);
// Your checkpoints from a dense path: points at least `spacing` metres apart (along it), always the last one.
std::vector<Vec3> checkpointsOf(Vec3 start, const std::vector<Vec3>& path, float spacing);
// A route's dots on the map: every `every` metres along `path`, counted from its first point (so drawing it again
// from further on puts the dots still ahead on the very same spots), from path[from] up to `ahead` metres on.
std::vector<Vec3> routeDots(const std::vector<Vec3>& path, size_t from, float every, float ahead);
// Records file: one per line, "course|total|split;split;...|bestLap" (seconds; -1 = none). The course is the route
// (" xN" laps) and " @ " the AC car.
std::string recordsToText(const std::vector<Record>& records);
std::vector<Record> recordsFromText(const std::string& text);
// How the opponents drive at difficulty 0 easy, 1 medium, 2 hard, 3 chaotic.
constexpr int kDifficulties = 4;
struct Driving { int style; float ability, aggressiveness, speed, catchUp, power; const char* name; };
constexpr int kIgnoreRoads = 4194304;  // GTA driving style flag: find its own way, not along roads
Driving drivingFor(int difficulty, const RaceOptions& o);
