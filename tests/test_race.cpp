#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <tuple>
#include "race.hpp"

struct FakeWorld : RaceWorld {
  std::set<Key> keys;
  int stars = 0;
  bool haveWp = true;
  Vec3 wp{1000, 0, 0}, me{0, 0, 30};
  float heading = 270;  // facing east (+x)
  int next = 100;
  std::map<int, Vec3> cars;
  std::map<int, std::string> models;
  std::map<int, Vec3> dest;
  std::map<int, float> speed, power;
  std::set<int> driving, removed, released, gone, moved;
  bool blip = false, phoneBlocked = false;
  Vec3 blipAt{};
  std::vector<std::string> texts, saved;
  std::vector<Route> stored;
  bool keyPressed(Key k) override { return keys.erase(k) > 0; }
  void blockPhone() override { phoneBlocked = true; }
  int held = 0;  // the key held down now (a Windows key code)
  int heldKey() override { return held; }
  bool controlsBlocked = false;
  void blockControls() override { controlsBlocked = true; }
  int wanted() override { return stars; }
  void setWanted(int s) override { stars = s; }
  bool dead = false;
  bool playerDeadOrArrested() override { return dead; }
  bool upsideDown = false;
  bool playerUpsideDown() override { return upsideDown; }
  bool waypoint(Vec3& o) override { o = wp; return haveWp; }
  Vec3 playerPos() override { return me; }
  float playerHeadingDeg() override { return heading; }
  bool groundZ(Vec3, float& z) override { z = 30; return true; }
  float approxHeight(float, float) override { return 120; }  // a hill
  bool nodeBeside = false;  // GTA's nearest road is always right beside you (off-road, an airport)
  bool roadNode(Vec3 n, Vec3& o, float& h) override {
    if (nodeBeside) { o = {me.x, me.y + 10, 118}; h = 0; return true; }
    o = {n.x + 3, n.y, 118}; h = 270; return true;
  }
  bool screenAll = false;   // everything is in your view
  bool pointOnScreen(Vec3) override { return screenAll; }
  std::vector<Vec3> gps;  // a GPS route to hand out (empty: GTA has none)
  bool gpsRoute(Vec3, float, std::vector<Vec3>& out) override { out = gps; return !gps.empty(); }
  int spawnRacer(const std::string& m, Vec3 p, float) override { cars[next] = p; models[next] = m; speed[next] = 0; return next++; }
  std::map<int, int> styles;  // the driving style of each car's last drive order
  std::map<int, float> driveSpeed;  // the cruise speed of each car's last drive order
  void driveRacer(int c, Vec3 d, float sp, int st) override { driving.insert(c); dest[c] = d; styles[c] = st; driveSpeed[c] = sp; }
  void setRacerPower(int c, float m) override { power[c] = m; }
  std::map<int, float> ability;
  void setRacerSkill(int c, float a, float) override { ability[c] = a; }
  std::string recordsText;
  std::string loadRecords() override { return recordsText; }
  void saveRecords(const std::string& t) override { recordsText = t; }
  std::map<int, float> movedHeading;
  void moveRacer(int c, Vec3 p, float h) override { moved.insert(c); cars[c] = p; movedHeading[c] = h; }
  bool racerOk(int c) override { return !gone.count(c); }
  Vec3 racerPos(int c) override { return cars[c]; }
  float racerSpeed(int c) override { return speed[c]; }
  void releaseRacer(int c, bool remove) override { (remove ? removed : released).insert(c); }
  void target(Vec3 p, bool show) override { blip = show; blipAt = p; }
  void drawCheckpoint(Vec3, bool) override {}
  void text(float, float, const std::string& s, float) override { texts.push_back(s); }
  std::vector<std::string> styled;  // text drawn in the menus' style (panels)
  int boxes = 0;
  std::set<std::tuple<int, int, int>> boxColours;  // every colour boxes were drawn in
  void box(float, float, float, float, int r, int g, int b, int) override { boxes++; boxColours.insert({r, g, b}); }
  void textStyled(float, float, const std::string& s, float, Align, int, int, int) override {
    texts.push_back(s);
    styled.push_back(s);
  }
  bool inPanel(const std::string& part) const {
    for (auto& s : styled) if (s.find(part) != std::string::npos) return true;
    return false;
  }
  void saveResults(const std::string& s) override { saved.push_back(s); }
  std::vector<Route> loadRoutes() override { return stored; }
  void saveRoutes(const std::vector<Route>& r) override { stored = r; }
  bool canTeleport = false, settledNow = true;
  float teleHeading = -1;
  bool teleportPlayer(Vec3 p, float h) override { if (!canTeleport) return false; me = p; teleHeading = h; return true; }
  bool playerSettled() override { return settledNow; }
  std::vector<Vec3> cops;
  bool gtaCars = true, gtaAir = true;
  float mySpeed = 20;
  std::vector<int> copIds;
  int spawnCop(Vec3 p, float) override { cops.push_back(p); copIds.push_back(next); cars[next] = p; speed[next] = 20; return next++; }
  std::map<int, int> chased;  // chasePlayer calls per car
  void chasePlayer(int c) override { driving.insert(c); chased[c]++; }
  std::map<int, float> copSpeed, damage;
  void setCopSpeed(int c, float ms) override { copSpeed[c] = ms; }
  void damageRacer(int c, float level) override { damage[c] = level; }
  struct Block { Vec3 at; float heading; bool spikes; };
  std::map<int, Block> blocks;  // roadblocks standing
  int nextBlock = 1;
  int spawnRoadblock(Vec3 at, float h, bool spikes) override { blocks[nextBlock] = {at, h, spikes}; return nextBlock++; }
  void removeRoadblock(int id) override { blocks.erase(id); }
  int burst = 0;
  void spikePlayer() override { burst++; }
  void gtaPolice(bool c, bool a) override { gtaCars = c; gtaAir = a; }
  float playerSpeed() override { return mySpeed; }
  std::map<int, float> cruise;  // the director's speed per car
  void setRacerSpeed(int c, float ms) override { cruise[c] = ms; }
  std::set<int> hidden;         // cars you can't see
  bool racerVisible(int c) override { return !hidden.count(c); }
  std::map<int, Vec3> fwd;      // which way each car points (default east)
  Vec3 racerForward(int c) override { auto it = fwd.find(c); return it == fwd.end() ? Vec3{1, 0, 0} : it->second; }
  std::map<int, float> pushed;  // forward speeds set (m/s)
  void pushRacer(int c, float ms) override { pushed[c] = ms; speed[c] = ms; }
  std::string paceText;
  std::string loadPace() override { return paceText; }
  void savePace(const std::string& t) override { paceText = t; }
  bool canSee = true;  // police cars within 150 m can see you (false: buildings in the way)
  bool copSeesYou(int c) override {
    Vec3 p = cars[c];
    return canSee && std::hypot(p.x - me.x, p.y - me.y) < 150.f;
  }
  Vec3 searchAt{};
  float searchRadius = 0;
  bool searchShown = false;
  void searchArea(Vec3 c, float r, bool show) override { searchAt = c; searchRadius = r; searchShown = show; }
  bool roadEverywhere = true;  // false: only y between -2 and +2 is road (a narrow street along x)
  bool onRoad(Vec3 p) override { return roadEverywhere || std::fabs(p.y) < 2.f; }
  std::vector<std::pair<Vec3, bool>> zoneMarks;  // drift zone marks drawn this frame (true: a gate)
  std::vector<float> gateSizes;                   // ... the gates' widths
  void drawZoneMark(Vec3 at, bool gate, float size) override {
    zoneMarks.push_back({at, gate});
    if (gate) gateSizes.push_back(size);
  }
  std::string driftBestText;
  std::string loadDriftBest() override { return driftBestText; }
  void saveDriftBest(const std::string& t) override { driftBestText = t; }
  bool carsEverywhere = false;
  bool carsBlock = false;  // spaceFree sees the cars themselves (you and the opponents)
  bool spaceFree(Vec3 p, float r) override {
    if (carsEverywhere) return false;
    if (!carsBlock) return true;
    if (std::hypot(p.x - me.x, p.y - me.y) < r) return false;
    for (auto& [c, at] : cars) if (std::hypot(p.x - at.x, p.y - at.y) < r) return false;
    return true;
  }
  std::vector<std::vector<Vec3>> lines;  // every route line drawn on the map (empty: taken off)
  void routeLine(const std::vector<Vec3>& p) override { lines.push_back(p); }
  std::vector<Obstacle> things;  // GTA traffic, parked cars and objects for obstaclesNear
  void obstaclesNear(Vec3 at, float r, std::vector<Obstacle>& out) override {
    out.clear();
    for (auto& o : things) if (std::hypot(o.pos.x - at.x, o.pos.y - at.y) < r) out.push_back(o);
  }
  bool hasKeyboard = false;  // GTA's on-screen keyboard
  std::string kbStart, kbText;
  int kbStatus = 1;
  bool askText(const std::string& start, int) override { kbStart = start; return hasKeyboard; }
  int textResult(std::string& out) override { out = kbText; return kbStatus; }
  bool shown(const std::string& s) const { for (auto& t : texts) if (t.find(s) != std::string::npos) return true; return false; }
  void press(Race& r, Key k, double t) { keys = {k}; r.tick(t); }
  template <class M> void press(M& m, Key k, double t) { keys = {k}; m.tick(t, true); }
};

TEST_CASE("F10 cycles the police: none -> 3 stars -> 4 stars -> 5 stars -> off") {
  FakeWorld w; Race r(w);
  w.keys = {RaceWorld::kPolice}; r.tick(1); CHECK(w.stars == 3);
  w.keys = {RaceWorld::kPolice}; r.tick(2); CHECK(w.stars == 4);
  w.keys = {RaceWorld::kPolice}; r.tick(2.5); CHECK(w.stars == 5);
  w.keys = {RaceWorld::kPolice}; r.tick(3); CHECK(w.stars == 0);
  w.stars = 1;  // a wanted level GTA gave you: F10 starts a chase of its own on top
  w.keys = {RaceWorld::kPolice}; r.tick(4); CHECK(w.stars == 3);
  CHECK(r.chaseStars() == 3);
  w.stars = 0;  // lost them (or busted)
  r.tick(5);
  CHECK(r.chaseStars() == 0);
}

TEST_CASE("menu: choose 2 opponents in futos, you at the back of the grid, countdown, then they drive") {
  FakeWorld w; Race r(w, {.opponents = 3, .cars = {"elegy2", "futo"}});
  w.keys = {RaceWorld::kRace}; r.tick(1);
  REQUIRE(r.state() == Race::State::Menu);
  CHECK(w.phoneBlocked);
  w.keys = {RaceWorld::kDown}; r.tick(1.05);                      // route -> opponents
  w.keys = {RaceWorld::kLeft}; r.tick(1.1);                       // 3 -> 2 opponents
  w.keys = {RaceWorld::kDown}; r.tick(1.2);
  w.keys = {RaceWorld::kLeft}; r.tick(1.3);                       // car: mixed sports -> mixed tuners ...
  w.keys = {RaceWorld::kLeft}; r.tick(1.35);                      // ... -> futo
  w.keys = {RaceWorld::kEnter}; r.tick(1.4);
  REQUIRE(r.state() == Race::State::Countdown);
  REQUIRE(r.racerCount() == 2);
  for (auto& [c, m] : w.models) CHECK(m == "futo");
  for (auto& [c, p] : w.cars) CHECK(p.x > -1);                   // you start at the back (you face east)
  CHECK(w.blip);
  CHECK(r.holding());                                             // your car held still ...
  r.tick(2.0); CHECK(w.driving.empty());                          // still counting down
  r.tick(4.5); CHECK(r.state() == Race::State::Racing); CHECK(w.driving.size() == 2);
  CHECK_FALSE(r.holding());                                       // ... until GO
  // the waypoint has no height: the AI drives to the road at the hill's height, not to sea level
  for (auto& [c, d] : w.dest) CHECK(d.z == doctest::Approx(118));
}

TEST_CASE("startingGrid: two wide, you at the back, in the middle or in front") {
  auto back = startingGrid(3, 3);  // 4 places: you in the last
  REQUIRE(back.size() == 3);
  CHECK(back[0].ahead == doctest::Approx(kGridRow));   // front row, ahead of you
  CHECK(back[0].left == doctest::Approx(-kGridSide));  // the right-hand place (you're on the left)
  CHECK(back[1].ahead == doctest::Approx(kGridRow));
  CHECK(back[1].left == doctest::Approx(0));           // straight ahead of you
  CHECK(back[2].ahead == doctest::Approx(0));          // beside you
  auto front = startingGrid(3, 0);
  for (auto& g : front) CHECK(g.ahead <= 0);           // nobody ahead
  auto middle = startingGrid(4, 2);
  int ahead = 0;
  for (auto& g : middle) ahead += g.ahead > 0;
  CHECK(ahead == 2);
}

TEST_CASE("the grid on a narrow street: a place beside you that isn't road goes to the other side or behind") {
  FakeWorld w; w.roadEverywhere = false;  // only 2 m either side of you is road
  Race r(w, {.opponents = 3});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  REQUIRE(r.racerCount() == 3);
  for (auto& [c, p] : w.cars) CHECK(std::fabs(p.y) < 2.f);  // all on the road, one behind the other ...
  std::vector<float> xs;
  for (auto& [c, p] : w.cars) xs.push_back(p.x);
  std::sort(xs.begin(), xs.end());
  CHECK(xs[0] > 1);                                          // ... ahead of you (you start at the back) ...
  for (size_t i = 1; i < xs.size(); i++) CHECK(xs[i] - xs[i - 1] >= kGridRow - 0.1f);  // ... with room between
}

TEST_CASE("mixed fields: a random pick from the group every race, nobody twice, a spare if a model won't spawn") {
  struct NoFuto : FakeWorld {  // one model missing from this game
    int spawnRacer(const std::string& m, Vec3 p, float h) override {
      return m == "growler" ? 0 : FakeWorld::spawnRacer(m, p, h);
    }
  };
  std::set<std::string> seen;
  const auto& sports = carGroups()[1].cars;
  for (int race = 0; race < 6; race++) {
    NoFuto w;
    Race r(w, {.opponents = 5, .seed = static_cast<unsigned>(race + 1)});  // mixed sports by default
    w.press(r, RaceWorld::kRace, 1);
    CHECK(w.shown("mixed sports"));
    w.press(r, RaceWorld::kEnter, 1.1);
    REQUIRE(r.racerCount() == 5);
    std::set<std::string> field;
    for (auto& [c, m] : w.models) {
      field.insert(m);
      seen.insert(m);
      CHECK(std::find(sports.begin(), sports.end(), m) != sports.end());
    }
    CHECK(field.size() == 5);  // nobody twice
  }
  CHECK(seen.size() > 10);     // different fields from race to race
  for (unsigned seed = 1; seed <= 8; seed++) {  // tuners, one of them won't spawn: still a full field every time
    NoFuto w;
    Race r(w, {.opponents = 7, .seed = seed});
    w.press(r, RaceWorld::kRace, 1);
    for (int i = 0; i < 2; i++) w.press(r, RaceWorld::kDown, 1.1 + i * 0.01);  // their car
    w.press(r, RaceWorld::kLeft, 1.2);  // mixed sports -> mixed tuners
    CHECK(w.shown("mixed tuners"));
    w.press(r, RaceWorld::kEnter, 1.3);
    CHECK(r.racerCount() == 7);
    const auto& tuners = carGroups()[0].cars;
    for (auto& [c, m] : w.models) {
      CHECK(m != "growler");
      CHECK(std::find(tuners.begin(), tuners.end(), m) != tuners.end());
    }
  }
}

TEST_CASE("no waypoint: the race doesn't start") {
  FakeWorld w; w.haveWp = false; Race r(w);
  w.keys = {RaceWorld::kRace}; r.tick(1);
  w.keys = {RaceWorld::kEnter}; r.tick(1.1);
  CHECK(r.state() == Race::State::Menu);
  CHECK(w.shown("waypoint"));
}

TEST_CASE("finishing: positions, results, then the AI drive off") {
  FakeWorld w; Race r(w, {.opponents = 2});
  w.keys = {RaceWorld::kRace}; r.tick(1);
  w.keys = {RaceWorld::kEnter}; r.tick(1.1);
  r.tick(4.2);  // GO
  auto it = w.cars.begin();
  int a = it->first, b = (++it)->first;
  w.cars[a] = {1000, 0, 30};  // AI a finishes first (the finish was snapped to the road at x 1003)
  r.tick(30);
  w.me = {500, 0, 30};
  r.tick(31);
  CHECK(w.shown("Position 2/3"));
  w.me = {1003, 5, 30};  // you finish second
  r.tick(40);
  w.gone.insert(b);      // b got wrecked: DNF
  r.tick(41);
  REQUIRE(r.state() == Race::State::Results);
  CHECK(w.shown("RESULTS"));
  CHECK(w.shown("2.  You"));
  CHECK(w.shown("DNF"));
  CHECK(w.inPanel("RESULTS"));  // drawn like the menus: a panel with a title bar and a row per car
  CHECK(w.inPanel("2.  You"));
  REQUIRE(w.saved.size() == 1);
  CHECK(w.saved[0].find("2. You 0:35.9") != std::string::npos);
  CHECK(w.saved[0].find("to the waypoint, 1.0 km") != std::string::npos);
  r.tick(60);  // results shown long enough
  CHECK(r.state() == Race::State::Idle);
  CHECK(w.released.size() == 2);
  CHECK_FALSE(w.blip);
}

TEST_CASE("F11 during a race cancels it and removes the opponents") {
  FakeWorld w; Race r(w, {.opponents = 2});
  w.keys = {RaceWorld::kRace}; r.tick(1);
  w.keys = {RaceWorld::kEnter}; r.tick(1.1);
  r.tick(4.2);
  w.keys = {RaceWorld::kRace}; r.tick(5);
  CHECK(r.state() == Race::State::Idle);
  CHECK(w.removed.size() == 2);
}

TEST_CASE("raceTime") {
  CHECK(raceTime(83.44) == "1:23.4");
  CHECK(raceTime(-1) == "DNF");
}
#include "keys.hpp"
TEST_CASE("key names from gta_link.ini") {
  CHECK(keyCode("F10") == 0x79);
  CHECK(keyCode(" f8 ") == 0x77);
  CHECK(keyCode("NUM5") == 0x65);
  CHECK(keyCode("pageup") == 0x21);
  CHECK(keyCode("K") == 'K');
  CHECK(keyCode("120") == 120);
  CHECK(keyCode("nonsense") == 0);
  CHECK(keyCode("F25") == 0);
}

TEST_CASE("record a route by driving it, then race it through its checkpoints") {
  FakeWorld w; Race r(w, {.opponents = 1, .recordSpacing = 150});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kLeft, 1.1);  // route: waypoint -> record a new route (wraps round)
  CHECK(w.shown("record a new route"));
  w.press(r, RaceWorld::kEnter, 1.2);
  REQUIRE(r.state() == Race::State::Recording);
  // drive east 400 m, then turn north 300 m
  double t = 2;
  for (float x = 0; x <= 400; x += 10) { w.me = {x, 0, 30}; r.tick(t += 0.1); }
  for (float y = 10; y <= 300; y += 10) { w.me = {400, y, 30}; r.tick(t += 0.1); }
  w.press(r, RaceWorld::kEnter, t += 0.1);
  CHECK(r.state() == Race::State::Idle);
  REQUIRE(w.stored.size() == 1);
  const Route& rt = w.stored[0];
  CHECK(rt.name.find("Route 1 (0.7 km)") == 0);
  CHECK(rt.pts.front().x == doctest::Approx(0));
  CHECK(rt.pts.back().y > 280);
  bool cornerKept = false;
  for (auto& p : rt.pts) if (p.x > 390 && p.y < 25) cornerKept = true;  // a checkpoint near the corner
  CHECK(cornerKept);

  // racing it from far away: told to drive to the start
  w.press(r, RaceWorld::kRace, t += 1);
  CHECK(w.shown("Route 1"));  // the new route is selected
  w.press(r, RaceWorld::kEnter, t += 0.1);
  CHECK(r.state() == Race::State::Idle);
  CHECK(w.shown("Drive to the start"));
  w.me = {5, 0, 30};
  w.press(r, RaceWorld::kRace, t += 1);
  w.press(r, RaceWorld::kEnter, t += 0.1);
  REQUIRE(r.state() == Race::State::Countdown);
  r.tick(t += 3.5);
  REQUIRE(r.state() == Race::State::Racing);
  int ai = w.cars.begin()->first;
  Vec3 firstCp = w.dest[ai];
  CHECK(firstCp.x == doctest::Approx(rt.pts[1].x));
  w.cars[ai] = rt.pts[1];  // AI reaches checkpoint 1: on to checkpoint 2
  r.tick(t += 0.1);
  CHECK(w.dest[ai].x == doctest::Approx(rt.pts[2].x));
  CHECK(w.dest[ai].y == doctest::Approx(rt.pts[2].y));
  // you skip checkpoint 1 and drive to the finish: not finished (checkpoints count)
  w.me = rt.pts.back();
  r.tick(t += 0.1);
  CHECK(w.shown("checkpoint 1/"));
}

TEST_CASE("a recorded route's race shows its own line on the map (not GTA's GPS), ahead of you, gone at the end") {
  FakeWorld w; Race r(w, {.opponents = 1});
  Route docks{"Docks (2.0 km)", {}};
  for (float x = 0; x <= 2000; x += 40) docks.pts.push_back({x, (x > 800 && x < 1200) ? 60.f : 0.f, 30});  // a dogleg
  w.stored = {docks};
  w.heading = 270;
  w.me = {0, 0, 30};
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);  // Route 1
  w.press(r, RaceWorld::kEnter, 1.1);
  REQUIRE(r.state() == Race::State::Countdown);
  double t = 1.1;
  r.tick(t += 3.5);
  REQUIRE(r.state() == Race::State::Racing);
  REQUIRE_FALSE(w.lines.empty());
  auto first = w.lines.back();
  REQUIRE(first.size() > 10);
  CHECK(first.front().x < 100);                          // from where you are
  bool dogleg = false;
  for (auto& p : first) dogleg = dogleg || p.y > 50;     // along the recorded route, its dogleg too
  CHECK(dogleg);
  for (float x = 0; x <= 700; x += 10) { w.me = {x, 0, 30}; r.tick(t += 0.1); }
  CHECK(w.lines.back().front().x > 400);                 // drawn again from further on
  for (float x = 700; x <= 2000; x += 10) { w.me = {x, (x > 800 && x < 1200) ? 60.f : 0.f, 30}; r.tick(t += 0.1); }
  CHECK(w.lines.back().empty());                         // finished: taken off the map
}

TEST_CASE("near the end of a recorded route its line never goes empty: GTA's shortest way would show (25 Dec)") {
  FakeWorld w; Race r(w, {.opponents = 1});
  Route docks{"Docks (2.0 km)", {}};
  for (float x = 0; x <= 1990; x += 39.8f) docks.pts.push_back({x, 0, 30});
  w.stored = {docks};
  w.heading = 270;
  w.me = {0, 0, 30};
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);
  w.press(r, RaceWorld::kEnter, 1.1);
  double t = 1.1;
  r.tick(t += 3.5);
  int empty = 0, frames = 0;
  for (float x = 0; x <= 1990; x += 5) {
    w.me = {x, 0, 30};
    r.tick(t += 0.1);
    if (r.state() != Race::State::Racing || w.lines.empty()) break;
    if (x < 1930) { frames++; empty += w.lines.back().empty(); }
  }
  CHECK(frames > 300);
  CHECK(empty == 0);
}

TEST_CASE("the route's map dots: every 20 m along the route, the same spots each time it's drawn again (round 25)") {
  // round 25: the dots showed during the countdown, then only the first stayed once you drove off - the whole row
  // was taken off and made again every few points. Now a dot sits at a fixed distance along the route, so drawing it
  // again further on keeps the ones still ahead (same spot) and only adds new ones at the far end.
  std::vector<Vec3> path;
  for (float x = 0; x <= 3000; x += 40) path.push_back({x, (x > 800 && x < 1200) ? 60.f : 0.f, 30});
  auto first = routeDots(path, 0, 20.f, 2000.f);
  REQUIRE(first.size() > 50);
  CHECK(first.front().x == doctest::Approx(0));
  for (size_t i = 1; i < first.size(); i++)  // 20 m apart along it (corners cut a little)
    CHECK(std::hypot(first[i].x - first[i - 1].x, first[i].y - first[i - 1].y) <= 20.01f);
  auto later = routeDots(path, 12, 20.f, 2000.f);  // you at the 12th point (480 m along)
  REQUIRE_FALSE(later.empty());
  CHECK(later.front().x == doctest::Approx(480));  // from where you are
  int same = 0;
  for (auto& d : later)
    for (auto& e : first)
      if (d.x == e.x && d.y == e.y && d.z == e.z) { same++; break; }
  CHECK(same > 50);  // the dots still ahead are the very same spots
  CHECK(later.back().x > first.back().x);  // and it reaches further on
  CHECK(routeDots({}, 0, 20.f, 2000.f).empty());
  CHECK(routeDots(path, 999, 20.f, 2000.f).size() <= 1);  // past the end: nothing ahead
}

TEST_CASE("a stuck opponent is told to drive on, then put back on the road") {
  FakeWorld w; Race r(w, {.opponents = 1});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  int ai = w.cars.begin()->first;
  w.speed[ai] = 0.3f;  // not moving
  double t = 10;
  for (int i = 0; i < 120; i++) r.tick(t += 0.1);  // 12 s stuck
  CHECK(w.moved.count(ai) == 1);
}

TEST_CASE("the pack: opponents far behind get more speed and power, close ones their own, far ahead slower") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});  // easy: the strongest pack
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  int ai = w.cars.begin()->first;
  w.speed[ai] = 30;
  w.me = {900, 0, 30};
  w.cars[ai] = {0, 0, 30};  // 900 m behind, in sight
  r.tick(10);
  CHECK(w.power[ai] > 0.7f * 1.05f);  // base (race_power x easy's 0.7) x the pack
  float behindTarget = w.cruise[ai];
  w.cars[ai] = {880, 0, 30};
  for (double t = 11; t < 30; t += 1.1) r.tick(t);  // close for a while (targets change gradually)
  CHECK(w.power[ai] == doctest::Approx(0.7f));      // close: its base power
  CHECK(w.cruise[ai] < behindTarget);
  w.me = {0, 0, 30};
  w.cars[ai] = {500, 0, 30};  // 500 m ahead of you: eases off
  float closeTarget = w.cruise[ai];
  for (double t = 31; t < 50; t += 1.1) r.tick(t);
  CHECK(w.cruise[ai] < closeTarget);
}

TEST_CASE("routes file round trip") {
  std::vector<Route> a{{"Route 1 (2.0 km)", {{1, 2, 3}, {4.5f, -6, 7}}}, {"Hill", {{0, 0, 0}, {10, 10, 100}, {20, 0, 50}}}};
  auto b = routesFromText(routesToText(a));
  REQUIRE(b.size() == 2);
  CHECK(b[0].name == "Route 1 (2.0 km)");
  CHECK(b[1].pts[1].z == doctest::Approx(100));
  CHECK(routesFromText("junk\n|1,2,3\nX|1,2,3\n").empty());  // no name, or fewer than 2 points
}

#include "settings.hpp"
TEST_CASE("settings menu: F6 opens, arrows change values at once and save them") {
  FakeWorld w;
  std::map<std::string, std::string> saved;
  SettingsMenu m(w, [&](const std::string& k, const std::string& v) { saved[k] = v; });
  float strength = 1.0f, spin = 1.0f;
  bool drift = true;
  m.heading("Hits");
  m.add({"Hit strength", "hit_strength", &strength, nullptr, 0, 2, 0.1f, 1});
  m.add({"Hit spin", "hit_spin", &spin, nullptr, 0, 2, 0.1f, 1});
  m.heading("Fun");
  m.add({"Drift score", "drift_score", nullptr, &drift});
  m.setOpenSections("Hits|Fun");
  w.press(m, RaceWorld::kSettings, 1);
  REQUIRE(m.isOpen());
  CHECK(w.phoneBlocked);
  w.press(m, RaceWorld::kDown, 1.05);  // from the "Hits" heading to hit strength
  w.press(m, RaceWorld::kRight, 1.1);
  CHECK(strength == doctest::Approx(1.1f));
  CHECK(saved["hit_strength"] == "1.1");
  w.press(m, RaceWorld::kDown, 1.2);
  for (int i = 0; i < 15; i++) w.press(m, RaceWorld::kLeft, 1.3 + i * 0.01);  // spin down to its minimum
  CHECK(spin == doctest::Approx(0));
  CHECK(saved["hit_spin"] == "0.0");
  w.press(m, RaceWorld::kDown, 1.5);   // the "Fun" heading
  w.press(m, RaceWorld::kDown, 1.55);  // drift score
  w.press(m, RaceWorld::kRight, 1.6);
  CHECK_FALSE(drift);
  CHECK(saved["drift_score"] == "0");
  w.press(m, RaceWorld::kSettings, 2);
  CHECK_FALSE(m.isOpen());
  CHECK(w.shown("SETTINGS"));
}

TEST_CASE("settings menu: a choice by name (Left/Right through them, saved as its number)") {
  FakeWorld w;
  std::map<std::string, std::string> saved;
  SettingsMenu m(w, [&](const std::string& k, const std::string& v) { saved[k] = v; });
  static const std::vector<std::string> kNames{"off", "normal", "strong"};
  float view = 1;
  m.heading("Quick");
  SettingsMenu::Entry e{"First-person speed view", "fp_view", &view, nullptr, 0, 2, 1, 0};
  e.names = &kNames;
  m.add(e);
  m.setOpenSections("Quick");
  CHECK(SettingsMenu::format(e) == "normal");
  w.press(m, RaceWorld::kSettings, 1);
  w.press(m, RaceWorld::kDown, 1.05);
  w.press(m, RaceWorld::kRight, 1.1);
  CHECK(view == doctest::Approx(2));
  CHECK(saved["fp_view"] == "2");
  CHECK(SettingsMenu::format(e) == "strong");
  w.press(m, RaceWorld::kRight, 1.2);  // the last one: stays
  CHECK(view == doctest::Approx(2));
  view = 9;                            // anything else: the nearest
  CHECK(SettingsMenu::format(e) == "strong");
}

TEST_CASE("settings menu: sections start closed, Enter opens one, the open ones are remembered") {
  FakeWorld w;
  std::map<std::string, std::string> saved;
  auto save = [&](const std::string& k, const std::string& v) { saved[k] = v; };
  float strength = 1.0f;
  bool drift = true;
  auto fill = [&](SettingsMenu& m) {
    m.heading("Hits");
    m.add({"Hit strength", "hit_strength", &strength, nullptr, 0, 2, 0.1f, 1});
    m.heading("Fun");
    m.add({"Drift score", "drift_score", nullptr, &drift});
  };
  SettingsMenu m(w, save);
  fill(m);
  w.press(m, RaceWorld::kSettings, 1);
  w.press(m, RaceWorld::kDown, 1.1);   // closed: straight to the "Fun" heading ...
  w.press(m, RaceWorld::kRight, 1.2);  // ... which Right opens (nothing else changes)
  CHECK(saved["menu_open"] == "Fun");
  CHECK(drift);
  w.press(m, RaceWorld::kUp, 1.3);     // the "Hits" heading
  w.press(m, RaceWorld::kEnter, 1.4);  // Enter opens it too
  CHECK(saved["menu_open"] == "Hits|Fun");
  w.press(m, RaceWorld::kDown, 1.5);   // its row is there now
  w.press(m, RaceWorld::kRight, 1.6);
  CHECK(strength == doctest::Approx(1.1f));
  w.press(m, RaceWorld::kUp, 1.7);
  w.press(m, RaceWorld::kEnter, 1.8);  // closed again
  CHECK(saved["menu_open"] == "Fun");
  SettingsMenu again(w, save);         // next time: Fun open as you left it
  fill(again);
  again.setOpenSections(saved["menu_open"]);
  w.press(again, RaceWorld::kSettings, 2);
  w.press(again, RaceWorld::kDown, 2.1);  // Hits heading -> Fun heading
  w.press(again, RaceWorld::kDown, 2.2);  // -> drift score
  w.press(again, RaceWorld::kRight, 2.3);
  CHECK_FALSE(drift);
  SettingsMenu old(w, save);           // an older settings.ini without menu_open: all closed, nothing breaks
  fill(old);
  old.setOpenSections("");
  w.press(old, RaceWorld::kSettings, 3);
  w.press(old, RaceWorld::kRight, 3.1);  // opens Hits
  CHECK(saved["menu_open"] == "Hits");
}

TEST_CASE("settings menu: a section title with a comma in it is remembered too") {
  FakeWorld w;
  std::map<std::string, std::string> saved;
  auto save = [&](const std::string& k, const std::string& v) { saved[k] = v; };
  float x = 1;
  SettingsMenu m(w, save);
  m.heading("GUI (telemetry, drift bar)");
  m.add({"X", "x", &x, nullptr, 0, 2, 0.1f, 1});
  w.press(m, RaceWorld::kSettings, 1);
  w.press(m, RaceWorld::kEnter, 1.1);  // open it
  SettingsMenu again(w, save);
  again.heading("GUI (telemetry, drift bar)");
  again.add({"X", "x", &x, nullptr, 0, 2, 0.1f, 1});
  again.setOpenSections(saved["menu_open"]);
  w.press(again, RaceWorld::kSettings, 2);
  w.press(again, RaceWorld::kDown, 2.1);   // its row is shown: the section came back open
  w.press(again, RaceWorld::kRight, 2.2);
  CHECK(x == doctest::Approx(1.1f));
}

TEST_CASE("car choices: the race groups' cars once each") {
  auto c = carChoices();
  CHECK(c.front() == "futo");  // tuners first
  CHECK(std::find(c.begin(), c.end(), "zr350") != c.end());
  CHECK(std::find(c.begin(), c.end(), "adder") != c.end());
  std::set<std::string> once(c.begin(), c.end());
  CHECK(once.size() == c.size());
}

TEST_CASE("settings menu: a choice line - Left/Right step through the list, Enter types a name") {
  FakeWorld w;
  std::map<std::string, std::string> saved;
  SettingsMenu m(w, [&](const std::string& k, const std::string& v) { saved[k] = v; });
  std::string model = "zr350";
  std::vector<std::string> list = {"futo", "zr350", "elegy"};
  SettingsMenu::Entry car;
  car.label = "Your GTA car";
  car.key = "model";
  car.text = &model;
  car.choices = &list;
  m.add(car);                 // the first line, above every section
  float x = 1;
  m.heading("Hits");
  m.add({"X", "x", &x, nullptr, 0, 2, 0.1f, 1});
  w.press(m, RaceWorld::kSettings, 1);
  w.press(m, RaceWorld::kRight, 1.1);
  CHECK(model == "elegy");
  CHECK(saved["model"] == "elegy");
  w.press(m, RaceWorld::kRight, 1.2);  // round to the start
  CHECK(model == "futo");
  model = "sultan";                    // not in the list (typed earlier, or from gta_link.ini)
  w.press(m, RaceWorld::kLeft, 1.3);
  CHECK(model == "elegy");             // from the list's end
  w.hasKeyboard = true; w.kbStatus = 0;
  w.press(m, RaceWorld::kEnter, 1.4);  // type a name
  CHECK(w.kbStart == "elegy");
  w.texts.clear();
  w.press(m, RaceWorld::kDown, 1.5);   // keys go to the keyboard while typing ...
  CHECK(w.shown("GTA model name"));   // a hint above GTA's keyboard
  w.press(m, RaceWorld::kSettings, 1.52);  // ... F6 too: the menu stays with the keyboard
  CHECK(m.isOpen());
  w.keys.clear();
  w.kbStatus = 1; w.kbText = "  Elegy2 ";
  m.tick(1.6, true);
  CHECK(model == "elegy2");
  CHECK(saved["model"] == "elegy2");
  CHECK(m.selectedKey() == "model");   // still on the car line
  w.kbStatus = 0; w.kbStart = "";
  w.press(m, RaceWorld::kEnter, 1.7);
  CHECK(w.kbStart == "elegy2");        // the keyboard again
  w.kbStatus = 1; w.kbText = "bad name!";
  m.tick(1.8, true);
  CHECK(model == "elegy2");            // not a model name: kept
  w.hasKeyboard = false; w.kbStart = "";
  w.press(m, RaceWorld::kEnter, 1.9);  // no keyboard: nothing happens
  CHECK(model == "elegy2");
  CHECK(m.selectedKey() == "model");
}

TEST_CASE("settings menu doesn't open while another menu is open") {
  FakeWorld w;
  SettingsMenu m(w, [](const std::string&, const std::string&) {});
  float x = 0;
  m.add({"X", "x", &x});
  w.keys = {RaceWorld::kSettings};
  m.tick(1, false);
  CHECK_FALSE(m.isOpen());
}

// a circuit: start (0,0) -> 400 east -> 400,300 -> back near the start
static Route circuit() { return {"Circuit 1 (1.4 km)", {{0, 0, 30}, {400, 0, 30}, {400, 300, 30}, {0, 300, 30}, {10, 5, 30}}}; }

TEST_CASE("time trial (0 opponents) on a route: best time saved, deltas at checkpoints next time") {
  FakeWorld w;
  w.stored = {{"Route 1 (0.7 km)", {{0, 0, 30}, {400, 0, 30}, {400, 300, 30}}}};
  auto race = [&](Race& r, double t0, double cp1, double fin) {
    w.me = {0, 0, 30};
    w.press(r, RaceWorld::kRace, t0);
    w.press(r, RaceWorld::kRight, t0 + 0.05);  // route: waypoint -> Route 1
    w.press(r, RaceWorld::kDown, t0 + 0.1);
    w.press(r, RaceWorld::kLeft, t0 + 0.15);   // opponents 1 -> 0
    CHECK(w.shown("time trial"));
    w.press(r, RaceWorld::kEnter, t0 + 0.2);
    REQUIRE(r.state() == Race::State::Countdown);
    CHECK(r.racerCount() == 0);
    r.tick(t0 + 3.3);  // GO at t0 + 3.2
    w.me = {400, 0, 30}; r.tick(t0 + 3.2 + cp1);
    w.me = {400, 300, 30}; r.tick(t0 + 3.2 + fin);
    REQUIRE(r.state() == Race::State::Results);
    w.press(r, RaceWorld::kRace, t0 + 3.2 + fin + 1);  // close results
  };
  Race r(w, {.opponents = 1});
  race(r, 1, 20, 40);
  CHECK(w.shown("NEW RECORD"));
  CHECK(w.recordsText.find("Route 1 (0.7 km)|40.00|20.00;40.00|") == 0);
  w.texts.clear();
  Race r2(w, {.opponents = 1});  // a new session: records come from the file
  race(r2, 100, 18.5, 41);
  CHECK(w.shown("-1.50 vs best"));
  CHECK_FALSE(w.shown("NEW RECORD"));
  CHECK(w.recordsText.find("|40.00|") != std::string::npos);  // the slower run didn't replace it
}

TEST_CASE("best times are kept per AC car; renaming the route keeps them with their car") {
  FakeWorld w;
  w.stored = {{"Route 1 (0.7 km)", {{0, 0, 30}, {400, 0, 30}, {400, 300, 30}}}};
  auto race = [&](Race& r, double t0, double fin) {
    w.me = {0, 0, 30};
    w.press(r, RaceWorld::kRace, t0);
    w.press(r, RaceWorld::kRight, t0 + 0.05);
    w.press(r, RaceWorld::kDown, t0 + 0.1);
    w.press(r, RaceWorld::kLeft, t0 + 0.15);   // a time trial
    w.press(r, RaceWorld::kEnter, t0 + 0.2);
    r.tick(t0 + 3.3);
    w.me = {400, 0, 30}; r.tick(t0 + 3.2 + fin / 2);
    w.me = {400, 300, 30}; r.tick(t0 + 3.2 + fin);
    REQUIRE(r.state() == Race::State::Results);
    w.press(r, RaceWorld::kRace, t0 + 3.2 + fin + 1);
  };
  Race r(w, {.opponents = 1});
  r.setCar("ks_bmw_m1");
  race(r, 1, 40);
  CHECK(w.recordsText.find("Route 1 (0.7 km) @ ks_bmw_m1|40.00|") != std::string::npos);
  w.texts.clear();
  Race r2(w, {.opponents = 1});
  r2.setCar("audi_sport_quattro_s1_e2");  // another car: its own best, the M1's untouched
  race(r2, 100, 45);
  CHECK(w.shown("NEW RECORD"));
  CHECK(w.recordsText.find("Route 1 (0.7 km) @ audi_sport_quattro_s1_e2|45.00|") != std::string::npos);
  CHECK(w.recordsText.find("Route 1 (0.7 km) @ ks_bmw_m1|40.00|") != std::string::npos);
  w.hasKeyboard = true;
  Race r3(w, {.opponents = 1});
  w.press(r3, RaceWorld::kRace, 200);
  w.press(r3, RaceWorld::kRight, 200.05);
  w.press(r3, RaceWorld::kUp, 200.1);
  w.press(r3, RaceWorld::kUp, 200.15);  // Rename this route
  w.kbText = "Hill run";
  w.press(r3, RaceWorld::kEnter, 200.2);
  r3.tick(200.3);
  CHECK(w.recordsText.find("Hill run @ ks_bmw_m1|40.00|") != std::string::npos);
  CHECK(w.recordsText.find("Hill run @ audi_sport_quattro_s1_e2|45.00|") != std::string::npos);
}

TEST_CASE("circuits: laps in the menu, the course repeats, lap times and best lap") {
  FakeWorld w;
  w.stored = {circuit()};
  Race r(w, {.opponents = 0, .laps = 2});
  w.me = {0, 0, 30};
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);  // Circuit 1
  CHECK(w.shown("Laps"));
  CHECK(w.shown("circuit"));
  w.press(r, RaceWorld::kEnter, 1.1);
  REQUIRE(r.state() == Race::State::Countdown);
  r.tick(4.2);  // GO at 4.1
  double t = 4.2;
  Route c = circuit();
  for (int lap = 0; lap < 2; lap++)
    for (size_t i = 1; i < c.pts.size(); i++) { w.me = c.pts[i]; r.tick(t += (lap == 0 ? 10 : 8)); }
  REQUIRE(r.state() == Race::State::Results);
  CHECK(w.shown("Lap 0:40.1"));
  CHECK(w.shown("Lap 0:32.0"));
  CHECK(w.recordsText.find("Circuit 1 (1.4 km) x2|72.") == 0);
  CHECK(w.recordsText.find("|32.00\n") != std::string::npos);  // best lap
}

TEST_CASE("difficulty: four levels, each with more skill, speed, power and catch-up than the one before") {
  RaceOptions o;
  for (int d = 1; d < kDifficulties; d++) {
    Driving lower = drivingFor(d - 1, o), higher = drivingFor(d, o);
    CHECK(lower.ability < higher.ability);
    CHECK(lower.speed < higher.speed);
    CHECK(lower.power < higher.power);
    CHECK(lower.catchUp < higher.catchUp);
    CHECK(lower.aggressiveness < higher.aggressiveness);
  }
  CHECK((drivingFor(0, o).style & 512) == 0);  // easy: no overtaking on the wrong side
  // round 26: medium slowed down whenever traffic was near (GTA's drivers with little aggressiveness keep well back)
  CHECK(drivingFor(1, o).aggressiveness >= 0.45f);
  FakeWorld w; Race r(w, {.opponents = 2, .difficulty = 0});
  w.press(r, RaceWorld::kRace, 1);
  CHECK(w.shown("easy"));
  w.press(r, RaceWorld::kEnter, 1.1);
  for (auto& [c, a] : w.ability) CHECK(a == doctest::Approx(0.35f));
  w.keys = {RaceWorld::kRace}; r.tick(1.2);  // cancel
  w.press(r, RaceWorld::kRace, 1.3);
  for (int i = 0; i < 3; i++) w.press(r, RaceWorld::kDown, 1.4 + i * 0.01);  // their driving
  w.press(r, RaceWorld::kLeft, 1.5);       // easy -> chaotic (wraps round)
  w.texts.clear(); r.tick(1.6);
  CHECK(w.shown("chaotic"));
}

static FakeWorld twoRoutes() {
  FakeWorld w;
  w.stored = {{"Route 1 (0.7 km)", {{0, 0, 30}, {400, 0, 30}, {400, 300, 30}}},
              {"Circuit 2 (1.2 km)", {{0, 0, 30}, {400, 0, 30}, {400, 400, 30}, {20, 10, 30}}}};
  w.recordsText = "Route 1 (0.7 km)|61.50|10.00|-1.00\nCircuit 2 (1.2 km) x3|200.00||64.20\n";
  return w;
}

TEST_CASE("route manager: rename a saved route with GTA's keyboard; its best times go with it") {
  FakeWorld w = twoRoutes();
  w.hasKeyboard = true;
  Race r(w);
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);  // Route 1
  w.press(r, RaceWorld::kUp, 1.1);      // up from the top: the last row (Delete) ...
  w.press(r, RaceWorld::kUp, 1.15);     // ... and Rename above it
  CHECK(w.shown("Rename this route"));
  CHECK(w.shown("type a new name"));
  w.kbStatus = 0;  // typing
  w.press(r, RaceWorld::kEnter, 1.2);
  REQUIRE(r.state() == Race::State::Naming);
  CHECK(w.kbStart == "Route 1 (0.7 km)");
  r.tick(1.3);
  CHECK(r.state() == Race::State::Naming);
  w.kbStatus = 1;
  w.kbText = "  Vinewood|sprint  ";
  r.tick(1.4);
  CHECK(r.state() == Race::State::Menu);
  CHECK(w.stored[0].name == "Vinewood-sprint");
  CHECK(w.recordsText.find("Vinewood-sprint|61.50") != std::string::npos);
  CHECK(w.recordsText.find("Circuit 2 (1.2 km) x3|200") != std::string::npos);  // the other one untouched
  // a name another route has already: not taken
  w.press(r, RaceWorld::kEnter, 1.5);
  w.kbText = "Circuit 2 (1.2 km)";
  r.tick(1.6);
  CHECK(w.stored[0].name == "Vinewood-sprint");
}

TEST_CASE("route manager: delete a saved route with Enter twice in a row; its best times go too") {
  FakeWorld w = twoRoutes();
  Race r(w);
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);
  w.press(r, RaceWorld::kRight, 1.06);  // Circuit 2
  w.press(r, RaceWorld::kUp, 1.1);      // Delete, the last row
  w.press(r, RaceWorld::kEnter, 1.2);
  r.tick(1.22);
  CHECK(w.stored.size() == 2);          // not yet ...
  CHECK(w.shown("Enter again"));
  w.press(r, RaceWorld::kDown, 1.25);   // ... and moving away asks again
  w.press(r, RaceWorld::kUp, 1.3);
  w.press(r, RaceWorld::kEnter, 1.35);
  CHECK(w.stored.size() == 2);
  w.press(r, RaceWorld::kEnter, 1.4);
  REQUIRE(w.stored.size() == 1);
  CHECK(w.stored[0].name == "Route 1 (0.7 km)");
  CHECK(w.recordsText.find("Circuit 2") == std::string::npos);
  CHECK(w.recordsText.find("Route 1 (0.7 km)|61.50") != std::string::npos);
  CHECK(r.state() == Race::State::Menu);
  w.texts.clear();
  r.tick(1.5);
  CHECK(w.shown("Deleted Circuit 2"));
  CHECK(w.shown("Route 1 (0.7 km)"));  // the one before it is chosen now
}

TEST_CASE("a newly recorded route is named straight away with GTA's keyboard (Esc keeps the numbered name)") {
  for (int status : {1, 2}) {
    FakeWorld w;
    w.hasKeyboard = true;
    w.kbStatus = status;
    w.kbText = "Docks run";
    Race r(w, {.recordSpacing = 150});
    w.press(r, RaceWorld::kRace, 1);
    w.press(r, RaceWorld::kLeft, 1.1);  // record a new route
    w.press(r, RaceWorld::kEnter, 1.2);
    double t = 2;
    for (float x = 0; x <= 400; x += 10) { w.me = {x, 0, 30}; r.tick(t += 0.1); }
    w.press(r, RaceWorld::kEnter, t += 0.1);
    REQUIRE(r.state() == Race::State::Naming);
    r.tick(t += 0.1);
    CHECK(r.state() == Race::State::Idle);
    REQUIRE(w.stored.size() == 1);
    CHECK(w.stored[0].name == (status == 1 ? "Docks run" : "Route 1 (0.4 km)"));
  }
}

TEST_CASE("cleanRouteName") {
  CHECK(cleanRouteName("  a|b;c\n ") == "a-b-c");
  CHECK(cleanRouteName("   ").empty());
  CHECK(cleanRouteName(std::string(60, 'x')).size() == 40);
}

TEST_CASE("records file round trip") {
  std::vector<Record> a{{"Route 1", 61.5, {10, 30.25, 61.5}, -1}, {"Circuit 2 x3", 200, {}, 64.2}};
  auto b = recordsFromText(recordsToText(a));
  REQUIRE(b.size() == 2);
  CHECK(b[0].splits.size() == 3);
  CHECK(b[0].splits[1] == doctest::Approx(30.25));
  CHECK(b[1].bestLap == doctest::Approx(64.2));
}

TEST_CASE("opponents start at race_power x difficulty; off-road checkpoints are driven to straight across") {
  FakeWorld w;
  Race r(w, {.opponents = 1, .difficulty = 0});  // easy
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  int ai = w.cars.begin()->first;
  CHECK(w.power[ai] == doctest::Approx(1.0f * 0.7f));

  struct Airport : FakeWorld {  // no road anywhere near the checkpoints
    int lastStyle = 0;
    bool roadNode(Vec3 n, Vec3& o, float& h) override { o = {n.x + 200, n.y, n.z}; h = 0; return true; }
    void driveRacer(int c, Vec3 d, float s, int style) override { FakeWorld::driveRacer(c, d, s, style); lastStyle = style; }
  } a;
  Race q(a, {.opponents = 1});
  a.press(q, RaceWorld::kRace, 1);
  a.press(q, RaceWorld::kEnter, 1.1);
  q.tick(4.2);
  CHECK((a.lastStyle & kIgnoreRoads) != 0);
}

TEST_CASE("checkpoint times show on the first run of a route too") {
  FakeWorld w;
  w.stored = {{"Route 1 (0.7 km)", {{0, 0, 30}, {400, 0, 30}, {400, 300, 30}}}};
  Race r(w, {.opponents = 0});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  w.me = {400, 0, 30};
  r.tick(20);
  CHECK(w.shown("checkpoint 1   0:15.9"));
}

TEST_CASE("waypoint race: opponents follow the GPS line point by point, not their own way") {
  FakeWorld w;
  // the GPS goes north first, then east to the waypoint (1000, 0): not the straight line
  for (float y = 40; y <= 400; y += 40) w.gps.push_back({0, y, 30});
  for (float x = 40; x <= 1000; x += 40) w.gps.push_back({x, 400, 30});
  for (float y = 360; y >= 0; y -= 40) w.gps.push_back({1000, y, 30});
  Race r(w, {.opponents = 1});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  int ai = w.cars.begin()->first;
  CHECK(w.dest[ai].x == doctest::Approx(0));
  CHECK(w.dest[ai].y == doctest::Approx(40));
  w.cars[ai] = {0, 40, 30};
  r.tick(4.3);
  CHECK(w.dest[ai].y == doctest::Approx(80));  // the next GPS point
  w.cars[ai] = {0, 95, 30};                      // went a bit wide past 80: already closer to 120
  r.tick(4.4);
  CHECK(w.dest[ai].y == doctest::Approx(120));
}

TEST_CASE("a route recorded every 40 m: your checkpoints about every 150 m, the opponents every point") {
  FakeWorld w;
  Route rt{"Route 1 (1.2 km)", {{0, 0, 30}}};
  for (float x = 40; x <= 1200; x += 40) rt.pts.push_back({x, 0, 30});
  w.stored = {rt};
  auto cps = checkpointsOf(rt.pts[0], std::vector<Vec3>(rt.pts.begin() + 1, rt.pts.end()), 150);
  CHECK(cps.size() == 8);  // 160, 320, ... 1120 and the finish at 1200
  CHECK(cps.front().x == doctest::Approx(160));
  CHECK(cps.back().x == doctest::Approx(1200));
  Race r(w, {.opponents = 1});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  int ai = w.cars.begin()->first;
  CHECK(w.dest[ai].x == doctest::Approx(40));  // opponents: the first recorded point
  CHECK(w.blipAt.x == doctest::Approx(160));   // you: the first checkpoint
}

TEST_CASE("a route's start far away: you're taken there, and the race starts once the link has caught up") {
  FakeWorld w;
  w.stored = {{"Route 1 (0.7 km)", {{0, 0, 30}, {400, 0, 30}, {400, 300, 30}}}};
  w.me = {5000, 5000, 30};
  w.canTeleport = true;
  w.settledNow = false;  // the AC car is still being moved
  Race r(w);
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);  // route: waypoint -> Route 1
  w.press(r, RaceWorld::kEnter, 1.1);
  REQUIRE(r.state() == Race::State::Arriving);
  CHECK(w.me.x == doctest::Approx(0));
  CHECK(w.teleHeading == doctest::Approx(270));  // facing along the route (east)
  r.tick(5);
  CHECK(r.state() == Race::State::Arriving);     // still waiting for the AC car
  w.settledNow = true;
  r.tick(5.1);
  CHECK(r.state() == Race::State::Countdown);
}

TEST_CASE("a route's start close by: taken there anyway, onto the start facing along it (round 22)") {
  FakeWorld w;
  w.stored = {{"Route 1 (0.7 km)", {{0, 0, 30}, {400, 0, 30}, {400, 300, 30}}}};
  w.me = {25, 15, 30};  // near it, but not on it
  w.canTeleport = true;
  Race r(w);
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);
  w.press(r, RaceWorld::kEnter, 1.1);
  REQUIRE(r.state() == Race::State::Arriving);
  CHECK(w.me.x == doctest::Approx(0));
  CHECK(w.teleHeading == doctest::Approx(270));
  r.tick(5);
  CHECK(r.state() == Race::State::Countdown);
}

TEST_CASE("zone editor: takes you to the drift track's start first (round 22)") {
  FakeWorld w;
  Route d{"Docks drift", {}};
  for (float x = 0; x <= 1000; x += 100) d.pts.push_back({x, 0, 30});
  d.drift = true;
  d.zones = {{3, 5}};
  w.stored = {d};
  w.me = {600, 400, 30};
  w.canTeleport = true;
  Race r(w);
  double t = 1;
  w.press(r, RaceWorld::kRace, t);
  w.press(r, RaceWorld::kRight, t += 0.05);
  w.press(r, RaceWorld::kDown, t += 0.05);   // Edit its zones
  w.press(r, RaceWorld::kEnter, t += 0.05);
  REQUIRE(r.state() == Race::State::Arriving);
  CHECK(w.me.x == doctest::Approx(0));
  r.tick(t += 4);
  CHECK(r.state() == Race::State::EditingZones);
}

TEST_CASE("zone editor: couldn't get you to the start - the next race is a race, not the editor") {
  FakeWorld w;
  Route d{"Docks drift", {}};
  for (float x = 0; x <= 1000; x += 100) d.pts.push_back({x, 0, 30});
  d.drift = true;
  d.zones = {{3, 5}};
  w.stored = {d};
  w.me = {600, 400, 30};
  w.canTeleport = true;
  w.settledNow = false;  // AC is paused: the car never gets there
  Race r(w);
  double t = 1;
  w.press(r, RaceWorld::kRace, t);
  w.press(r, RaceWorld::kRight, t += 0.05);
  w.press(r, RaceWorld::kDown, t += 0.05);   // Edit its zones
  w.press(r, RaceWorld::kEnter, t += 0.05);
  REQUIRE(r.state() == Race::State::Arriving);
  r.tick(t += 21);
  REQUIRE(r.state() == Race::State::Idle);   // gave up
  w.settledNow = true;
  w.press(r, RaceWorld::kRace, t += 1);
  w.press(r, RaceWorld::kEnter, t += 0.05);  // the first row: start it
  REQUIRE(r.state() == Race::State::Arriving);
  r.tick(t += 4);
  CHECK(r.state() == Race::State::Countdown);
}

TEST_CASE("a new route never gets the number of one you kept (their best times would mix)") {
  FakeWorld w;
  w.stored = {{"Route 2 (0.7 km)", {{0, 900, 30}, {400, 900, 30}, {400, 1200, 30}}}};  // Route 1 was deleted
  Race r(w, {.opponents = 1, .recordSpacing = 150});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kLeft, 1.1);  // record a new route
  w.press(r, RaceWorld::kEnter, 1.2);
  REQUIRE(r.state() == Race::State::Recording);
  double t = 2;
  for (float x = 0; x <= 400; x += 10) { w.me = {x, 0, 30}; r.tick(t += 0.1); }
  for (float y = 10; y <= 300; y += 10) { w.me = {400, y, 30}; r.tick(t += 0.1); }
  w.press(r, RaceWorld::kEnter, t += 0.1);
  REQUIRE(w.stored.size() == 2);
  CHECK(w.stored[1].name == "Route 3 (0.7 km)");
}

TEST_CASE("a route's start far away and no teleport: asked to drive there, as before") {
  FakeWorld w;
  w.stored = {{"Route 1 (0.7 km)", {{0, 0, 30}, {400, 0, 30}, {400, 300, 30}}}};
  w.me = {5000, 5000, 30};
  Race r(w);
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);
  w.press(r, RaceWorld::kEnter, 1.1);
  CHECK(r.state() == Race::State::Idle);
  CHECK(w.shown("Drive to the start"));
}

TEST_CASE("an opponent stuck far behind and out of sight is put back in the race; a slow one isn't") {
  for (float itsSpeed : {30.f, 2.f}) {
    FakeWorld w; Race r(w, {.opponents = 1});
    w.wp = {3000, 0, 0};
    for (float x = 40; x <= 3000; x += 40) w.gps.push_back({x, 0, 30});  // the GPS line, every 40 m
    w.press(r, RaceWorld::kRace, 1);
    w.press(r, RaceWorld::kEnter, 1.1);
    r.tick(4.2);
    int ai = w.cars.begin()->first;
    w.speed[ai] = itsSpeed;
    w.cars[ai] = {100, 0, 30};
    double t = 4.2;
    for (float x = 0; x <= 2000; x += 40) { w.me = {x, 0, 30}; r.tick(t += 0.1); }  // you drive away fast
    bool rejoined = false;
    for (int i = 0; i < 150 && !rejoined; i++) {
      r.tick(t += 0.1);
      if (w.cars[ai].x > 1800) rejoined = true;
    }
    CHECK(rejoined == (itsSpeed < 5));  // a slow car is the director's job, a stuck one is put back
    if (rejoined) CHECK(w.cars[ai].x < w.me.x - 90);  // never right next to you
  }
}

TEST_CASE("opponents just behind you already get a little extra power") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 3});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  int ai = w.cars.begin()->first;
  w.speed[ai] = 30;
  w.me = {400, 0, 30};
  w.cars[ai] = {320, 0, 30};  // 80 m behind
  r.tick(10);
  CHECK(w.power[ai] > 1.0f);
  CHECK(w.power[ai] < 1.4f);  // some: the pull from behind grows to its full from 180 m back
}

#include "pursuit.hpp"
// you drive east along y = 0 at 20 m/s (one tick = 0.1 s = 2 m)
static void driveEast(FakeWorld& w, Pursuit& p, double& t, int ticks) {
  for (int i = 0; i < ticks; i++) { w.me.x += 2; t += 0.1; p.tick(t, w.stars); }
}
// ... with the police keeping up 40 m behind you (none left behind, so none brought up)
static void driveEastFollowed(FakeWorld& w, Pursuit& p, double& t, int ticks) {
  for (int i = 0; i < ticks; i++) {
    w.me.x += 2;
    for (auto& [c, pos] : w.cars) pos = {w.me.x - 40, 0, 30};
    t += 0.1;
    p.tick(t, w.stars);
  }
  w.moved.clear();
}

TEST_CASE("pursuit: 3 stars sends 2 police cars from behind you, on your road, and keeps GTA's own away") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270;  // facing east
  w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 200);  // 400 m, the police keeping up
  REQUIRE(w.cops.size() == 2);
  for (const Vec3& c : w.cops) CHECK(c.x < w.me.x - 100);  // behind you, out of sight
  CHECK(std::fabs(w.cops[1].y) < 1.f);                       // the second one on your trail
  CHECK_FALSE(w.gtaCars);
  CHECK_FALSE(w.gtaAir);  // helicopters and roadblocks only at 4 stars
  w.stars = 4;
  driveEastFollowed(w, p, t, 40);
  CHECK(w.cops.size() == 3);
  CHECK(w.gtaAir);
  w.stars = 0;  // F10 off
  p.tick(t += 0.1, w.stars);
  CHECK_FALSE(p.active());
  CHECK(w.gtaCars);
  CHECK(w.released.size() == 3);
}

TEST_CASE("pursuit: police cars far behind get more power") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEast(w, p, t, 30);
  REQUIRE(!w.cops.empty());
  int car = w.cars.begin()->first;
  w.cars[car] = {w.me.x - 30, 0, 30};   // right behind you
  driveEast(w, p, t, 15);
  w.cars[car] = {w.me.x - 30, 0, 30};
  p.tick(t += 1.1, w.stars);
  float close = w.power[car];
  w.cars[car] = {w.me.x - 240, 0, 30};  // far behind
  p.tick(t += 1.1, w.stars);
  CHECK(w.power[car] > close + 0.5f);
}

TEST_CASE("pursuit: out of sight for 2 s - searching, nobody brought up; seen again - pursuit") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 160);  // past the first 15 s (they know where you are then)
  REQUIRE(p.phase() == Pursuit::kPursuit);
  w.canSee = false;  // round a corner, behind buildings
  for (int i = 0; i < 25; i++) { t += 0.1; p.tick(t, w.stars); }
  CHECK(p.phase() == Pursuit::kSearch);
  CHECK(w.searchShown);
  CHECK(w.shown("SEARCHING"));
  int car = w.cars.begin()->first;
  w.cars[car] = {w.me.x - 400, 0, 30};  // far behind: not brought up while they search
  for (int i = 0; i < 50; i++) { t += 0.1; p.tick(t, w.stars); }
  CHECK(w.moved.count(car) == 0);
  w.canSee = true;
  w.cars[car] = {w.me.x - 40, 0, 30};
  for (int i = 0; i < 12; i++) { t += 0.1; p.tick(t, w.stars); }
  CHECK(p.phase() == Pursuit::kPursuit);
  CHECK_FALSE(w.searchShown);
}

TEST_CASE("pursuit: unseen and outside the circle for 10 s at 3 stars - escaped") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 160);  // past the first 15 s
  w.canSee = false;
  for (int i = 0; i < 25; i++) { t += 0.1; p.tick(t, w.stars); }  // searching where they last saw you
  REQUIRE(p.phase() == Pursuit::kSearch);
  w.me.x += 300;  // away from that spot
  for (int i = 0; i < 80; i++) { t += 0.1; p.tick(t, w.stars); }  // 8 s
  CHECK(w.stars == 3);
  CHECK(w.shown("SEARCHING"));
  for (int i = 0; i < 30; i++) { t += 0.1; p.tick(t, w.stars); }  // 11 s
  CHECK(w.stars == 0);
  CHECK(w.shown("You lost them"));
}

TEST_CASE("pursuit: staying inside the search circle doesn't get you away") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 100);
  w.canSee = false;
  for (int i = 0; i < 300; i++) { t += 0.1; p.tick(t, w.stars); }  // 30 s hiding right where they saw you
  CHECK(w.stars == 3);
}

TEST_CASE("pursuit: heat - a star more after 90 s in pursuit, up to 5") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 950);  // 95 s seen all the time
  CHECK(w.stars == 4);
  CHECK(p.stars() == 4);
  driveEastFollowed(w, p, t, 900);
  CHECK(w.stars == 5);
  driveEastFollowed(w, p, t, 900);
  CHECK(w.stars == 5);
  FakeWorld w2; Pursuit q(w2, {.heat = false});
  w2.heading = 270; w2.stars = 3;
  t = 0;
  driveEastFollowed(w2, q, t, 950);
  CHECK(w2.stars == 3);  // heat off: the stars you picked
}

TEST_CASE("pursuit: 5 stars builds up - 3 cars, a 4th at 45 s, a 5th from ahead at 180 s") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 5;
  double t = 0;
  driveEastFollowed(w, p, t, 200);   // 20 s
  CHECK(p.cars() == 3);
  driveEastFollowed(w, p, t, 300);   // 50 s
  CHECK(p.cars() == 4);
  driveEastFollowed(w, p, t, 1250);  // 175 s: still 4
  CHECK(p.cars() == 4);
  size_t before = w.cops.size();
  for (int i = 0; i < 200 && w.cops.size() == before; i++) driveEastFollowed(w, p, t, 1);
  REQUIRE(w.cops.size() > before);
  CHECK(p.cars() == 5);
  CHECK(w.cops.back().x > w.me.x + 50);  // the 5th comes from where you're heading, not from behind
}

TEST_CASE("pursuit started standing still: a head start - cars from further back, none brought up, no busted yet") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3; w.mySpeed = 0;
  double t = 0;
  for (int i = 0; i < 30; i++) { t += 0.1; p.tick(t, w.stars); }  // 3 s standing still
  REQUIRE(!w.cops.empty());
  CHECK(w.cops[0].x < w.me.x - 100);
  w.cars.begin()->second = {w.me.x - 5, 0, 30};  // one right next to you while you stand
  for (int i = 0; i < 40; i++) { t += 0.1; p.tick(t, w.stars); }  // to 7 s: still getting going
  CHECK(w.stars == 3);
  for (int i = 0; i < 70; i++) { t += 0.1; p.tick(t, w.stars); }  // the head start is over: busted 5 s later
  CHECK(w.stars == 0);
  CHECK(w.shown("BUSTED"));
}

TEST_CASE("pursuit: a car 150 m back doesn't hang about there - it's brought up close behind you") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 150);
  REQUIRE(p.cars() >= 1);
  int car = w.cars.begin()->first;
  w.cars[car] = {w.me.x - 150, 0, 30};
  for (int i = 0; i < 30; i++) { t += 0.1; p.tick(t, w.stars); }  // 3 s
  CHECK(w.moved.count(car) == 1);
  CHECK(w.cars[car].x > w.me.x - 80);
  CHECK(w.cars[car].x < w.me.x - 30);
}

TEST_CASE("pursuit: stopped with a police car next to you for 5 s - busted (if switched on)") {
  for (bool busted : {true, false}) {
    FakeWorld w; Pursuit p(w, {.busted = busted});
    w.heading = 270; w.stars = 3;
    double t = 0;
    driveEast(w, p, t, 100);
    REQUIRE(p.cars() >= 1);
    w.mySpeed = 0;
    w.cars.begin()->second = {w.me.x - 5, 0, 30};
    for (int i = 0; i < 60; i++) { t += 0.1; p.tick(t, w.stars); }
    CHECK((w.stars == 0) == busted);
    CHECK(w.shown("BUSTED") == busted);
  }
}

TEST_CASE("pursuit: a car left behind is brought up behind you again, a few times a minute") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 150);  // 300 m: a trail to come up on
  REQUIRE(p.cars() >= 1);
  int car = w.cars.begin()->first;
  w.cars[car] = {w.me.x - 400, 0, 30};  // left behind
  for (int i = 0; i < 50; i++) { t += 0.1; p.tick(t, w.stars); }  // 5 s
  CHECK(w.moved.count(car) == 1);
  CHECK(w.cars[car].x > w.me.x - 120);  // close behind you again
  CHECK(w.cars[car].x < w.me.x - 40);
}

TEST_CASE("pursuit: only for an F10 chase - stars GTA gives you bring its own police") {
  FakeWorld w; Pursuit p(w);
  w.stars = 3;
  double t = 0;
  for (int i = 0; i < 100; i++) { w.me.x += 2; t += 0.1; p.tick(t, 0); }  // no F10 chase
  CHECK(w.cops.empty());
  CHECK(w.gtaCars);
}

TEST_CASE("pursuit switched off: GTA's own police as before") {
  FakeWorld w; Pursuit p(w, {.enabled = false});
  w.stars = 3;
  double t = 0;
  driveEast(w, p, t, 100);
  CHECK(w.cops.empty());
  CHECK(w.gtaCars);
}

TEST_CASE("dial prompt: Left/Right change the rev dial end in 500s, Enter saves, F6 asks again later") {
  FakeWorld w;
  DialPrompt d(w);
  d.ask("ZR350", 7000);
  REQUIRE(d.isOpen());
  w.keys = {RaceWorld::kRight}; CHECK(d.tick() == DialPrompt::kWaiting);
  w.keys = {RaceWorld::kRight}; d.tick();
  CHECK(d.value() == doctest::Approx(8000));
  CHECK(w.shown("ZR350"));
  CHECK(w.phoneBlocked);
  w.keys = {RaceWorld::kEnter}; CHECK(d.tick() == DialPrompt::kSaved);
  CHECK_FALSE(d.isOpen());
  d.ask("FUTO", 7000);
  w.keys = {RaceWorld::kSettings}; CHECK(d.tick() == DialPrompt::kLater);
  CHECK_FALSE(d.isOpen());
}

TEST_CASE("dial prompt: the needle goes where the number should be; Up/Down move it onto the number") {
  FakeWorld w;
  DialPrompt d(w);
  d.ask("ZR350", 7000);
  w.keys = {}; d.tick();
  CHECK(d.needle() == doctest::Approx(0.84f));  // 7000 dials: GTA's needle there at 0.84
  CHECK_FALSE(d.needleMoved());
  for (int i = 0; i < 6; i++) { w.keys = {RaceWorld::kRight}; d.tick(); }
  CHECK(d.value() == doctest::Approx(10000));
  CHECK(d.needle() == doctest::Approx(1.0f));   // 10000 dials: at the end of its sweep
  w.keys = {RaceWorld::kDown}; d.tick();
  w.keys = {RaceWorld::kDown}; d.tick();
  CHECK(d.needle() == doctest::Approx(0.98f));
  CHECK(d.needleMoved());
  CHECK(w.shown("Up/Down"));
  d.ask("FUTO", 7000, 0.9f);  // a car with its own value already
  CHECK(d.needle() == doctest::Approx(0.9f));
}

TEST_CASE("pursuit: GTA dropping the stars by itself doesn't end an F10 chase - only losing the police cars does") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEast(w, p, t, 50);
  REQUIRE(p.active());
  w.stars = 0;  // GTA's own "search" gave up
  p.tick(t += 0.1, 3);
  CHECK(w.stars == 3);
  CHECK(p.active());
}

#include "director.hpp"
TEST_CASE("cornerRadius: straight 1000, a 90 degree corner of 30 m radius ~30") {
  std::vector<Vec3> path;
  for (int i = 0; i <= 10; i++) path.push_back({0, 10.f * i, 0});                 // north 100 m
  for (int i = 1; i <= 9; i++) {                                                   // a quarter circle, 30 m
    float a = 3.14159265f / 2 * i / 10;
    path.push_back({30 - 30 * std::cos(a), 100 + 30 * std::sin(a), 0});
  }
  for (int i = 0; i <= 10; i++) path.push_back({30 + 10.f * i, 130, 0});           // east 100 m
  auto r = cornerRadius(path);
  REQUIRE(r.size() == path.size());
  CHECK(r[2] == doctest::Approx(1000));
  CHECK(r[15] > 25);
  CHECK(r[15] < 35);
  CHECK(r[r.size() - 2] == doctest::Approx(1000));
}

TEST_CASE("cornerRadius: a GPS zigzag of 1 m isn't a corner") {
  std::vector<Vec3> path;
  for (int i = 0; i < 60; i++) path.push_back({(i % 2) ? 1.f : -1.f, 5.f * i, 0});
  for (float r : cornerRadius(path)) CHECK(r > 300);
}

TEST_CASE("pace round trip") {
  Pace p{{10, 20.5f, 31}, 61.5};
  std::string key;
  Pace q;
  REQUIRE(paceFromLine(paceToText("Route 1 @ ks_bmw_m1", p), key, q));
  CHECK(key == "Route 1 @ ks_bmw_m1");
  REQUIRE(q.speed.size() == 3);
  CHECK(q.speed[1] == doctest::Approx(20.5f));
  CHECK(q.total == doctest::Approx(61.5));
}

// 300 m north, a 10 m hairpin, 300 m back south (points every ~10 m)
static std::vector<Vec3> hairpinPath() {
  std::vector<Vec3> p;
  for (int i = 0; i <= 30; i++) p.push_back({0, 10.f * i, 0});
  for (int i = 1; i < 6; i++) {
    float a = 3.14159265f * i / 6;
    p.push_back({10 - 10 * std::cos(a), 300 + 10 * std::sin(a), 0});
  }
  for (int i = 0; i <= 30; i++) p.push_back({20, 300 - 10.f * i, 0});
  return p;
}

TEST_CASE("director: slows for the hairpin ahead, full speed on the straight") {
  auto path = hairpinPath();
  Director d;
  d.begin(path, nullptr, directorFor(2), 1.f, 1.f);
  for (size_t i = 0; i < 10; i++) d.yourSpeed(i, 40);  // your top speed so far: 40 m/s
  Order straight = d.order({0, 30, 20, true}, 10, 0);
  CHECK(straight.targetSpeed == doctest::Approx(40 * 1.01f).epsilon(0.02));
  Order hairpin = d.order({27, 30, 20, true}, 10, 0);  // 30 m before the hairpin
  CHECK(hairpin.targetSpeed < 14);
  CHECK(hairpin.targetSpeed > 7);
}

TEST_CASE("director: uses your best pace on this route when there is one") {
  auto path = hairpinPath();
  Pace best;
  best.speed.assign(path.size(), 20.f);
  Director d;
  d.begin(path, &best, directorFor(0), 1.f, 1.f);  // easy: 0.94 of your pace
  CHECK(d.order({5, 30, 20, true}, 10, 0).targetSpeed == doctest::Approx(18.8f).epsilon(0.01));
  Pace other;  // a different path (a waypoint race from somewhere else): not used
  other.speed.assign(5, 5.f);
  Director e;
  e.begin(path, &other, directorFor(0), 1.f, 1.f);
  CHECK(e.order({5, 30, 20, true}, 10, 0).targetSpeed > 20);
}

TEST_CASE("director: a slow spot in your best run (a crash, traffic) doesn't make them crawl there") {
  std::vector<Vec3> path;
  for (int i = 0; i <= 100; i++) path.push_back({20.f * i, 0, 0});  // 2 km straight
  Pace best;
  best.speed.assign(path.size(), 40.f);
  for (size_t i = 50; i <= 52; i++) best.speed[i] = 3.f;           // you nearly stopped at 1000-1040 m
  Director d;
  d.begin(path, &best, directorFor(0), 1.f, 1.f);
  Order o = d.order({46, 30, 30, true}, 10, 0);
  CHECK(o.targetSpeed > 25.f);  // at least most of what a car could do there (your top speed 40 x 0.94 x 0.7)
}

TEST_CASE("director: the pack - far ahead eases off, far behind gets more") {
  auto path = hairpinPath();
  Director d;
  d.begin(path, nullptr, directorFor(1), 1.f, 1.f);
  for (size_t i = 0; i < 10; i++) d.yourSpeed(i, 40);
  float even = d.order({5, 30, 20, true}, 10, 0).targetSpeed;
  Order ahead = d.order({5, -200, 20, true}, 10, 0), behind = d.order({5, 200, 20, true}, 10, 0);
  CHECK(ahead.targetSpeed < even);
  CHECK(behind.targetSpeed > even);
  CHECK(behind.power > 1.f);
  CHECK(ahead.power == doctest::Approx(1.f));
}

TEST_CASE("director: a big gap out of sight - easy closes it, chaotic doesn't, visible cars don't") {
  auto path = hairpinPath();
  auto ahead = [&](int level, bool visible) {
    Director d;
    d.begin(path, nullptr, directorFor(level), 1.f, 1.f);
    for (size_t i = 0; i < 10; i++) d.yourSpeed(i, 40);
    float even = d.order({5, 30, 20, true}, 10, 0).targetSpeed;
    return d.order({5, -300, 20, visible}, 10, 0).targetSpeed / even;
  };
  CHECK(ahead(0, false) < 0.7f);  // easy waits for you
  CHECK(ahead(3, false) > 0.9f);  // chaotic doesn't
  CHECK(ahead(0, true) > 0.85f);  // and nobody slows down in plain sight
}

TEST_CASE("director: never jumps more than 3 m/s a second") {
  auto path = hairpinPath();
  Director d;
  d.begin(path, nullptr, directorFor(2), 1.f, 1.f);
  for (size_t i = 0; i < 10; i++) d.yourSpeed(i, 40);
  CHECK(d.order({0, 30, 20, true}, 10, 10).targetSpeed == doctest::Approx(13));
  CHECK(d.order({27, 30, 20, true}, 10, 30).targetSpeed == doctest::Approx(27));
}

TEST_CASE("director: your stop at the start doesn't stop everyone") {
  auto path = hairpinPath();
  Director d;
  d.begin(path, nullptr, directorFor(2), 1.f, 1.f);
  d.yourSpeed(0, 0);  // you haven't got going
  CHECK(d.order({0, 30, 0, true}, 1, 0).targetSpeed >= 25 * 1.01f - 0.01f);
}

TEST_CASE("race: opponents get the director's speed each second instead of the old catch-up") {
  FakeWorld w; Race r(w, {.opponents = 1});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  int ai = w.cars.begin()->first;
  w.speed[ai] = 20;
  w.cars[ai] = {-20, 0, 30};
  r.tick(5.5);
  REQUIRE(w.cruise.count(ai));
  CHECK(w.cruise[ai] >= 20.f);
}

TEST_CASE("race: your pace is saved after a finished run and used next time (per route and AC car)") {
  FakeWorld w;
  w.stored = {{"Route 1 (0.7 km)", {{0, 0, 30}, {400, 0, 30}, {400, 300, 30}}}};
  w.mySpeed = 15;
  auto race = [&](Race& r, double t0) {
    w.me = {0, 0, 30};
    w.press(r, RaceWorld::kRace, t0);
    w.press(r, RaceWorld::kRight, t0 + 0.05);
    w.press(r, RaceWorld::kEnter, t0 + 0.2);
    r.tick(t0 + 3.3);
    double t = t0 + 3.3;
    for (float x = 0; x <= 400; x += 10) { w.me = {x, 0, 30}; r.tick(t += 0.5); }
    for (float y = 0; y <= 300; y += 10) { w.me = {400, y, 30}; r.tick(t += 0.5); }
    return t;
  };
  Race r(w, {.opponents = 1});
  r.setCar("ks_bmw_m1");
  race(r, 1);
  CHECK(w.paceText.find("Route 1 (0.7 km) @ ks_bmw_m1|") == 0);
  FakeWorld& w2 = w;
  Race r2(w2, {.opponents = 1});
  r2.setCar("ks_bmw_m1");
  w2.cruise.clear();
  w2.me = {0, 0, 30};
  w2.press(r2, RaceWorld::kRace, 500);
  w2.press(r2, RaceWorld::kRight, 500.05);
  w2.press(r2, RaceWorld::kEnter, 500.2);
  r2.tick(503.3);
  int ai = w2.cars.rbegin()->first;
  w2.cars[ai] = {-30, 0, 30};
  w2.speed[ai] = 15;
  r2.tick(505);
  REQUIRE(w2.cruise.count(ai));
  CHECK(w2.cruise[ai] == doctest::Approx(15 * 0.98f).epsilon(0.05));  // your 15 m/s there, x medium's 0.98
}

TEST_CASE("race: a course you already had a best time on gets your pace saved too (times from before the update)") {
  FakeWorld w;
  w.stored = {{"Route 1 (0.7 km)", {{0, 0, 30}, {400, 0, 30}, {400, 300, 30}}}};
  w.mySpeed = 15;
  auto race = [&](Race& r, double t0, double late = 0) {
    w.me = {0, 0, 30};
    w.press(r, RaceWorld::kRace, t0);
    w.press(r, RaceWorld::kRight, t0 + 0.05);
    w.press(r, RaceWorld::kEnter, t0 + 0.2);
    r.tick(t0 + 3.3);
    double t = t0 + 3.3 + late;  // late: you set off this much later (a slower run)
    for (float x = 0; x <= 400; x += 10) { w.me = {x, 0, 30}; r.tick(t += 0.5); }
    for (float y = 0; y <= 300; y += 10) { w.me = {400, y, 30}; r.tick(t += 0.5); }
    return t;
  };
  { Race r(w, {.opponents = 1}); r.setCar("ks_bmw_m1"); race(r, 1); }
  REQUIRE_FALSE(w.paceText.empty());
  w.paceText.clear();  // a best time but no pace yet (as after updating)
  Race r2(w, {.opponents = 1});
  r2.setCar("ks_bmw_m1");
  race(r2, 500, 5);    // 5 s slower than the best time
  CHECK(w.paceText.find("Route 1 (0.7 km) @ ks_bmw_m1|") == 0);
}

TEST_CASE("race: your pace keeps recording after a stretch off the GPS line (a parallel street)") {
  FakeWorld w; Race r(w, {.opponents = 1});
  w.wp = {1000, 0, 0};
  for (float x = 40; x <= 1000; x += 40) w.gps.push_back({x, 0, 30});
  w.mySpeed = 20;
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  double t = 4.2;
  for (float x = 0; x <= 1000; x += 10) {
    w.me = {x, x > 300 && x < 500 ? 40.f : 0.f, 30};  // 300-500 m along the next street
    r.tick(t += 0.5);
  }
  for (int i = 0; i < 70; i++) r.tick(t += 0.5);  // the others finish (or time out)
  REQUIRE_FALSE(w.paceText.empty());
  std::string v = w.paceText.substr(w.paceText.rfind('|') + 1);
  float last = std::strtof(v.substr(v.rfind(';') + 1).c_str(), nullptr);
  CHECK(last == doctest::Approx(20));  // recorded up to the end
}

TEST_CASE("race: the race line shows the gaps ahead and behind in seconds") {
  FakeWorld w; Race r(w, {.opponents = 2});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  auto it = w.cars.begin();
  int a = it->first, b = (++it)->first;
  w.me = {100, 0, 30};
  w.cars[a] = {140, 0, 30};  // 40 m ahead of you
  w.cars[b] = {70, 0, 30};   // 30 m behind
  w.mySpeed = 20;
  w.texts.clear();
  r.tick(5);
  CHECK(w.shown("ahead 2.0 s"));
  CHECK(w.shown("behind 1.5 s"));
}

TEST_CASE("fight: you closing on it from behind - it moves across to your side") {
  auto road = [](Vec3) { return true; };
  // it at (0,100) heading north at 20 m/s; you 10 m behind, 2 m to its right, at 25 m/s
  Fight f = fightFor({0, 100, 0}, {0, 1, 0}, 20, {2, 90, 0}, {0, 1, 0}, 25, 10, directorFor(2), 50, -100, road);
  REQUIRE(f.on);
  CHECK(f.target.x == doctest::Approx(3));    // across to your side
  CHECK(f.target.y == doctest::Approx(125));  // 25 m ahead of it (police only: races use their race lines)
  CHECK(f.until == doctest::Approx(51.5));
  Fight slower = fightFor({0, 100, 0}, {0, 1, 0}, 20, {2, 90, 0}, {0, 1, 0}, 19, 10, directorFor(2), 50, -100, road);
  CHECK_FALSE(slower.on);  // you aren't closing: nothing to defend
}

TEST_CASE("fight: it right behind you - it aims beside you on the side with road") {
  auto leftOnly = [](Vec3 p) { return p.x < 0; };
  Fight f = fightFor({0, 90, 0}, {0, 1, 0}, 25, {0, 100, 0}, {0, 1, 0}, 20, -10, directorFor(2), 50, -100, leftOnly);
  REQUIRE(f.on);
  CHECK(f.target.x == doctest::Approx(-3.5f));
  CHECK(f.target.y == doctest::Approx(115));
  CHECK(f.until == doctest::Approx(53));
  auto none = [](Vec3) { return false; };
  CHECK_FALSE(fightFor({0, 90, 0}, {0, 1, 0}, 25, {0, 100, 0}, {0, 1, 0}, 20, -10, directorFor(2), 50, -100, none).on);
}

TEST_CASE("fight: not again before fightEvery") {
  auto road = [](Vec3) { return true; };
  CHECK_FALSE(fightFor({0, 90, 0}, {0, 1, 0}, 25, {0, 100, 0}, {0, 1, 0}, 20, -10, directorFor(2), 50, 47, road).on);
  CHECK(fightFor({0, 90, 0}, {0, 1, 0}, 25, {0, 100, 0}, {0, 1, 0}, 20, -10, directorFor(2), 50, 44, road).on);
}

TEST_CASE("pursuit: a heavy crash wrecks the car, a new one comes after 5 s") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 50);
  REQUIRE(w.copIds.size() == 2);
  int car = w.copIds[0];
  p.crashed(car, 30.f);  // you T-boned it at 108 km/h
  CHECK(w.damage[car] >= 1.f);
  CHECK(w.released.count(car));
  driveEastFollowed(w, p, t, 40);  // 4 s
  CHECK(w.copIds.size() == 2);
  driveEastFollowed(w, p, t, 20);  // 6 s
  CHECK(w.copIds.size() == 3);
  p.crashed(w.copIds[1], 40.f);  // a really heavy one (144 km/h): on fire
  CHECK(w.damage[w.copIds[1]] > 1.f);
}

TEST_CASE("pursuit: a hard ram (72 km/h) damages a police car but doesn't blow it up; a few of them wreck it") {
  // 2 Dec: "they explode way too fast - if they ram you hard they explode"
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 50);
  int car = w.copIds[0];
  p.crashed(car, 20.f);
  CHECK(w.damage[car] > 0.f);
  CHECK(w.damage[car] < 1.f);
  CHECK_FALSE(w.released.count(car));
  p.crashed(car, 20.f);
  p.crashed(car, 20.f);
  CHECK(w.damage[car] >= 1.f);   // three: wrecked
  CHECK(w.damage[car] <= 1.f);   // not on fire
}

TEST_CASE("pursuit: light taps don't wreck them, hard hits damage the engine") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 50);
  int car = w.copIds[0];
  p.crashed(car, 5.f);
  CHECK(w.damage.count(car) == 0);
  p.crashed(car, 12.f);
  CHECK(w.damage[car] > 0.f);
  CHECK(w.damage[car] < 1.f);
  CHECK_FALSE(w.released.count(car));
  p.crashed(999, 30.f);  // not a police car: nothing
  CHECK(w.damage.count(999) == 0);
}

TEST_CASE("pursuit: 4 stars - a roadblock ahead every 60 s, cars near it slowed") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 400);  // 40 s at 3 stars: none
  CHECK(w.blocks.empty());
  w.stars = 4;
  driveEastFollowed(w, p, t, 250);  // 25 s
  CHECK(w.blocks.empty());
  driveEastFollowed(w, p, t, 60);   // 31 s: the first
  REQUIRE(w.blocks.size() == 1);
  FakeWorld::Block b = w.blocks.begin()->second;
  CHECK(b.at.x > w.me.x + 400);     // some 500 m ahead on your road
  CHECK_FALSE(b.spikes);
  int car = w.copIds[0];
  w.me.x = b.at.x + 30;              // you got past it ...
  for (auto& [c, pos] : w.cars) pos = {w.me.x - 40, 0, 30};
  w.cars[car] = {b.at.x - 15, 0, 30};  // ... and this one's about to go through it
  t += 0.1; p.tick(t, w.stars);
  CHECK(w.copSpeed[car] <= 12.f);
  // stuck in it (round 21: they got stuck at roadblocks easily): put back on the road behind you after a moment
  w.speed[car] = 0.5f;
  w.moved.clear();
  for (int i = 0; i < 25; i++) {
    w.me.x += 2;
    for (auto& [c, pos] : w.cars) if (c != car) pos = {w.me.x - 40, 0, 30};
    w.cars[car] = {b.at.x - 3, 0, 30};
    t += 0.1; p.tick(t, w.stars);
  }
  CHECK(w.moved.count(car) == 1);
  w.me.x = 0;
  for (auto& [c, pos] : w.cars) pos = {w.me.x - 40, 0, 30};
  driveEastFollowed(w, p, t, 600);  // another minute
  CHECK(w.blocks.size() >= 1);
  w.stars = 0;  // F10 off: all of them go
  p.tick(t += 0.1, w.stars);
  CHECK(w.blocks.empty());
}

TEST_CASE("pursuit: 5 stars - roadblocks with spikes that burst your tyres") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 5;
  double t = 0;
  driveEastFollowed(w, p, t, 210);  // 21 s
  REQUIRE(w.blocks.size() == 1);
  FakeWorld::Block b = w.blocks.begin()->second;
  CHECK(b.spikes);
  w.me = {b.at.x, b.at.y, 30};  // straight over the stinger
  t += 0.1; p.tick(t, w.stars);
  CHECK(w.burst == 1);
  t += 0.1; p.tick(t, w.stars);
  CHECK(w.burst == 1);  // once per strip
}

TEST_CASE("pursuit: police cars ram and box you in (fight targets)") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 4;
  double t = 0;
  driveEastFollowed(w, p, t, 50);
  int car = w.copIds[0];
  int chasedBefore = w.chased[car];
  w.dest.erase(car);
  for (int i = 0; i < 12; i++) {  // it right behind you
    w.me.x += 2;
    for (auto& [c, pos] : w.cars) pos = {w.me.x - 40, 0, 30};
    w.cars[car] = {w.me.x - 8, 1, 30};
    t += 0.1; p.tick(t, w.stars);
  }
  REQUIRE(w.dest.count(car));
  CHECK(std::fabs(w.dest[car].x - w.me.x) < 4.f);  // up beside you ...
  CHECK(std::fabs(w.dest[car].y) > 1.5f);          // ... at your side (a PIT: test below)
  driveEastFollowed(w, p, t, 40);
  CHECK(w.chased[car] > chasedBefore);           // and back to chasing you
}

TEST_CASE("pursuit: F6 police info shows each car's distance, sight, damage and what it's doing") {
  FakeWorld w; Pursuit p(w, {.heat = false, .info = true});
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 50);
  p.crashed(w.copIds[0], 12.f);
  w.texts.clear();
  driveEastFollowed(w, p, t, 1);
  CHECK(w.shown("police 1: 40 m, sees you, damage 20%, chasing"));
  CHECK(w.shown("police 2: 40 m, sees you, damage 0%, chasing"));
}

TEST_CASE("pursuit: a wrecked police car is replaced a few seconds later, also while they search (no extra ones)") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 160);  // past the first 15 s
  REQUIRE(w.copIds.size() == 2);
  p.crashed(w.copIds[0], 30.f);  // wrecked
  w.canSee = false;              // and you're out of sight
  for (int i = 0; i < 25; i++) { t += 0.1; p.tick(t, w.stars); }
  REQUIRE(p.phase() == Pursuit::kSearch);
  for (int i = 0; i < 80; i++) { w.me.x += 2; t += 0.1; p.tick(t, w.stars); }  // 8 s of searching
  CHECK(w.copIds.size() == 3);   // the wreck's replacement came (round 18: "they don't respawn after they explode")
  CHECK(p.cars() == 2);          // and no more than that
  CHECK(p.phase() == Pursuit::kSearch);
}

TEST_CASE("pursuit: a chase that just started is a pursuit while the first cars are on the way") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 3;
  w.canSee = false;  // the first ones come out of sight
  double t = 0;
  for (int i = 0; i < 30; i++) { t += 0.1; p.tick(t, w.stars); }
  CHECK(p.phase() == Pursuit::kPursuit);
  CHECK(w.copIds.size() >= 1);
}

TEST_CASE("pursuit: no road ahead (GTA's nearest road is beside you) - no roadblock, no ambush there") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 5;
  double t = 0;
  driveEastFollowed(w, p, t, 10);
  w.nodeBeside = true;
  driveEastFollowed(w, p, t, 1900);  // over 3 minutes at 5 stars
  CHECK(w.blocks.empty());
  CHECK(w.copIds.size() == 4);       // the 5th (ahead of you) found no place
}

TEST_CASE("pursuit: 5 stars - the 5th car isn't put where you can see it") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 5;
  double t = 0;
  w.screenAll = true;
  driveEastFollowed(w, p, t, 1850);
  CHECK(w.copIds.size() == 4);
  w.screenAll = false;               // round a bend
  driveEastFollowed(w, p, t, 30);
  CHECK(w.copIds.size() == 5);
}

TEST_CASE("fight: you spun round after a crash - the opponent right behind you never turns back for you") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 3});
  w.wp = {3000, 0, 0};
  for (float x = 40; x <= 3000; x += 40) w.gps.push_back({x, 0, 30});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  int ai = w.cars.begin()->first;
  w.speed[ai] = 25;
  double t = 4.2;
  for (float x = 0; x <= 500; x += 10) {  // racing east, it 40 m behind you (too far for a fight)
    w.me = {x, 0, 30};
    w.cars[ai] = {x - 40, 0, 30};
    r.tick(t += 0.2);
  }
  w.me = {500, 0, 30};
  w.heading = 90;      // you crashed and face back the way you came ...
  w.mySpeed = 12;      // ... still sliding
  for (int i = 0; i < 40; i++) {
    w.cars[ai] = {490, 0, 30};  // it right behind you on the course
    w.dest.erase(ai);
    r.tick(t += 0.2);
    if (w.dest.count(ai)) CHECK(w.dest[ai].x > 490.f);  // whatever it's told: ahead of itself, never back
  }
}

TEST_CASE("race: a stuck opponent put back on the road faces along its path, not whichever way the road node points") {
  FakeWorld w; Race r(w, {.opponents = 1});
  w.wp = {-3000, 0, 0};  // west; the fake road nodes all point east
  w.heading = 90;
  for (float x = -40; x >= -3000; x -= 40) w.gps.push_back({x, 0, 30});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  int ai = w.cars.begin()->first;
  double t = 4.2;
  w.speed[ai] = 20;
  for (float x = 0; x >= -200; x -= 10) { w.cars[ai] = {x, 0, 30}; w.me = {x + 30, 0, 30}; r.tick(t += 0.5); }
  w.speed[ai] = 0;  // then stuck
  for (int i = 0; i < 100 && !w.movedHeading.count(ai); i++) r.tick(t += 0.25);
  REQUIRE(w.movedHeading.count(ai));
  CHECK(w.movedHeading[ai] == doctest::Approx(90.f).epsilon(0.02));  // facing west, along its path
}

TEST_CASE("pursuit: you spun round after a crash - no police car is sent back behind itself") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 4;
  double t = 0;
  driveEastFollowed(w, p, t, 60);  // chased east
  int car = w.copIds[0];
  w.heading = 90;   // spun: facing back the way you came ...
  w.mySpeed = 12;   // ... still sliding
  w.speed[car] = 5;
  for (int i = 0; i < 30; i++) {
    for (auto& [c, pos] : w.cars) pos = {w.me.x - 40, 0, 30};
    w.cars[car] = {w.me.x - 8, 0, 30};  // it just behind you, slower
    w.dest.erase(car);
    t += 0.1; p.tick(t, w.stars);
    if (w.dest.count(car)) CHECK(w.dest[car].x > w.me.x - 8);  // never back behind itself
  }
}

TEST_CASE("pursuit: you off the road - they drive straight at you, not round by the roads") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 3;
  w.roadEverywhere = false;  // only y -2..2 is road
  double t = 0;
  driveEastFollowed(w, p, t, 60);
  int car = w.copIds[0];
  int chasedBefore = w.chased[car];
  w.me.y = 60;  // across a field
  for (int i = 0; i < 15; i++) {
    w.me.x += 2;
    for (auto& [c, pos] : w.cars) pos = {w.me.x - 40, 0, 30};
    t += 0.1; p.tick(t, w.stars);
  }
  REQUIRE(w.dest.count(car));
  CHECK(std::hypot(w.dest[car].x - w.me.x, w.dest[car].y - w.me.y) < 40.f);  // at you ...
  CHECK((w.styles[car] & kIgnoreRoads) != 0);                                 // ... across country
  w.me.y = 0;   // back on the road
  for (int i = 0; i < 15; i++) { w.me.x += 2; t += 0.1; p.tick(t, w.stars); }
  CHECK(w.chased[car] > chasedBefore);  // GTA's own chase again
}

TEST_CASE("pursuit: a quicker AC car (power to weight) gives the police more power; unknown cars count as ordinary") {
  float quattro = yourCarPower(470, 1090), m1 = yourCarPower(277, 1300), slow = yourCarPower(110, 1000);
  CHECK(quattro > 1.8f);
  CHECK(quattro <= 2.5f);
  CHECK(m1 == doctest::Approx(1.f).epsilon(0.08));  // the M1: where the police already felt right
  CHECK(slow == doctest::Approx(1.f));                // never weaker than now
  CHECK(yourCarPower(0, 1200) == 1.f);
  CHECK(yourCarPower(300, 0) == 1.f);
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 30);  // they keep up: no extra for pulling away
  REQUIRE(!w.cops.empty());
  int car = w.cars.begin()->first;
  w.cars[car] = {w.me.x - 30, 0, 30};
  p.tick(t += 1.1, w.stars);
  float plain = w.power[car];
  p.yourCar(470, 1090);
  w.cars[car] = {w.me.x - 30, 0, 30};
  p.tick(t += 1.1, w.stars);
  CHECK(w.power[car] == doctest::Approx(plain * quattro).epsilon(0.02));
}

TEST_CASE("pursuit: police you pull away from while they see you get more power, back down as they close in") {
  auto powerAt60 = [](bool pullingAway) {
    FakeWorld w; Pursuit p(w);
    w.heading = 270; w.stars = 3;
    double t = 0;
    driveEastFollowed(w, p, t, 30);  // they keep up: no extra for pulling away
    int car = w.cars.begin()->first;
    for (int i = 0; i < 60; i++) {  // 6 s: from 30 m to 60 m behind, or 60 m all along
      w.me.x += 2;
      w.cars[car] = {w.me.x - (pullingAway ? 30.f + i * 0.5f : 60.f), 0, 30};
      p.tick(t += 0.1, w.stars);
    }
    float at60 = w.power[car];
    for (int i = 0; i < 100; i++) {  // 10 s closing back in from 60 to 20 m
      w.me.x += 2;
      w.cars[car] = {w.me.x - (60.f - i * 0.4f), 0, 30};
      p.tick(t += 0.1, w.stars);
    }
    return std::pair{at60, w.power[car]};
  };
  auto [steady, steadyClose] = powerAt60(false);
  auto [pulled, pulledClose] = powerAt60(true);
  CHECK(pulled > steady * 1.3f);
  CHECK(pulledClose == doctest::Approx(steadyClose).epsilon(0.05));  // the extra goes again once they've caught up
}

TEST_CASE("director: cars behind you keep up on every level, chaotic too (in front you can't just drive away)") {
  auto path = hairpinPath();
  for (int level = 0; level < 4; level++) {
    Director d;
    d.begin(path, nullptr, directorFor(level), 1.f, 1.f);
    for (size_t i = 0; i < 10; i++) d.yourSpeed(i, 40);
    float even = d.order({5, 30, 20, true}, 10, 0).targetSpeed;
    Order seen = d.order({5, 180, 20, true}, 10, 0), hidden = d.order({5, 300, 20, false}, 10, 0);
    CHECK(seen.targetSpeed / even > 1.22f);
    CHECK(hidden.targetSpeed / even > 1.45f);
    CHECK(seen.power > 1.4f);
  }
}

TEST_CASE("fight: an attack can be asked for on the other side (passing on the right), and from a bit further back") {
  auto road = [](Vec3) { return true; };
  Fight right = fightFor({0, 90, 0}, {0, 1, 0}, 25, {0, 100, 0}, {0, 1, 0}, 20, -10, directorFor(2), 50, -100, road, -1);
  REQUIRE(right.on);
  CHECK(right.target.x == doctest::Approx(3.5f));  // heading north, your right is +x
  Fight left = fightFor({0, 90, 0}, {0, 1, 0}, 25, {0, 100, 0}, {0, 1, 0}, 20, -10, directorFor(2), 50, -100, road, 1);
  CHECK(left.target.x == doctest::Approx(-3.5f));
  CHECK(fightFor({0, 78, 0}, {0, 1, 0}, 25, {0, 100, 0}, {0, 1, 0}, 20, -22, directorFor(2), 50, -100, road).on);
  CHECK_FALSE(fightFor({0, 78, 0}, {0, 1, 0}, 25, {0, 100, 0}, {0, 1, 0}, 20, 22, directorFor(2), 50, -100, road).on);
}

TEST_CASE("pursuit: dying (or being arrested) ends the F10 chase - the stars don't come back after the hospital") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 30);
  REQUIRE(p.active());
  w.dead = true;
  w.stars = 0;  // GTA clears the wanted level when you die
  p.tick(t += 0.1, 3);
  CHECK_FALSE(p.active());
  CHECK(w.stars == 0);
  CHECK(w.released.size() >= 1);  // the police cars drive off
}

TEST_CASE("route manager: renaming or deleting a route takes its saved pace along too") {
  {
    FakeWorld w = twoRoutes();
    w.paceText = "Route 1 (0.7 km) @ ks_bmw_m1|61.5|10;20\nCircuit 2 (1.2 km) x3 @ ks_bmw_m1|200|10;20\n";
    w.hasKeyboard = true;
    Race r(w);
    w.press(r, RaceWorld::kRace, 1);
    w.press(r, RaceWorld::kRight, 1.05);  // Route 1
    w.press(r, RaceWorld::kUp, 1.1);
    w.press(r, RaceWorld::kUp, 1.15);     // Rename
    w.kbStatus = 0;
    w.press(r, RaceWorld::kEnter, 1.2);
    w.kbStatus = 1;
    w.kbText = "Docks";
    r.tick(1.4);
    CHECK(w.paceText.find("Docks @ ks_bmw_m1|") != std::string::npos);
    CHECK(w.paceText.find("Route 1") == std::string::npos);
    CHECK(w.paceText.find("Circuit 2 (1.2 km) x3 @ ks_bmw_m1|") != std::string::npos);
  }
  {
    FakeWorld w = twoRoutes();
    w.paceText = "Route 1 (0.7 km) @ ks_bmw_m1|61.5|10;20\nCircuit 2 (1.2 km) x3 @ ks_bmw_m1|200|10;20\n";
    Race r(w);
    w.press(r, RaceWorld::kRace, 1);
    w.press(r, RaceWorld::kRight, 1.05);
    w.press(r, RaceWorld::kRight, 1.06);  // Circuit 2
    w.press(r, RaceWorld::kUp, 1.1);      // Delete
    w.press(r, RaceWorld::kEnter, 1.2);
    w.press(r, RaceWorld::kEnter, 1.4);
    CHECK(w.paceText.find("Circuit 2") == std::string::npos);
    CHECK(w.paceText.find("Route 1 (0.7 km) @ ks_bmw_m1|") != std::string::npos);
  }
}




TEST_CASE("pursuit: the first 15 s of a chase they know where you are - no search circle straight away") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 50);  // 5 s in
  w.canSee = false;                // round the first corner
  for (int i = 0; i < 40; i++) { t += 0.1; p.tick(t, w.stars); }
  CHECK(p.phase() == Pursuit::kPursuit);  // 9 s in: still on you
  for (int i = 0; i < 90; i++) { t += 0.1; p.tick(t, w.stars); }
  CHECK(p.phase() == Pursuit::kSearch);   // after the 15 s, unseen for 2 s: searching
}

TEST_CASE("pursuit: a police car behind you, out of your sight, keeps your pace on the straight") {
  auto pushedTo = [](bool hidden, Vec3 copFwd) {
    FakeWorld w; Pursuit p(w, {.heat = false});
    w.heading = 270; w.stars = 3;
    double t = 0;
    driveEastFollowed(w, p, t, 30);
    int car = w.cars.begin()->first;
    if (hidden) w.hidden.insert(car);
    w.fwd[car] = copFwd;
    w.mySpeed = 40;
    for (int i = 0; i < 10; i++) {
      w.me.x += 4;
      w.cars[car] = {w.me.x - 60, 0, 30};
      w.speed[car] = 30;  // slower than you
      t += 0.1;
      p.tick(t, w.stars);
    }
    return w.pushed.count(car) ? w.pushed[car] : 0.f;
  };
  CHECK(pushedTo(true, {1, 0, 0}) >= 40.f);    // up to your speed (a little more from further back)
  CHECK(pushedTo(true, {1, 0, 0}) < 44.f);
  CHECK(pushedTo(false, {1, 0, 0}) == 0.f);    // you can see it: no help
  CHECK(pushedTo(true, {0, 1, 0}) == 0.f);     // turning (not going your way): left to GTA
}

TEST_CASE("pursuit: off the road too (a field), a police car behind you out of sight keeps your pace") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 30);
  int car = w.cars.begin()->first;
  w.hidden.insert(car);
  w.roadEverywhere = false;  // road only along y = 0
  w.mySpeed = 30;
  for (int i = 0; i < 10; i++) {
    w.me = {w.me.x + 3, 60, 30};  // across a field beside the road
    w.cars[car] = {w.me.x - 50, 60, 30};
    w.speed[car] = 18;
    t += 0.1;
    p.tick(t, w.stars);
  }
  CHECK(w.pushed.count(car) == 1);
  if (w.pushed.count(car)) CHECK(w.pushed[car] >= 30.f);
}

// race lines (round 18): an opponent defends or passes by moving its line to one side of the racing line, slowly,
// and holding it - no jerk to a point and back. A straight course east along y = 0 (left of the course = +y).
static int laneRace(FakeWorld& w, Race& r) {
  w.heading = 270;  // facing east, along the course
  w.wp = {3000, 0, 0};
  for (float x = 40; x <= 3000; x += 40) w.gps.push_back({x, 0, 30});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  r.tick(4.2);
  return w.cars.begin()->first;
}

TEST_CASE("a waypoint race keeps GTA's own GPS line (the route came from it)") {
  FakeWorld w; Race r(w, {.opponents = 1});
  laneRace(w, r);
  for (int i = 0; i < 50; i++) r.tick(5 + i * 0.1);
  for (auto& l : w.lines) CHECK(l.empty());
}

TEST_CASE("race line: defending is a slow move onto your line, held while you're behind, one move only") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 2});
  int ai = laneRace(w, r);
  w.speed[ai] = 20; w.mySpeed = 24;  // you're closing
  double t = 4.2;
  float x = 0;
  auto step = [&](float behind, float myY, int n) {
    for (int i = 0; i < n; i++) {
      x += 2;
      w.cars[ai] = {x, 0, 30};
      w.me = {x - behind, myY, 30};
      r.tick(t += 0.1);
    }
    return w.dest[ai].y;
  };
  step(40, 0, 50);                       // racing, you well back: nothing
  CHECK(w.dest[ai].y == doctest::Approx(0));
  float first = step(12, 2.5f, 3);       // you close in on its left
  CHECK(first < 0.6f);                   // no sudden swerve
  CHECK(first > 0.f);                    // but it starts covering
  CHECK(step(12, 2.5f, 40) == doctest::Approx(2.5f).epsilon(0.1));  // on your line ...
  CHECK(step(12, 2.5f, 30) == doctest::Approx(2.5f).epsilon(0.1));  // ... and it stays there
  CHECK(step(12, -2.5f, 30) > 2.f);      // you switch sides: no second move back across
  float back = step(90, -2.5f, 3);       // you drop back: it eases back onto the racing line ...
  CHECK(back > 1.5f);                    // ... gradually
  CHECK(step(90, -2.5f, 60) == doctest::Approx(0).epsilon(0.05));
}

TEST_CASE("race line: no defending when you're already right there (no last-moment cut)") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 3});
  int ai = laneRace(w, r);
  w.speed[ai] = 20; w.mySpeed = 24;
  double t = 4.2;
  for (float x = 0; x < 100; x += 2) {
    w.cars[ai] = {x, 0, 30};
    w.me = {x - 3, 2.5f, 30};  // alongside its rear quarter
    r.tick(t += 0.1);
  }
  CHECK(w.dest[ai].y == doctest::Approx(0));
}

TEST_CASE("race line: passing is a slow move out beside you, then back onto the racing line once past") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 3});
  int ai = laneRace(w, r);
  w.speed[ai] = 24; w.mySpeed = 22;  // it's quicker
  double t = 4.2;
  float x = 0;
  for (int i = 0; i < 80; i++) { x += 2; w.me = {x, 0, 30}; w.cars[ai] = {x - 10, 0, 30}; r.tick(t += 0.1); }
  CHECK(std::fabs(w.dest[ai].y) == doctest::Approx(3.5f).epsilon(0.1));  // beside you (after the race's first 3 s)
  for (int i = 0; i < 60; i++) { x += 2; w.me = {x, 0, 30}; w.cars[ai] = {x + 20, w.dest[ai].y, 30}; r.tick(t += 0.1); }
  CHECK(std::fabs(w.dest[ai].y) < 0.1f);  // past you: back on its line
}

TEST_CASE("race line: no move into a spot where a car is (traffic or another opponent)") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 3});
  int ai = laneRace(w, r);
  w.carsEverywhere = true;
  w.speed[ai] = 20; w.mySpeed = 24;
  double t = 4.2;
  for (float x = 0; x < 200; x += 2) {
    w.cars[ai] = {x, 0, 30};
    w.me = {x - 12, 2.5f, 30};
    r.tick(t += 0.1);
  }
  CHECK(w.dest[ai].y == doctest::Approx(0));
}

TEST_CASE("race line: an opponent passes another one the same way (a slow move out, then back)") {
  FakeWorld w; Race r(w, {.opponents = 2, .difficulty = 3});
  int a = laneRace(w, r);
  int b = (++w.cars.begin())->first;
  w.speed[a] = 20; w.speed[b] = 24;
  double t = 4.2;
  float x = 0, most = 0;
  for (int i = 0; i < 80; i++) {
    x += 2;
    w.me = {x - 400, 0, 30};  // you far behind them
    w.cars[a] = {x, 0, 30};
    w.cars[b] = {x - 10, w.dest[b].y, 30};
    r.tick(t += 0.1);
    most = std::max(most, std::fabs(w.dest[b].y));
  }
  CHECK(most == doctest::Approx(3.5f).epsilon(0.1));
  CHECK(std::fabs(w.dest[a].y) < 0.1f);  // a doesn't defend against another opponent
}

TEST_CASE("race line: easy doesn't defend (it leaves you room to pass); medium covers less of the road than hard") {
  auto cover = [](int level) {
    FakeWorld w; Race r(w, {.opponents = 1, .difficulty = level});
    int ai = laneRace(w, r);
    w.speed[ai] = 20; w.mySpeed = 24;
    double t = 4.2;
    float x = 0;
    for (int i = 0; i < 50; i++) { x += 2; w.cars[ai] = {x, 0, 30}; w.me = {x - 40, 0, 30}; r.tick(t += 0.1); }
    for (int i = 0; i < 80; i++) { x += 2; w.cars[ai] = {x, 0, 30}; w.me = {x - 12, 3.f, 30}; r.tick(t += 0.1); }
    return w.dest[ai].y;
  };
  CHECK(cover(0) == doctest::Approx(0));
  CHECK(cover(1) == doctest::Approx(2.f).epsilon(0.1));
  CHECK(cover(2) == doctest::Approx(3.f).epsilon(0.1));
}

TEST_CASE("pursuit: stopped with police standing round you a little way off (12 m) - busted too") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEast(w, p, t, 100);
  w.mySpeed = 0;
  w.cars.begin()->second = {w.me.x - 12, 0, 30};
  for (int i = 0; i < 60; i++) { t += 0.1; p.tick(t, w.stars); }
  CHECK(w.shown("BUSTED"));
}

TEST_CASE("pursuit: on your roof (or side) with police near - busted after a moment") {
  FakeWorld w; Pursuit p(w);
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 100);
  w.upsideDown = true;
  w.mySpeed = 3;  // still sliding a bit
  for (auto& [c, pos] : w.cars) pos = {w.me.x - 25, 0, 30};
  for (int i = 0; i < 12; i++) { t += 0.1; p.tick(t, w.stars); }
  CHECK_FALSE(w.shown("BUSTED"));  // not at once
  for (int i = 0; i < 10; i++) { t += 0.1; p.tick(t, w.stars); }
  CHECK(w.shown("BUSTED"));
}

TEST_CASE("fight (police): they ram and box in whatever your speed, and cut in sharply") {
  auto road = [](Vec3) { return true; };
  // a police car right behind you, slower than you: still goes for your side (round 20: they'd stopped bumping you)
  CHECK(fightFor({0, 90, 0}, {0, 1, 0}, 18, {0, 100, 0}, {0, 1, 0}, 22, -10, directorFor(3), 50, -100, road).on);
  // one just ahead, you right on it: cuts across 25 m ahead of itself, 3 m over
  Fight f = fightFor({0, 100, 0}, {0, 1, 0}, 20, {2, 96, 0}, {0, 1, 0}, 25, 4, directorFor(3), 50, -100, road);
  REQUIRE(f.on);
  CHECK(f.target.y == doctest::Approx(125));
  CHECK(f.target.x == doctest::Approx(3));
}

TEST_CASE("grid: opponents face along the road (its direction your way), not the way your car points") {
  struct W : FakeWorld {
    std::map<int, float> spawnHeading;
    int spawnRacer(const std::string& m, Vec3 p, float h) override { spawnHeading[next] = h; return FakeWorld::spawnRacer(m, p, h); }
    bool roadNode(Vec3 n, Vec3& o, float& h) override { o = n; h = 90; return true; }  // the road runs west-east
  } w;
  w.heading = 280;  // you stand a little crooked, facing roughly east
  w.wp = {3000, 0, 0};
  for (float x = 40; x <= 3000; x += 40) w.gps.push_back({x, 0, 30});
  Race r(w, {.opponents = 3});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  REQUIRE(w.spawnHeading.size() == 3);
  for (auto& [c, h] : w.spawnHeading) CHECK(h == doctest::Approx(270));  // east along the road (node said 90: flipped)
}

TEST_CASE("grid: a place behind you that isn't road (a house) moves onto the road nearby") {
  struct W : FakeWorld {
    bool roadNode(Vec3 n, Vec3& o, float& h) override { o = {n.x, 0, n.z}; h = 270; return true; }  // road at y = 0
  } w;
  w.roadEverywhere = false;  // only -2 < y < 2 is road
  w.heading = 270;
  w.me = {0, 1.5f, 30};      // you near the edge: straight back on your side a spot can miss the road
  w.wp = {3000, 0, 0};
  for (float x = 40; x <= 3000; x += 40) w.gps.push_back({x, 0, 30});
  Race r(w, {.opponents = 3});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  REQUIRE(w.cars.size() == 3);
  for (auto& [c, at] : w.cars) CHECK(w.onRoad(at));
}

TEST_CASE("teleport to a route's start: you face along the road there, its direction your way") {
  struct W : FakeWorld {
    bool roadNode(Vec3 n, Vec3& o, float& h) override { o = n; h = 90; return true; }  // the road runs west-east
  } w;
  w.stored = {{"Route 1 (0.7 km)", {{0, 0, 30}, {40, 25, 30}, {400, 0, 30}}}};  // started recording mid-bend
  w.me = {2000, 2000, 30};
  w.canTeleport = true;
  Race r(w);
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);  // Route 1
  w.press(r, RaceWorld::kEnter, 1.1);
  CHECK(w.teleHeading == doctest::Approx(270));  // east along the road, not the bend's 32 degrees off it
}

TEST_CASE("race line: a pass gets a car in its lane (oncoming traffic) - it gives up and goes back onto its line") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 3});
  int ai = laneRace(w, r);
  w.speed[ai] = 24; w.mySpeed = 22;  // it's quicker
  double t = 4.2;
  float x = 0;
  for (int i = 0; i < 80; i++) { x += 2; w.me = {x, 0, 30}; w.cars[ai] = {x - 10, 0, 30}; r.tick(t += 0.1); }
  REQUIRE(std::fabs(w.dest[ai].y) > 3.f);  // out beside you
  w.carsEverywhere = true;                 // a car coming the other way in that lane
  for (int i = 0; i < 40; i++) { x += 2; w.me = {x, 0, 30}; w.cars[ai] = {x - 10, 0, 30}; r.tick(t += 0.1); }
  CHECK(std::fabs(w.dest[ai].y) < 0.1f);   // back in behind you
}

TEST_CASE("race line: right behind you and unable to pass, it holds back to your speed instead of pushing you") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
  int ai = laneRace(w, r);
  w.carsEverywhere = true;  // no room to pass
  w.speed[ai] = 24; w.mySpeed = 15;
  double t = 4.2;
  float x = 0;
  for (int i = 0; i < 60; i++) { x += 2; w.me = {x, 0, 30}; w.cars[ai] = {x - 7, 0, 30}; r.tick(t += 0.1); }
  CHECK(w.cruise[ai] <= 15.f);
  for (int i = 0; i < 30; i++) { x += 2; w.me = {x, 0, 30}; w.cars[ai] = {x - 60, 0, 30}; r.tick(t += 0.1); }
  CHECK(w.cruise[ai] > 15.f);  // dropped back: its own pace again
}

TEST_CASE("race: opponents go a little slower where the course leaves the road (you're on loose ground there)") {
  auto cruiseAt = [](bool offroad) {
    struct W : FakeWorld {
      bool off = false;
      bool roadNode(Vec3 n, Vec3& o, float& h) override { o = off ? Vec3{n.x + 200, n.y, n.z} : n; h = 270; return true; }
    } w;
    w.off = offroad;
    Race r(w, {.opponents = 1, .difficulty = 1});
    int ai = laneRace(w, r);
    w.speed[ai] = 20; w.mySpeed = 20;
    double t = 4.2;
    for (float x = 0; x < 200; x += 2) { w.me = {x - 30, 0, 30}; w.cars[ai] = {x, 0, 30}; r.tick(t += 0.1); }
    return w.cruise[ai];
  };
  CHECK(cruiseAt(true) < 0.9f * cruiseAt(false));
}

// narrow roads (round 20): one lane each way - opponents use the whole road (its centre), back in for traffic
struct RoadW : FakeWorld {
  int lanes = 2;
  float centreY = 1.75f;  // the road's centre line, left of the course line (which runs in the right-hand lane)
  bool roadInfo(Vec3 n, Vec3& centre, int& l) override { centre = {n.x, centreY, n.z}; l = lanes; return true; }
};

TEST_CASE("narrow road: opponents drive the middle of a one-lane-each-way road, and may cross its centre line") {
  for (int lanes : {2, 4}) {
    RoadW w; w.lanes = lanes;
    Race r(w, {.opponents = 1, .difficulty = 0});
    int ai = laneRace(w, r);
    w.speed[ai] = 20; w.mySpeed = 20;
    double t = 4.2;
    for (float x = 0; x < 200; x += 2) { w.me = {x - 60, 0, 30}; w.cars[ai] = {x, 0, 30}; r.tick(t += 0.1); }
    if (lanes == 2) {
      CHECK(w.dest[ai].y == doctest::Approx(1.75f).epsilon(0.1));  // on the centre line
      CHECK((w.styles[ai] & 512) != 0);                               // GTA lets it over the line
    } else {
      CHECK(w.dest[ai].y == doctest::Approx(0));                      // a wide road: its own lane
    }
  }
}

TEST_CASE("traffic off (F6 Traffic 0): above easy, opponents use the whole road on wide roads too (round 25)") {
  // round 25: "racing with traffic off is maybe even more fun ... they still only use the right lane, that's fine
  // for easy but anything above that should use the full road with traffic off"
  auto run = [](int difficulty, bool noTraffic) {
    RoadW w; w.lanes = 4; w.centreY = 3.5f;  // two lanes each way, the course in the right-hand one
    Race r(w, {.opponents = 1, .difficulty = difficulty});
    r.options().noTraffic = noTraffic;
    int ai = laneRace(w, r);
    w.speed[ai] = 20; w.mySpeed = 20;
    double t = 4.2;
    for (float x = 0; x < 200; x += 2) { w.me = {x - 60, 0, 30}; w.cars[ai] = {x, 0, 30}; r.tick(t += 0.1); }
    return std::make_pair(w.dest[ai].y, (w.styles[ai] & 512) != 0);
  };
  auto [medY, medWrongWay] = run(1, true);
  CHECK(medY > 2.f);   // over towards the middle of the road
  CHECK(medWrongWay);  // GTA lets it over the centre line
  auto [easyY, easyWrongWay] = run(0, true);
  CHECK(easyY == doctest::Approx(0));  // easy keeps its lane
  CHECK_FALSE(easyWrongWay);
  auto [trafficY, trafficWrongWay] = run(1, false);
  CHECK(trafficY == doctest::Approx(0));  // with traffic: its lane, as before
  CHECK_FALSE(trafficWrongWay);
}

TEST_CASE("traffic off, above easy: on a straight it drives its line across the road itself, before a bend GTA's road again (round 26)") {
  // round 26: "with traffic off they swerve on the other road, but stick to their own" - the line was in the middle
  // of the road, but GTA's road-following keeps a car in its lane until it's nearly there. On a straight it's now
  // driven straight to its line's next point; before a bend or a junction GTA's own road-following again.
  auto run = [](int difficulty, bool noTraffic, bool bend) {
    RoadW w; w.lanes = 4; w.centreY = 3.5f;
    Race r(w, {.opponents = 1, .difficulty = difficulty});
    r.options().noTraffic = noTraffic;
    w.heading = 270;
    if (bend) {  // east 400 m, then left (north)
      w.wp = {400, 2600, 0};
      for (float x = 40; x <= 400; x += 40) w.gps.push_back({x, 0, 30});
      for (float y = 40; y <= 2600; y += 40) w.gps.push_back({400, y, 30});
    } else {
      w.wp = {3000, 0, 0};
      for (float x = 40; x <= 3000; x += 40) w.gps.push_back({x, 0, 30});
    }
    w.press(r, RaceWorld::kRace, 1);
    w.press(r, RaceWorld::kEnter, 1.1);
    r.tick(4.2);
    int ai = w.cars.begin()->first;
    w.speed[ai] = 20; w.mySpeed = 20;
    double t = 4.2;
    for (float x = 0; x < (bend ? 350.f : 200.f); x += 2) { w.me = {x - 60, 0, 30}; w.cars[ai] = {x, 0, 30}; r.tick(t += 0.1); }
    return (w.styles[ai] & kIgnoreRoads) != 0;
  };
  CHECK(run(1, true, false));         // medium, no traffic, a straight: its own line
  CHECK(run(3, true, false));
  CHECK_FALSE(run(1, true, true));    // 50 m before the corner: GTA's road-following
  CHECK_FALSE(run(1, false, false));  // with traffic: GTA's lane, as before
  CHECK_FALSE(run(0, true, false));   // easy: its lane
}

TEST_CASE("narrow road: a car coming the other way - it moves back into its own lane for a moment") {
  RoadW w;
  Race r(w, {.opponents = 1, .difficulty = 0});
  int ai = laneRace(w, r);
  w.speed[ai] = 20; w.mySpeed = 20;
  double t = 4.2;
  float x = 0;
  for (; x < 200; x += 2) { w.me = {x - 60, 0, 30}; w.cars[ai] = {x, 0, 30}; r.tick(t += 0.1); }
  REQUIRE(w.dest[ai].y > 1.5f);
  w.carsEverywhere = true;  // oncoming
  for (int i = 0; i < 30; i++, x += 2) { w.me = {x - 60, 0, 30}; w.cars[ai] = {x, 0, 30}; r.tick(t += 0.1); }
  CHECK(w.dest[ai].y == doctest::Approx(0).epsilon(0.05));  // its own lane
  w.carsEverywhere = false;
  for (int i = 0; i < 60; i++, x += 2) { w.me = {x - 60, 0, 30}; w.cars[ai] = {x, 0, 30}; r.tick(t += 0.1); }
  CHECK(w.dest[ai].y > 1.5f);  // the road's clear again: back to the middle
}

// traffic (spec 2026-12-02-race-traffic-design.md): opponents see GTA's cars and things on their line ahead
struct TrafficRun {
  FakeWorld& w;
  Race& r;
  int ai;
  double t = 4.2;
  float x = 0, v = 25;  // the opponent: where along the road (east) and how fast (m/s)
  float maxY = 0;       // the furthest its line went sideways
  Vec3 you{80, 0, 0};   // where you are from it (ahead, left)
  float yOff = 0;       // the opponent this far left of its line (on the starting grid, after a crash)
  // n frames of 0.1 s: it drives on at v (or the speed it's told, if slower) towards its line, every thing moves on
  // at its velocity, you far ahead (nobody to pass or defend against)
  void run(int n) {
    for (int i = 0; i < n; i++) {
      float sp = w.cruise.count(ai) ? std::min(v, w.cruise[ai]) : v;
      x += sp * 0.1f;
      for (auto& o : w.things) { o.pos.x += o.vel.x * 0.1f; o.pos.y += o.vel.y * 0.1f; }
      w.cars[ai] = {x, w.dest[ai].y + yOff, 30};
      w.speed[ai] = sp;
      w.me = {x + you.x, you.y, 30};
      r.tick(t += 0.1);
      maxY = std::max(maxY, std::fabs(w.dest[ai].y));
    }
  }
};

TEST_CASE("traffic: a slower car ahead on its line - it goes round in a free lane before reaching it, then back") {
  for (bool moving : {true, false}) {  // traffic, and a parked car
    CAPTURE(moving);
    FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
    TrafficRun run{w, r, laneRace(w, r)};
    w.mySpeed = 20;
    run.run(35);  // the race lines start 3 s after GO
    w.things = {{900, {run.x + 45, 0, 30}, {moving ? 8.f : 0.f, 0, 0}, 1.f}};
    // until it's alongside the car: out beside it by then
    while (w.things[0].pos.x - run.x > 0) {
      run.run(1);
      REQUIRE(run.t < 30);
    }
    CHECK(std::fabs(w.dest[run.ai].y) > 2.5f);
    run.run(40);  // well past it
    CHECK(std::fabs(w.dest[run.ai].y) < 0.3f);  // back on its line
  }
}

TEST_CASE("traffic: no way round (a narrow street) - it follows the car at its speed, and goes on once it's gone") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);  // the race lines start 3 s after GO
  w.roadEverywhere = false;  // only |y| < 2 is road: no lane beside it
  w.things = {{900, {run.x + 25, 0, 30}, {10, 0, 0}, 1.f}};
  run.run(20);
  CHECK(w.cruise[run.ai] <= 9.5f);  // its speed, a little slower
  CHECK(run.maxY < 0.5f);           // not off the road round it
  w.things.clear();                 // it turned off
  run.run(3);
  CHECK(w.cruise[run.ai] > 15.f);   // its own pace again
}

TEST_CASE("traffic: a car coming the other way in the lane beside it - it waits behind, then goes round") {
  struct W : FakeWorld {
    bool onRoad(Vec3 p) override { return p.y > -2.f && p.y < 6.f; }  // its lane and the other way's (left)
  } w;
  Race r(w, {.opponents = 1, .difficulty = 0});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);  // the race lines start 3 s after GO
  w.things = {{900, {run.x + 25, 0, 30}, {8, 0, 0}, 1.f},       // slow, in its lane
              {901, {run.x + 90, 3.5f, 30}, {-20, 0, 0}, 1.f}};  // coming the other way in the left lane
  run.run(10);
  CHECK(run.maxY < 0.5f);           // not out into the oncoming car
  CHECK(w.cruise[run.ai] <= 7.5f);  // following the slow one
  run.run(45);                      // the oncoming car went by
  CHECK(std::fabs(w.dest[run.ai].y) > 2.5f);  // round it now (left)
}

TEST_CASE("traffic: an object in the road is gone round too; one on the pavement isn't in the way") {
  for (float y : {0.f, 5.f}) {
    CAPTURE(y);
    FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
    TrafficRun run{w, r, laneRace(w, r)};
    run.run(35);  // the race lines start 3 s after GO
    w.things = {{900, {run.x + 40, y, 30}, {0, 0, 0}, 0.4f}};  // a bin, still
    run.run(25);
    if (y == 0) CHECK(run.maxY > 1.5f);
    else CHECK(run.maxY < 0.3f);
  }
}

TEST_CASE("traffic: its own race's cars (and itself) in GTA's list aren't traffic") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);  // the race lines start 3 s after GO
  w.things = {{run.ai, {run.x + 30, 0, 30}, {0, 0, 0}, 1.f}};  // GTA's list has the race's own cars too
  run.run(20);
  CHECK(run.maxY < 0.3f);
  CHECK(w.cruise[run.ai] > 15.f);
}

TEST_CASE("traffic: behind something standing still with no way round - it creeps on (GTA steers round), never stops") {
  // 2 Dec: "they sometimes stop for no reason" - waiting behind a parked car or a queue at the lights
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);  // the race lines start 3 s after GO
  w.roadEverywhere = false;
  run.v = 0;
  w.things = {{900, {run.x + 8, 0, 30}, {0, 0, 0}, 1.f}};
  run.run(10);
  CHECK(w.cruise[run.ai] >= 3.f);  // slow, but going
  CHECK(w.cruise[run.ai] <= 6.f);
  run.run(60);
  CHECK(w.cruise[run.ai] > 6.f);  // after 6 s left to GTA's AI and the stuck rules
}

TEST_CASE("the results panel has no backslash in it (GTA's text stops at one: the rest never showed)") {
  FakeWorld w; Race r(w, {.opponents = 1});
  w.keys = {RaceWorld::kRace}; r.tick(1);
  w.keys = {RaceWorld::kEnter}; r.tick(1.1);
  r.tick(4.2);  // GO
  int a = w.cars.begin()->first;
  w.cars[a] = {1000, 0, 30};  // it finishes
  r.tick(30);
  w.me = {1003, 5, 30};       // and you
  r.tick(40);
  r.tick(41);
  REQUIRE(r.state() == Race::State::Results);
  w.styled.clear();
  r.tick(42);
  bool closes = false;
  for (auto& s : w.styled) {
    CHECK(s.find('\\') == std::string::npos);
    closes = closes || s.find("closes") != std::string::npos;
  }
  CHECK(closes);
}

TEST_CASE("an opponent turned round in the street: turned back onto its path, not left to find another way") {
  // round 22: "sometimes when being turned around in the street resulting in different path finding"
  for (bool seen : {true, false}) {
    CAPTURE(seen);
    FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
    TrafficRun run{w, r, laneRace(w, r)};
    run.run(70);  // well into the race
    int ai = run.ai;
    if (!seen) w.hidden.insert(ai);
    w.fwd[ai] = {-1, 0, 0};  // spun round: facing back the way it came
    w.styles.erase(ai);
    w.moved.clear();
    run.v = 8;
    for (int i = 0; i < 25; i++) { run.x -= 1.6f; run.run(1); }  // going the wrong way
    if (seen) CHECK((w.styles[ai] & kIgnoreRoads) != 0);  // straight back to its path (a U-turn there)
    else CHECK(w.moved.count(ai) == 1);                   // out of sight: put back on its path
    w.fwd[ai] = {1, 0, 0};  // the right way again
    w.styles.erase(ai);
    run.run(10);
    if (seen && w.styles.count(ai)) CHECK((w.styles[ai] & kIgnoreRoads) == 0);  // along the roads again
  }
}

TEST_CASE("traffic: out overtaking when a car comes the other way - back in behind the slow one, never a stop") {
  // round 22: "races still stop when oncoming traffic comes past a group that wants to overtake"
  struct W : FakeWorld {
    bool onRoad(Vec3 p) override { return p.y > -2.f && p.y < 6.f; }  // its lane and the other way's (left)
  } w;
  Race r(w, {.opponents = 1, .difficulty = 0});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);  // the race lines start 3 s after GO
  w.things = {{900, {run.x + 30, 0, 30}, {10, 0, 0}, 1.f}};  // slow, in its lane: it goes out round it
  run.run(10);
  REQUIRE(std::fabs(w.dest[run.ai].y) > 1.f);
  w.things.push_back({901, {run.x + 45, 3.5f, 30}, {-20, 0, 0}, 1.f});  // then one comes the other way in that lane
  float slowest = 1e9f, inmost = 1e9f;
  for (int i = 0; i < 25; i++) {
    run.run(1);
    slowest = std::min(slowest, w.cruise[run.ai]);
    if (w.things[1].pos.x > run.x) inmost = std::min(inmost, std::fabs(w.dest[run.ai].y));  // while it's coming
  }
  CHECK(slowest >= 7.f);  // never stopped for it
  CHECK(inmost < 1.5f);   // back in its own lane behind the slow one before it passed (and out again after)
  CHECK(slowest <= 10.5f);  // ... at the slow one's speed while going back in, not into the back of it (round 23)
}

TEST_CASE("a slower opponent ahead on its line with no way past: it follows it instead of running into it (round 23)") {
  FakeWorld w; Race r(w, {.opponents = 2, .difficulty = 0});
  laneRace(w, r);
  auto it = w.cars.begin();
  int a = it->first, b = (++it)->first;
  w.roadEverywhere = false;  // a narrow street: no passing
  double t = 4.2;
  float x = 0, xb = 15;
  for (int i = 0; i < 40; i++) {  // 4 s: the race lines on
    float va = w.cruise.count(a) ? std::min(25.f, w.cruise[a]) : 25.f;
    x += va * 0.1f; xb += 10 * 0.1f;
    if (xb - x < 6) x = xb - 6;  // (it would be in its boot)
    w.cars[a] = {x, 0, 30}; w.speed[a] = va;
    w.cars[b] = {xb, 0, 30}; w.speed[b] = 10;
    w.me = {x + 200, 0, 30};
    r.tick(t += 0.1);
  }
  CHECK(w.cruise[a] <= 10.f);  // at the slower one's speed
}

// two opponents driven side by side along the narrow test street for n frames of 0.1 s, each at its speed or the one
// it's told if slower
struct PairRun {
  FakeWorld& w;
  Race& r;
  int a, b;
  double t = 4.2;
  float xa = 0, xb = 0, ya = 0, yb = 0, va = 15, vb = 15;
  void run(int n) {
    for (int i = 0; i < n; i++) {
      float sa = w.cruise.count(a) ? std::min(va, w.cruise[a]) : va;
      float sb = w.cruise.count(b) ? std::min(vb, w.cruise[b]) : vb;
      xa += sa * 0.1f; xb += sb * 0.1f;
      w.cars[a] = {xa, ya, 30}; w.speed[a] = sa;
      w.cars[b] = {xb, yb, 30}; w.speed[b] = sb;
      w.me = {std::max(xa, xb) + 200, 0, 30};
      r.tick(t += 0.1);
    }
  }
};

TEST_CASE("two opponents level and touching: exactly one gives way, the other goes on at its pace (round 24)") {
  // round 24: they slowed down for each other (both, in turns) and still hit each other
  FakeWorld w; Race r(w, {.opponents = 2, .difficulty = 0});
  laneRace(w, r);
  auto it = w.cars.begin();
  PairRun p{w, r, it->first, std::next(it)->first};
  w.roadEverywhere = false;  // a narrow street: no passing
  p.ya = 0; p.yb = 1.8f;     // side by side, overlapping
  p.xb = 0.5f;
  p.run(45);  // the race lines start 3 s after GO
  float ca = w.cruise.count(p.a) ? w.cruise[p.a] : 99, cb = w.cruise.count(p.b) ? w.cruise[p.b] : 99;
  CAPTURE(ca); CAPTURE(cb);
  CHECK(((ca <= 14.5f) != (cb <= 14.5f)));      // one of them waits, not both, not neither
  p.run(40);
  CHECK(std::fabs(p.xa - p.xb) > 3.f);          // then they're no longer level
  CHECK(std::max(p.xa, p.xb) >= 8.5f * 15 - 0.01f);  // the one going first never slowed
}

TEST_CASE("two opponents, one ahead and slower: only the one behind waits; the one ahead never slows for it") {
  FakeWorld w; Race r(w, {.opponents = 2, .difficulty = 0});
  laneRace(w, r);
  auto it = w.cars.begin();
  PairRun p{w, r, it->first, std::next(it)->first};
  w.roadEverywhere = false;
  p.xb = 20; p.va = 20; p.vb = 12;
  float slowestB = 99;
  for (int i = 0; i < 40; i++) {
    p.run(1);
    if (w.cruise.count(p.b)) slowestB = std::min(slowestB, w.cruise[p.b]);
    if (p.xb - p.xa < 6) p.xa = p.xb - 6;  // (it would be in its boot)
  }
  CHECK(w.cruise[p.a] <= 12.f);  // behind: at its speed
  CHECK(slowestB > 12.5f);       // ahead: never held up by the one behind
}

TEST_CASE("traffic: behind a car crawling along (a jam) - its speed, not the creep that would run into it (review)") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);  // the race lines start 3 s after GO
  w.roadEverywhere = false;
  w.things = {{900, {run.x + 20, 0, 30}, {1.5f, 0, 0}, 1.f}};  // 5 km/h
  run.run(10);
  CHECK(w.cruise[run.ai] <= 1.5f);
}

TEST_CASE("traffic: a car on its line but not where it actually is (beside it on the grid) isn't in its way") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);  // the race lines start 3 s after GO
  w.roadEverywhere = false;
  run.yOff = 3.5f;  // it's a lane to the left of its line
  w.things = {{900, {run.x + 25, 0, 30}, {8, 0, 0}, 1.f}};
  run.run(15);
  CHECK(w.cruise[run.ai] > 15.f);  // not following a car it isn't behind
}

TEST_CASE("traffic: F6's race director info says what each opponent does about traffic") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0, .directorInfo = true});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);  // the race lines start 3 s after GO
  w.things = {{900, {run.x + 40, 0, 30}, {8, 0, 0}, 1.f}};
  w.texts.clear();
  run.run(3);
  CHECK(w.shown("traffic"));
}

TEST_CASE("traffic: following a slow car that keeps going - it stays behind it (no giving up), new orders too") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);
  w.roadEverywhere = false;
  w.things = {{900, {run.x + 25, 0, 30}, {10, 0, 0}, 1.f}};
  run.run(120);  // 12 s behind it, past several path points (each a new drive order)
  CHECK(w.cruise[run.ai] <= 9.5f);
  CHECK(w.driveSpeed[run.ai] <= 9.5f);  // a new order doesn't put its own pace back
  CHECK(w.things[0].pos.x > run.x);     // still behind it
}

TEST_CASE("traffic: no going round into you - you're in the lane beside it") {
  struct W : FakeWorld {
    bool onRoad(Vec3 p) override { return p.y > -2.f && p.y < 6.f; }  // its lane and the one on the left
  } w;
  Race r(w, {.opponents = 1, .difficulty = 0});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);
  w.things = {{900, {run.x + 40, 0, 30}, {0, 0, 0}, 1.f}};  // a parked car on its line
  run.you = {2, 3.5f, 0};  // you, alongside it on its left (and quicker: not being passed)
  w.mySpeed = 30;
  run.run(25);
  CHECK(run.maxY < 0.5f);
  CHECK(w.cruise[run.ai] <= 6.f);  // it creeps up behind the parked car instead
}

TEST_CASE("traffic: a stopped car far ahead on a road with no way round - it slows in time, not 1 s before") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);
  w.roadEverywhere = false;
  w.things = {{900, {run.x + 60, 0, 30}, {0, 0, 0}, 1.f}};
  run.run(1);
  CHECK(w.cruise[run.ai] <= 6.f);  // 60 m at 25 m/s: braking now
}

TEST_CASE("traffic: a car it gave up on (stopped for good) counts again once it drives on") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
  TrafficRun run{w, r, laneRace(w, r)};
  run.run(35);
  w.roadEverywhere = false;
  run.v = 0;
  w.things = {{900, {run.x + 8, 0, 30}, {0, 0, 0}, 1.f}};
  run.run(70);
  REQUIRE(w.cruise[run.ai] > 5.f);  // given up on
  w.things[0].vel = {9, 0, 0};      // it drives off ...
  run.run(30);
  run.v = 25;                       // ... and it catches up with it
  run.run(10);
  CHECK(w.cruise[run.ai] <= 8.5f);  // following it again
}

// drift tracks (spec 2026-12-01-drift-tracks-design.md)
TEST_CASE("race menu: a drift track says so on its route line and the menu turns orange (2 Dec)") {
  FakeWorld w; Race r(w);
  Route race{"Docks", {{0, 0, 30}, {400, 0, 30}}};
  Route drift{"Docks", {{0, 0, 30}, {400, 0, 30}}};  // the same name: only the kind tells them apart
  drift.drift = true;
  w.stored = {race, drift};
  w.press(r, RaceWorld::kRace, 1);
  w.texts.clear(); w.boxColours.clear();
  w.press(r, RaceWorld::kRight, 1.1);  // the race route
  CHECK(w.inPanel("Race route"));
  CHECK(w.boxColours.count({210, 55, 55}));
  CHECK_FALSE(w.boxColours.count({235, 120, 20}));
  w.texts.clear(); w.styled.clear(); w.boxColours.clear();
  w.press(r, RaceWorld::kRight, 1.2);  // the drift track
  CHECK(w.inPanel("Drift track"));
  CHECK(w.boxColours.count({235, 120, 20}));
  CHECK_FALSE(w.boxColours.count({210, 55, 55}));
}

TEST_CASE("drift track: saved with its zones next to the routes; old lines are routes") {
  Route d{"Drift track 3 (1.2 km)", {{0, 0, 30}, {50, 0, 30}, {100, 0, 30}, {150, 0, 30}}};
  d.drift = true;
  d.zones = {{1, 2}, {2, 3}};
  Route plain{"Route 1 (0.7 km)", {{0, 0, 30}, {400, 0, 30}}};
  auto back = routesFromText(routesToText({plain, d}));
  REQUIRE(back.size() == 2);
  CHECK_FALSE(back[0].drift);
  CHECK(back[0].zones.empty());
  CHECK(back[1].drift);
  CHECK(back[1].name == "Drift track 3 (1.2 km)");
  REQUIRE(back[1].zones.size() == 2);
  CHECK(back[1].zones[0] == std::pair<size_t, size_t>{1, 2});
  CHECK(back[1].zones[1] == std::pair<size_t, size_t>{2, 3});
  Route none = d;
  none.zones.clear();  // a drift track without zones is still one
  CHECK(routesFromText(routesToText({none}))[0].drift);
}

TEST_CASE("drift track: recorded by driving it; Up starts and ends a zone, Enter saves (an open zone ends there)") {
  FakeWorld w; Race r(w, {.recordSpacing = 150});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kLeft, 1.1);  // waypoint -> record a new route
  w.press(r, RaceWorld::kLeft, 1.15); // -> record a new drift track
  CHECK(w.shown("record a new drift track"));
  w.press(r, RaceWorld::kEnter, 1.2);
  REQUIRE(r.state() == Race::State::Recording);
  double t = 2;
  auto drive = [&](float from, float to) { for (float x = from; x <= to; x += 10) { w.me = {x, 0, 30}; r.tick(t += 0.1); } };
  drive(0, 300);
  w.press(r, RaceWorld::kUp, t += 0.1);    // zone 1 starts
  drive(310, 500);
  w.texts.clear();
  w.press(r, RaceWorld::kUp, t += 0.1);    // ... and ends
  CHECK(w.shown("RECORDING DRIFT TRACK"));
  // the keys on a line of their own under it (2 Dec: all on one line it ran off the header)
  for (auto& s : w.texts) if (s.find("RECORDING") != std::string::npos) CHECK(s.find("Enter") == std::string::npos);
  CHECK(w.shown("Up: zone start/end"));
  drive(510, 700);
  w.press(r, RaceWorld::kUp, t += 0.1);    // zone 2 starts, left open
  drive(710, 1000);
  w.press(r, RaceWorld::kEnter, t += 0.1); // the finish
  REQUIRE(w.stored.size() == 1);
  const Route& d = w.stored[0];
  CHECK(d.drift);
  CHECK(d.name.find("Drift track 1 (1.0 km)") == 0);
  REQUIRE(d.zones.size() == 2);
  CHECK(d.pts[d.zones[0].first].x == doctest::Approx(300).epsilon(0.05));
  CHECK(d.pts[d.zones[0].second].x == doctest::Approx(500).epsilon(0.05));
  CHECK(d.pts[d.zones[1].first].x == doctest::Approx(700).epsilon(0.05));
  CHECK(d.pts[d.zones[1].second].x == doctest::Approx(1000).epsilon(0.05));
}

TEST_CASE("drift track: a run start to finish - no opponents, x2 in its zones, the best per track and AC car kept") {
  FakeWorld w;
  Route d{"Drift track 1 (1.0 km)", {}};
  for (float x = 0; x <= 1000; x += 100) d.pts.push_back({x, 0, 30});
  d.drift = true;
  d.zones = {{3, 5}};  // 300 to 500 m
  w.stored = {d};
  w.heading = 270;
  Race r(w, {.opponents = 3});
  r.setCar("ks_bmw_m1");
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);  // the drift track
  w.texts.clear();
  r.tick(1.07);
  CHECK(w.shown("drift track"));
  CHECK_FALSE(w.shown("Opponents"));    // no opponents line for a drift track
  w.press(r, RaceWorld::kEnter, 1.1);
  CHECK(w.cars.empty());                // nobody to race
  double t = 1.1, feed = 500;           // the drift counter's total + combo, from main
  for (int i = 0; i < 80 && !r.driftRunning(); i++) { r.driftFeed(feed); r.tick(t += 0.1); }
  REQUIRE(r.driftRunning());
  bool inZone = false, outsideX1 = true;
  for (float x = 0; x <= 1000 && r.driftRunning(); x += 10) {
    w.me = {x, 0, 30};
    feed += 100;  // drifting all the way
    r.driftFeed(feed);
    w.texts.clear();
    r.tick(t += 0.1);
    if (x >= 320 && x <= 480) inZone = inZone || (r.driftBonus() == 2 && w.shown("DRIFT ZONE x2"));
    if ((x < 280 || x > 530) && r.driftRunning()) outsideX1 = outsideX1 && r.driftBonus() == 1;
  }
  CHECK(inZone);
  CHECK(outsideX1);
  CHECK_FALSE(r.driftRunning());
  CHECK(r.state() == Race::State::Results);
  CHECK(w.shown("NEW BEST"));
  CHECK(w.inPanel("NEW BEST"));  // the drift results in the menus' style too
  REQUIRE(w.driftBestText.find("Drift track 1 (1.0 km) @ ks_bmw_m1|") == 0);
  double best = std::atof(w.driftBestText.substr(w.driftBestText.find('|') + 1).c_str());
  CHECK(best > 9000);  // ~100 a step from GO to the finish
  CHECK(best < 10200);
}

TEST_CASE("drift track: the map dots follow you even drifting wide in a zone, and show only the stretch ahead (round 26)") {
  // round 26: "minimap is good for races, but not for drift". A drift track's points are 2 m apart in its zones and
  // you drift wide of them; the races' way of finding your place (the next 25 points, 30 m near) lost you there
  // and the dots stopped coming. And a drift track winds round itself: 2 km of dots ahead lay all over it.
  FakeWorld w;
  Route d{"Drift track 1 (1.0 km)", {}};
  for (float x = 0; x < 100; x += 20) d.pts.push_back({x, 0, 30});
  size_t z0 = d.pts.size();
  for (float x = 100; x < 700; x += 2) d.pts.push_back({x, 0, 30});  // the zone: a point every 2 m
  size_t z1 = d.pts.size() - 1;
  for (float x = 700; x <= 1500; x += 20) d.pts.push_back({x, 0, 30});
  d.drift = true;
  d.zones = {{z0, z1}};
  w.stored = {d};
  w.heading = 270;
  Race r(w, {.opponents = 0});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);
  w.press(r, RaceWorld::kEnter, 1.1);
  double t = 1.1, feed = 500;
  for (int i = 0; i < 80 && !r.driftRunning(); i++) { r.driftFeed(feed); r.tick(t += 0.1); }
  REQUIRE(r.driftRunning());
  REQUIRE_FALSE(w.lines.empty());
  CHECK(w.lines.back().back().x < 900);  // the stretch ahead, not 2 km of it
  for (float x = 0; x <= 600; x += 0.5f) {
    w.me = {x, (x > 300 && x < 420) ? 35.f : 0.f, 30};  // wide of the line for 120 m
    r.tick(t += 0.01);
  }
  REQUIRE(r.driftRunning());
  REQUIRE_FALSE(w.lines.back().empty());
  CHECK(w.lines.back().front().x > 560);  // drawn again from near you
  CHECK(w.lines.back().back().x > 1000);  // and further on as you go
}

TEST_CASE("drift track: map dots you've passed go soon, also with the points far apart (25 Dec)") {
  // the user's own tracks have a point every 30-40 m: drawn again every 5 points, dots stayed 150 m behind you
  FakeWorld w;
  Route d{"Drift track 1 (1.6 km)", {}};
  for (float x = 0; x <= 1600; x += 40) d.pts.push_back({x, 0, 30});
  d.drift = true;
  d.zones = {{5, 8}};
  w.stored = {d};
  w.heading = 270;
  Race r(w, {.opponents = 0});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);
  w.press(r, RaceWorld::kEnter, 1.1);
  double t = 1.1;
  for (int i = 0; i < 80 && !r.driftRunning(); i++) { r.driftFeed(500); r.tick(t += 0.1); }
  REQUIRE(r.driftRunning());
  float behind = 0, ahead = 1e9f, gap = 0;
  for (float x = 1; x <= 950; x += 0.5f) {
    w.me = {x, 0, 30};
    r.tick(t += 0.01);
    REQUIRE_FALSE(w.lines.back().empty());
    behind = std::max(behind, x - w.lines.back().front().x);
    gap = std::max(gap, w.lines.back().front().x - x);
    ahead = std::min(ahead, w.lines.back().back().x - x);
  }
  CHECK(behind <= 65);  // passed ones go
  CHECK(gap <= 20);     // the next one shows
  CHECK(ahead >= 500);
}

TEST_CASE("drift track: renaming or deleting it takes its best scores along") {
  FakeWorld w;
  Route d{"Drift track 1 (1.0 km)", {{0, 0, 30}, {500, 0, 30}, {1000, 0, 30}}};
  d.drift = true;
  w.stored = {d};
  w.driftBestText = "Drift track 1 (1.0 km) @ ks_bmw_m1|5000\n";
  w.hasKeyboard = true;
  Race r(w);
  w.press(r, RaceWorld::kRace, 1);      // loads routes and bests
  w.press(r, RaceWorld::kRight, 1.05);  // the drift track
  w.press(r, RaceWorld::kUp, 1.1);      // up from the top: Delete ...
  w.press(r, RaceWorld::kUp, 1.15);     // ... and Rename above it
  REQUIRE(w.shown("Rename this route"));
  w.kbStatus = 0;
  w.press(r, RaceWorld::kEnter, 1.2);
  w.kbStatus = 1;
  w.kbText = "Hills";
  r.tick(1.4);
  CHECK(w.driftBestText == "Hills @ ks_bmw_m1|5000\n");
  w.press(r, RaceWorld::kDown, 1.5);    // Delete
  w.press(r, RaceWorld::kEnter, 1.6);
  w.press(r, RaceWorld::kEnter, 1.7);
  CHECK(w.stored.empty());
  CHECK(w.driftBestText.empty());
}

// review fixes (round 20 + drift tracks)
TEST_CASE("race line: the car being passed (or you, close by) doesn't count as traffic in the moved line") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 3});
  int ai = laneRace(w, r);
  w.carsBlock = true;  // spaceFree sees the cars: you and the opponent
  w.speed[ai] = 24; w.mySpeed = 22;
  double t = 4.2;
  float x = 0;
  for (int i = 0; i < 80; i++) { x += 2; w.me = {x, 0, 30}; w.cars[ai] = {x - 10, w.dest[ai].y * 0.5f, 30}; r.tick(t += 0.1); }
  CHECK(std::fabs(w.dest[ai].y) == doctest::Approx(3.5f).epsilon(0.1));  // the pass went on
}

TEST_CASE("narrow road: an opponent following another one in the middle doesn't take it for oncoming traffic") {
  RoadW w;
  w.carsBlock = true;
  Race r(w, {.opponents = 2, .difficulty = 0});
  int a = laneRace(w, r);
  int b = (++w.cars.begin())->first;
  w.speed[a] = w.speed[b] = 20; w.mySpeed = 20;
  double t = 4.2;
  for (float x = 0; x < 300; x += 2) {
    w.me = {x - 80, 0, 30};
    w.cars[a] = {x, w.dest[a].y, 30};
    w.cars[b] = {x - 12, w.dest[b].y, 30};
    r.tick(t += 0.1);
  }
  CHECK(w.dest[b].y > 1.5f);  // the middle, not its own lane
}

TEST_CASE("narrow road: what a race found about the roads isn't kept for the next race") {
  RoadW w;
  Race r(w, {.opponents = 1, .difficulty = 0});
  int ai = laneRace(w, r);
  w.speed[ai] = 20; w.mySpeed = 20;
  double t = 4.2;
  for (float x = 0; x < 200; x += 2) { w.me = {x - 60, 0, 30}; w.cars[ai] = {x, 0, 30}; r.tick(t += 0.1); }
  REQUIRE(w.dest[ai].y > 1.5f);
  w.press(r, RaceWorld::kRace, t += 0.1);  // cancel
  w.lanes = 4;                             // the same course, now a wide road
  w.cars.clear(); w.dest.clear();
  w.press(r, RaceWorld::kRace, t += 0.1);
  w.press(r, RaceWorld::kEnter, t += 0.1);
  r.tick(t += 3.2);
  int ai2 = w.cars.begin()->first;
  w.speed[ai2] = 20;
  for (float x = 0; x < 200; x += 2) { w.me = {x - 60, 0, 30}; w.cars[ai2] = {x, 0, 30}; r.tick(t += 0.1); }
  CHECK(w.dest[ai2].y == doctest::Approx(0));
}

TEST_CASE("grid: two places that move onto the same bit of road don't put two cars in one spot") {
  struct W : FakeWorld {
    bool roadNode(Vec3, Vec3& o, float& h) override { o = {-20, 0, 30}; h = 270; return true; }  // one node only
  } w;
  w.roadEverywhere = false;
  w.heading = 270;
  w.me = {0, 1.5f, 30};
  w.wp = {3000, 0, 0};
  for (float x = 40; x <= 3000; x += 40) w.gps.push_back({x, 0, 30});
  Race r(w, {.opponents = 5});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  std::vector<Vec3> at;
  for (auto& [c, p] : w.cars) at.push_back(p);
  for (size_t i = 0; i < at.size(); i++)
    for (size_t j = i + 1; j < at.size(); j++) CHECK(std::hypot(at[i].x - at[j].x, at[i].y - at[j].y) > 2.5f);
}

TEST_CASE("grid: a place that moves onto the road never lands right in front of you (round 25)") {
  // round 25: "opponents can spawn in front of you" - a place off the road moved to GTA's nearest road point, and
  // that was 3 m in front of your car (only a car's centre within 2.5 m counted as taken)
  struct W : FakeWorld {
    bool onRoad(Vec3 q) override { return q.x > -1.f && q.x < 4.f && std::fabs(q.y) < 2.f; }  // only around you
    bool roadNode(Vec3, Vec3& o, float& h) override { o = {3, 0, 30}; h = 270; return true; }  // 3 m in front of you
  } w;
  w.heading = 270;  // facing +x
  w.me = {0, 0, 30};
  w.wp = {3000, 0, 0};
  for (float x = 40; x <= 3000; x += 40) w.gps.push_back({x, 0, 30});
  Race r(w, {.opponents = 2});
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kEnter, 1.1);
  REQUIRE(w.cars.size() == 2);
  for (auto& [c, at] : w.cars) {
    bool inYourWay = std::fabs(at.y) < 2.8f && at.x > -6.f && at.x < 6.f;  // a car's length ahead or behind
    CHECK_FALSE(inYourWay);
  }
}

TEST_CASE("race line: holding back behind you stays on while it's there (no on-off), and not while it passes") {
  FakeWorld w; Race r(w, {.opponents = 1, .difficulty = 0});
  int ai = laneRace(w, r);
  w.carsEverywhere = true;
  w.speed[ai] = 24; w.mySpeed = 15;
  double t = 4.2;
  float x = 0;
  for (int i = 0; i < 60; i++) { x += 2; w.me = {x, 0, 30}; w.cars[ai] = {x - 7, 0, 30}; r.tick(t += 0.1); }
  REQUIRE(w.cruise[ai] <= 15.f);
  w.speed[ai] = 14.5f;  // slowed down below you: still held, not let go and held again
  for (int i = 0; i < 5; i++) { x += 2; w.me = {x, 0, 30}; w.cars[ai] = {x - 7, 0, 30}; r.tick(t += 0.1); }
  CHECK(w.cruise[ai] <= 15.f);
}

TEST_CASE("drift track: the x2 zone is exactly where you marked it, measured along the track you drove") {
  FakeWorld w;
  Route d{"Drift track 1 (1.0 km)", {}};
  for (float x = 0; x <= 1000; x += 100) d.pts.push_back({x, 0, 30});
  d.drift = true;
  d.zones = {{3, 5}};
  w.stored = {d};
  w.heading = 270;
  Race r(w);
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);
  w.press(r, RaceWorld::kEnter, 1.1);
  double t = 1.1;
  for (int i = 0; i < 80 && !r.driftRunning(); i++) r.tick(t += 0.1);
  REQUIRE(r.driftRunning());
  bool ok = true;
  for (float x = 0; x <= 900; x += 10) {
    w.me = {x, 0, 30};
    r.tick(t += 0.1);
    double want = x >= 300 && x <= 500 ? 2 : 1;
    if (std::fabs(x - 300) > 4 && std::fabs(x - 500) > 4 && r.driftBonus() != want) ok = false;
  }
  CHECK(ok);
}

// the zone editor and zone widths (spec 2026-12-02-drift-zone-editor-design.md)
TEST_CASE("drift zones keep their widths in the routes file; older lines get the default 14 m") {
  Route d{"Drift track 1 (1.0 km)", {{0, 0, 30}, {100, 0, 30}, {200, 0, 30}, {300, 0, 30}}};
  d.drift = true;
  d.zones = {{1, 2}, {2, 3}};
  d.widths = {8, 20};
  auto back = routesFromText(routesToText({d}));
  REQUIRE(back.size() == 1);
  REQUIRE(back[0].widths.size() == 2);
  CHECK(back[0].widths[0] == doctest::Approx(8));
  CHECK(back[0].widths[1] == doctest::Approx(20));
  auto old = routesFromText("Old|0,0,30;100,0,30;200,0,30|drift:1-2\n");
  REQUIRE(old.size() == 1);
  REQUIRE(old[0].widths.size() == 1);
  CHECK(old[0].widths[0] == doctest::Approx(14));
}

static Race* driftRun(FakeWorld& w, Route d, double& t) {
  w.stored = {d};
  w.heading = 270;
  Race* r = new Race(w);
  w.press(*r, RaceWorld::kRace, 1);
  w.press(*r, RaceWorld::kRight, 1.05);
  w.press(*r, RaceWorld::kEnter, 1.1);
  t = 1.1;
  for (int i = 0; i < 80 && !r->driftRunning(); i++) r->tick(t += 0.1);
  return r;
}

TEST_CASE("drift zone width: x2 only within half its width of the track's line") {
  FakeWorld w;
  Route d{"Drift track 1 (1.0 km)", {}};
  for (float x = 0; x <= 1000; x += 100) d.pts.push_back({x, 0, 30});
  d.drift = true;
  d.zones = {{3, 5}};
  d.widths = {6};
  double t;
  std::unique_ptr<Race> r(driftRun(w, d, t));
  REQUIRE(r->driftRunning());
  for (float x = 0; x <= 350; x += 10) { w.me = {x, 0, 30}; r->tick(t += 0.1); }
  CHECK(r->driftBonus() == 2);
  w.me = {360, 2.5f, 30}; r->tick(t += 0.1);
  CHECK(r->driftBonus() == 2);   // 2.5 m off the line: inside its 6 m
  w.me = {370, 4.f, 30}; r->tick(t += 0.1);
  CHECK(r->driftBonus() == 1);   // 4 m off: outside
}

TEST_CASE("recording a drift track: Left/Right while in a zone make it narrower or wider") {
  FakeWorld w; Race r(w);
  w.heading = 270;
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kLeft, 1.1);
  w.press(r, RaceWorld::kLeft, 1.15);  // record a new drift track
  w.press(r, RaceWorld::kEnter, 1.2);
  REQUIRE(r.state() == Race::State::Recording);
  double t = 2;
  for (float x = 0; x <= 300; x += 10) { w.me = {x, 0, 30}; r.tick(t += 0.1); }
  w.press(r, RaceWorld::kUp, t += 0.1);
  w.press(r, RaceWorld::kRight, t += 0.1);
  w.press(r, RaceWorld::kRight, t += 0.1);  // 14 -> 18 m
  w.texts.clear();
  r.tick(t += 0.1);
  CHECK(w.shown("18 m wide"));
  for (float x = 310; x <= 500; x += 10) { w.me = {x, 0, 30}; r.tick(t += 0.1); }
  w.press(r, RaceWorld::kUp, t += 0.1);
  for (float x = 510; x <= 700; x += 10) { w.me = {x, 0, 30}; r.tick(t += 0.1); }
  w.press(r, RaceWorld::kEnter, t += 0.1);
  REQUIRE(w.stored.size() == 1);
  REQUIRE(w.stored[0].widths.size() == 1);
  CHECK(w.stored[0].widths[0] == doctest::Approx(18));
}

TEST_CASE("zone editor: Up in a zone removes it, Up-Up marks a new one exactly there, Left/Right its width, Enter saves") {
  FakeWorld w;
  Route d{"Docks drift", {}};
  for (float x = 0; x <= 1000; x += 100) d.pts.push_back({x, 0, 30});
  d.drift = true;
  d.zones = {{3, 5}, {7, 8}};  // 300-500 m and 700-800 m
  d.widths = {14, 14};
  w.stored = {d};
  w.heading = 270;
  w.me = {0, 0, 30};
  Race r(w);
  double t = 1;
  w.press(r, RaceWorld::kRace, t);
  w.press(r, RaceWorld::kRight, t += 0.05);
  CHECK(w.inPanel("Edit its zones"));
  // down to "Edit its zones" (right under the track) and Enter
  w.press(r, RaceWorld::kDown, t += 0.05);
  w.styled.clear();
  r.tick(t += 0.05);
  REQUIRE(w.inPanel("Edit its zones"));
  w.press(r, RaceWorld::kEnter, t += 0.05);
  REQUIRE(r.state() == Race::State::EditingZones);
  CHECK_FALSE(w.lines.empty());  // the track on the minimap
  auto at = [&](float x, float y = 0) { w.me = {x, y, 30}; r.tick(t += 0.1); };
  at(350);
  w.press(r, RaceWorld::kUp, t += 0.1);       // inside the first zone: removed
  at(120);
  w.press(r, RaceWorld::kUp, t += 0.1);       // a new zone from 120 m ...
  w.press(r, RaceWorld::kLeft, t += 0.1);     // ... 12 m wide
  at(260);
  w.press(r, RaceWorld::kUp, t += 0.1);       // ... to 260 m
  w.press(r, RaceWorld::kEnter, t += 0.1);    // saved
  CHECK(r.state() == Race::State::Idle);
  REQUIRE(w.stored.size() == 1);
  const Route& e = w.stored[0];
  REQUIRE(e.zones.size() == 2);
  REQUIRE(e.widths.size() == 2);
  // the new one where it was pressed, the 700-800 m one untouched
  bool newOne = false, oldOne = false;
  for (size_t i = 0; i < e.zones.size(); i++) {
    float a = e.pts[e.zones[i].first].x, b = e.pts[e.zones[i].second].x;
    if (std::fabs(a - 120) < 1 && std::fabs(b - 260) < 1 && e.widths[i] == doctest::Approx(12)) newOne = true;
    if (std::fabs(a - 700) < 1 && std::fabs(b - 800) < 1 && e.widths[i] == doctest::Approx(14)) oldOne = true;
  }
  CHECK(newOne);
  CHECK(oldOne);
  for (auto& p : e.pts) CHECK(std::fabs(p.y) < 0.01f);  // points put into the line, on it: same shape
}

TEST_CASE("zone editor: F11 cancels - the zones stay as they were") {
  FakeWorld w;
  Route d{"Docks drift", {}};
  for (float x = 0; x <= 1000; x += 100) d.pts.push_back({x, 0, 30});
  d.drift = true;
  d.zones = {{3, 5}};
  d.widths = {14};
  w.stored = {d};
  w.heading = 270;
  Race r(w);
  double t = 1;
  w.press(r, RaceWorld::kRace, t);
  w.press(r, RaceWorld::kRight, t += 0.05);
  w.press(r, RaceWorld::kDown, t += 0.05);
  w.press(r, RaceWorld::kEnter, t += 0.05);
  REQUIRE(r.state() == Race::State::EditingZones);
  w.me = {350, 0, 30}; r.tick(t += 0.1);
  w.press(r, RaceWorld::kUp, t += 0.1);       // removed ...
  w.press(r, RaceWorld::kRace, t += 0.1);     // ... but cancelled
  CHECK(r.state() == Race::State::Idle);
  REQUIRE(w.stored.size() == 1);
  CHECK(w.stored[0].zones.size() == 1);
  CHECK(w.stored[0].pts.size() == 11);
}

TEST_CASE("drift track: a score that would come out below zero (the counter reset meanwhile) counts as 0") {
  FakeWorld w;
  Route d{"Drift track 1 (1.0 km)", {{0, 0, 30}, {500, 0, 30}, {1000, 0, 30}}};
  d.drift = true;
  w.stored = {d};
  w.heading = 270;
  Race r(w);
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);
  w.press(r, RaceWorld::kEnter, 1.1);
  double t = 1.1;
  for (int i = 0; i < 80 && !r.driftRunning(); i++) { r.driftFeed(50000); r.tick(t += 0.1); }
  for (float x = 0; x <= 1000 && r.driftRunning(); x += 10) { w.me = {x, 0, 30}; r.driftFeed(100); r.tick(t += 0.1); }
  CHECK(w.driftBestText.find("|0") != std::string::npos);
}

TEST_CASE("pursuit: a PIT - lines up beside your rear corner, then turns into it, without GTA's swerving round you") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 4;
  double t = 0;
  driveEastFollowed(w, p, t, 50);
  int car = w.copIds[0];
  w.dest.erase(car);
  for (int i = 0; i < 12; i++) {  // it right behind you, a little to your left
    w.me.x += 2;
    for (auto& [c, pos] : w.cars) pos = {w.me.x - 40, 0, 30};
    w.cars[car] = {w.me.x - 8, 1, 30};
    t += 0.1; p.tick(t, w.stars);
  }
  REQUIRE(w.dest.count(car));
  // first: beside your rear corner (a car's width over, level with you - led by where you'll be)
  CHECK(std::fabs(w.dest[car].x - w.me.x) < 4.f);
  CHECK(std::fabs(w.dest[car].y) > 1.5f);
  CHECK((w.styles[car] & 4) == 0);  // no "swerve round other cars": it means to touch you
  float side = w.dest[car].y > 0 ? 1.f : -1.f;
  for (int i = 0; i < 4; i++) {     // it got there: alongside your rear quarter
    w.me.x += 2;
    w.cars[car] = {w.me.x - 1.5f, side * 2.2f, 30};
    t += 0.1; p.tick(t, w.stars);
  }
  CHECK(w.dest[car].x > w.me.x + 2.f);             // then: turns in, ahead of your rear ...
  CHECK(std::fabs(w.dest[car].y) < 1.f);           // ... onto your line - the PIT
}

TEST_CASE("pursuit: a PIT car that got ahead of your rear corner never drives back to it (review 2 Dec)") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 4;
  double t = 0;
  driveEastFollowed(w, p, t, 50);
  int car = w.copIds[0];
  for (int i = 0; i < 12; i++) {  // lining up a PIT from behind you
    w.me.x += 2;
    for (auto& [c, pos] : w.cars) pos = {w.me.x - 40, 0, 30};
    w.cars[car] = {w.me.x - 8, 1, 30};
    t += 0.1; p.tick(t, w.stars);
  }
  REQUIRE(w.dest.count(car));
  float side = w.dest[car].y > 0 ? 1.f : -1.f;
  w.mySpeed = 5;                  // you braked hard: it's beside your front wheel now, past your rear corner
  w.cars[car] = {w.me.x + 2.5f, side * 2.2f, 30};
  int chasedBefore = w.chased[car];
  for (int i = 0; i < 6; i++) {
    w.dest.erase(car);
    t += 0.1; p.tick(t, w.stars);
    if (w.dest.count(car)) CHECK(w.dest[car].x > w.cars[car].x);  // never a point behind itself
  }
  CHECK((w.dest.count(car) == 0 || w.dest[car].x > w.cars[car].x || w.chased[car] > chasedBefore));
}

TEST_CASE("pursuit: stopped at a roadblock with them beside you - busted, not them moved away (review 2 Dec)") {
  FakeWorld w; Pursuit p(w, {.heat = false});
  w.heading = 270; w.stars = 3;
  double t = 0;
  driveEastFollowed(w, p, t, 400);
  w.stars = 4;
  driveEastFollowed(w, p, t, 310);
  REQUIRE(w.blocks.size() == 1);
  FakeWorld::Block b = w.blocks.begin()->second;
  w.me = {b.at.x - 2, 0, 30};    // you crashed into it and stopped
  w.mySpeed = 0;
  for (auto& [c, pos] : w.cars) { pos = {b.at.x - 6, 3, 30}; w.speed[c] = 0; }  // they pull up beside you
  w.moved.clear();
  for (int i = 0; i < 80 && w.stars != 0; i++) { t += 0.1; p.tick(t, w.stars); }
  CHECK(w.moved.empty());
  CHECK(w.stars == 0);           // busted
}

TEST_CASE("drift track: its zones show on the road - a gate at each end and a dotted line along it") {
  FakeWorld w;
  Route d{"Drift track 1 (1.0 km)", {}};
  for (float x = 0; x <= 1000; x += 100) d.pts.push_back({x, 0, 30});
  d.drift = true;
  d.zones = {{3, 5}};  // 300 to 500 m
  w.stored = {d};
  w.heading = 270;
  Race r(w);
  w.press(r, RaceWorld::kRace, 1);
  w.press(r, RaceWorld::kRight, 1.05);
  w.press(r, RaceWorld::kEnter, 1.1);
  double t = 1.1;
  for (int i = 0; i < 80 && !r.driftRunning(); i++) r.tick(t += 0.1);
  w.me = {320, 0, 30};  // in it: all of it within sight
  w.zoneMarks.clear();
  r.tick(t += 0.1);
  int gates = 0, dots = 0;
  bool inside = true;
  for (auto& [at, gate] : w.zoneMarks) {
    (gate ? gates : dots)++;
    // gates across the track at its ends, dots along both edges of its 14 m (2 Dec: zones have a width)
    inside = inside && at.x >= 299 && at.x <= 501 && (gate ? std::fabs(at.y) < 0.1f : std::fabs(std::fabs(at.y) - 7) < 0.1f);
  }
  for (float s : w.gateSizes) CHECK(s == doctest::Approx(14));
  CHECK(gates == 2);
  CHECK(dots >= 50);  // every ~6 m over its 200 m, along both its edges
  CHECK(inside);
}

TEST_CASE("key names: every key the settings file knows has a name that reads back as the same key") {
  int named = 0;
  for (int code = 1; code < 256; code++) {
    std::string n = keyName(code);
    if (n.empty()) continue;
    named++;
    CHECK(keyCode(n) == code);
  }
  CHECK(named == 24 + 26 + 10 + 10 + 14);  // F1-F24, letters, digits, numpad, and the named ones
  CHECK(keyName(0x77) == "F8");
  CHECK(keyName(0x23) == "END");
  CHECK(keyName(0x0D) == "ENTER");
  CHECK(keyName(0x1B) == "");  // Esc can't be chosen
  CHECK(keyName(0x10) == "");  // nor Shift (Shift + the link key is its own thing)
}

namespace {
// a menu with two key lines, open on the first of them
struct KeyMenu {
  FakeWorld w;
  std::map<std::string, std::string> saved;
  int link = 0x77, reset = 0x78, linkSet = 0;
  std::string linkName = "F8", resetName = "F9";
  SettingsMenu m{w, [this](const std::string& k, const std::string& v) { saved[k] = v; }};
  double t = 0;
  KeyMenu() {
    SettingsMenu::Entry a, b;
    a.label = "Link"; a.key = "key_link"; a.code = &link; a.text = &linkName; a.act = [this] { linkSet++; };
    b.label = "Back on its wheels"; b.key = "key_reset"; b.code = &reset; b.text = &resetName;
    m.add(a);
    m.add(b);
    m.reserveKey(0x26);  // Up: the menus' own
    w.keys = {RaceWorld::kSettings};
    tick();
  }
  void tick(double dt = 0.02) { w.texts.clear(); m.tick(t += dt, true); }
  void enter() { w.held = 0x0D; w.keys = {RaceWorld::kEnter}; tick(); tick(); w.held = 0; tick(); }  // pressed, let go
  void press(int code) { w.held = code; tick(); tick(); w.held = 0; tick(); }
  bool says(const std::string& what) {
    for (auto& x : w.texts) if (x.find(what) != std::string::npos) return true;
    return false;
  }
};
}  // namespace

TEST_CASE("settings menu: Enter on a key line, then the new key") {
  KeyMenu k;
  CHECK(k.says("F8"));
  k.enter();  // the Enter that started it isn't taken as the new key
  CHECK(k.m.waitingForKey());
  CHECK(k.w.controlsBlocked);  // the key does nothing else in GTA meanwhile
  CHECK(k.says("press a key"));
  k.w.held = 0x23;
  k.tick();
  CHECK(k.link == 0x77);  // not while it's still down: it would link at once
  CHECK(k.m.waitingForKey());
  k.w.held = 0;
  k.tick();
  CHECK(k.link == 0x23);
  CHECK(k.linkName == "END");
  CHECK(k.saved["key_link"] == "END");
  CHECK(k.linkSet == 1);
  CHECK(!k.m.waitingForKey());
  CHECK(k.m.isOpen());
  k.tick();
  CHECK(k.says("END"));
}

TEST_CASE("settings menu: a key that's taken is refused and says by what; the next one is fine") {
  KeyMenu k;
  k.enter();
  k.press(0x78);  // F9: the reset key
  CHECK(k.link == 0x77);
  CHECK(k.saved.empty());
  CHECK(k.m.waitingForKey());
  CHECK(k.says("Back on its wheels"));
  k.press(0x26);  // Up: the menus' own
  CHECK(k.link == 0x77);
  CHECK(k.m.waitingForKey());
  k.press('K');
  CHECK(k.linkName == "K");
  CHECK(!k.m.waitingForKey());
}

TEST_CASE("settings menu: Esc, or waiting too long, keeps the key you had") {
  KeyMenu k;
  k.enter();
  k.press(0x1B);
  CHECK(!k.m.waitingForKey());
  CHECK(k.linkName == "F8");
  k.enter();
  CHECK(k.m.waitingForKey());
  k.tick(11);
  CHECK(!k.m.waitingForKey());
  CHECK(k.link == 0x77);
  CHECK(k.saved.empty());
  k.enter();
  k.press(0x77);  // its own key again: fine, nothing changes
  CHECK(!k.m.waitingForKey());
  CHECK(k.link == 0x77);
}

TEST_CASE("settings menu: Left/Right on a key line change nothing") {
  KeyMenu k;
  k.w.keys = {RaceWorld::kRight};
  k.tick();
  CHECK(!k.m.waitingForKey());
  CHECK(k.linkName == "F8");
}
