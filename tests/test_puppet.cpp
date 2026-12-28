#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "puppet.hpp"
#include "speed_fx.hpp"
#include "car_match.hpp"
#include <map>
#include "measured_steering.hpp"
#include <cmath>
#include <vector>
#include <set>

struct FakeGame : Game {
  bool dead = false;
  int inVehicle = 0;
  int nextHandle = 7;
  std::vector<int> alive;
  Vec3 pos{0, 0, 0};
  bool externalMove = false;
  Vec3 externalPos{0, 0, 0};
  int setPoseCount = 0;
  Pose lastPose{};
  float ground = 0;
  bool hasGround = true;
  bool key = false;
  std::vector<std::string> texts;
  std::string spawnedModel;
  float originH = 0.55f;
  float steer = 99;
  float gas = -1, brake = -1;
  Quat rot{0, 0, 0, 1};
  std::vector<int> prepared, released;

  bool playerDeadOrArrested() override { return dead; }
  int playerVehicle() override { return inVehicle; }
  bool onFoot = false;  // say where you stand (else: unknown, as before)
  Vec3 footPos{};
  float footHeading = 0;
  bool playerOnFoot(Vec3& at, float& h) override { if (!onFoot || inVehicle) return false; at = footPos; h = footHeading; return true; }
  bool indoors = false;
  bool playerIndoors() override { return indoors; }
  std::vector<Vec3> moves;  // you put somewhere on foot
  bool moveWorks = true;    // ... and you're there (out of the building)
  void movePlayer(Vec3 at, float) override { moves.push_back(at); if (moveWorks) { footPos = at; indoors = false; } }
  bool hasNode = false;  // a road node near you
  Vec3 node{};
  float nodeHeading = 0;
  bool roadNear(Vec3, float, Vec3& at, float& h) override { if (!hasNode) return false; at = node; h = nodeHeading; return true; }
  Vec3 takenSpot{1e9f, 0, 0};  // a car stands here
  bool takenAll = false;            // ... cars everywhere
  bool spotFree(Vec3 p, float r) override { return !takenAll && std::hypot(p.x - takenSpot.x, p.y - takenSpot.y) >= r; }
  std::vector<int> left;  // cars left standing as ordinary GTA cars
  void leaveCar(int v) override { left.push_back(v); }
  std::set<std::string> missingModels;  // GTA has no such model
  int spawnVehicle(const std::string& m, Vec3 p, float) override {
    if (missingModels.count(m)) return 0;
    spawnedModel = m; pos = p; alive.push_back(nextHandle); models[nextHandle] = m; spawns++; return nextHandle++;
  }
  std::map<int, std::string> models;  // what each car is
  int spawns = 0;
  bool hasModel(const std::string& m) override { return !missingModels.count(m); }
  bool isModel(int v, const std::string& m) override { auto it = models.find(v); return it != models.end() && it->second == m; }
  void putPlayerIn(int v) override { inVehicle = v; }
  bool exists(int v) override { for (int a : alive) if (a == v) return true; return false; }
  void deleteVehicle(int v) override { std::erase(alive, v); if (inVehicle == v) inVehicle = 0; }
  Vec3 position(int) override { return externalMove ? externalPos : pos; }
  void setPose(int, const Pose& p) override { setPoseCount++; lastPose = p; pos = p.pos; externalMove = false; }
  void disableVehicleControls() override {}
  bool groundZ(Vec3, float& z) override { z = ground; return hasGround; }
  void drawText(float, float, const std::string& t) override { texts.push_back(t); }
  bool linkKeyPressed() override { bool k = key; key = false; return k; }
  bool matchKey = false;  // Shift+F8
  bool linkMatchKeyPressed() override { bool k = matchKey; matchKey = false; return k; }
  float originHeight(int) override { return originH; }
  bool steerAsInput = true;
  bool steerBias = true;
  void setSteer(int, float b, bool asInput, bool useBias) override {
    steer = b; steerAsInput = asInput; steerBias = useBias;
    if (!wheelsFromDirect) drawWheels(b, std::hypot(lastPose.vel.x, lastPose.vel.y) < 1.f);  // follow its input
  }
  void setPedals(int, float g, float b) override { gas = g; brake = b; }
  bool dashWorks = false;
  float dashRev = -2, dashSpeed = -2;
  bool setDashboard(int, float rev, float speed) override { dashRev = rev; dashSpeed = speed; return dashWorks; }
  std::vector<float> engineHits;  // engine damage dealt to your car (5 stars)
  std::vector<std::string> resets;  // every automatic reset logged (why)
  std::vector<std::string> steps;   // the link steps file's lines
  void linkStep(const std::string& what, bool first) override { if (first) steps.clear(); steps.push_back(what); }
  std::string stage;                // the part of the frame running now (for a crash note)
  void setStage(const char* s) override { stage = s; }
  void logReset(const std::string& why, Vec3) override { resets.push_back(why); }
  std::vector<std::string> bumps;  // gta_link_bumps.txt lines
  void logBump(const std::string& line) override { bumps.push_back(line); }
  void damageEngine(int, float amount) override { engineHits.push_back(amount); }
  bool dashFound = true;  // its places in GTA's memory were found (this GTA version is known)
  bool dashboardFound() override { return dashFound; }
  float cap = 0;
  float speedCapKmh(int) override { return cap; }
  float lockRad = 0, direct = -9, gtaGain = 1, raisedTo = 0;
  float steerLock(int) override { return lockRad; }
  bool wheelsFromDirect = false;  // GTA's wheels follow the direct write instead of its steering input
  bool setSteerDirect(int, float share) override {
    direct = share;
    if (wheelsFromDirect && hasWheels) for (int w = 0; w < 2; w++) wheelVals[w][111] = wheelShare * share * lockRad;
    return lockRad > 0;
  }
  // GTA turns its wheels gtaGain x what it's asked (its input and the steer bias adding up: 2)
  float (*gtaCurve)(float) = nullptr;  // GTA's own uneven steering, if set
  float steerNow(int) override {
    if (!(lockRad > 0)) return NAN;
    float s = gtaCurve ? gtaCurve(steer) : steer * gtaGain;
    return std::fmax(-1.f, std::fmin(1.f, s));
  }
  bool setSteerLock(int, float rad) override { raisedTo = lockRad = rad; return true; }
  Quat rotation(int) override { return rot; }
  Vec3 fwd{0, 1, 0};
  Vec3 forward(int) override { return fwd; }
  void prepare(int v) override { prepared.push_back(v); }
  void release(int v) override { released.push_back(v); }
  bool held = false;
  void hold(int, bool on) override { held = on; }
  bool diag = false;
  bool diagKeyPressed() override { bool k = diag; diag = false; return k; }
  std::vector<CarDamage> damageCalls;  // every setCarDamage call
  void setCarDamage(int, CarDamage level) override { damageCalls.push_back(level); }
  std::vector<SpeedFx> fx;  // every speedEffects call
  void speedEffects(const SpeedFx& f) override { fx.push_back(f); }
  bool reset = false;
  bool resetKeyPressed() override { bool k = reset; reset = false; return k; }
  // GTA's wheels (measured steering): one list of 4; the front ones (0, 1) hold share x input x lock in slot 111,
  // every other slot a constant; standing still GTA only updates them if standingUpdates
  bool hasWheels = false, standingUpdates = true, keepWrites = true;
  float wheelShare = 0.6f;
  float wheelVals[4][256] = {};
  int wheelWritesCount[4] = {};
  float lastWrite[4] = {};
  void initWheels() {
    hasWheels = true;
    for (int w = 0; w < 4; w++) for (int k = 0; k < 256; k++) wheelVals[w][k] = 0.01f * k + w;
    for (int w = 0; w < 4; w++) wheelVals[w][111] = 0;
  }
  void drawWheels(float input, bool standing) {  // what GTA does with the steering this frame
    if (!hasWheels || (standing && !standingUpdates)) return;
    for (int w = 0; w < 2; w++) wheelVals[w][111] = wheelShare * input * lockRad;
  }
  int wheelLists(int) override { return hasWheels ? 1 : 0; }
  int wheelCount(int, int) override { return 4; }
  int wheelListOffset(int, int) override { return 0xB40; }
  std::string modelName(int) override { return spawnedModel; }
  int singleReads = 0, blockReads = 0;  // how GTA's wheels are read
  int wheelFloats(int v, int l, int w, float* out, int n) override {
    blockReads++;
    int got = 0;
    for (int k = 0; k < n; k++) { if (!wheelFloat(v, l, w, k, out[k])) break; got++; singleReads--; }
    return got;
  }
  bool wheelFloat(int, int, int w, int k, float& out) override {
    singleReads++;
    if (!hasWheels || w < 0 || w > 3 || k < 0 || k > 255) return false;
    out = wheelVals[w][k];
    return true;
  }
  bool setWheelFloat(int, int, int w, int k, float v) override {
    if (!hasWheels || w < 0 || w > 3 || k < 0 || k > 255) return false;
    wheelWritesCount[w]++;
    lastWrite[w] = v;
    if (keepWrites) wheelVals[w][k] = v;
    return true;
  }
  bool rewind = false;
  bool rewindKeyPressed() override { bool k = rewind; rewind = false; return k; }
  std::string diagnostics(int) override { return "GTA speed 42 km/h"; }
  std::vector<Vec3> holes;
  void logHole(Vec3 p) override { holes.push_back(p); }
  std::vector<std::string> stuck;
  void logStuck(const std::string& l) override { stuck.push_back(l); }
  bool hitPending = false;
  Hit hit{};
  uint32_t gtaBurst = 0, kept = 0;
  uint32_t burstTyres(int) override { return gtaBurst; }
  void syncTyres(int, uint32_t keep) override { kept = keep; gtaBurst &= keep; }
  float factor = 2.2f;
  float massFactor(int) override { return factor; }
  int pushedCar = 0;
  Vec3 pushedDv{};
  float pushedSpin = 0;
  void pushOther(int c, Vec3 dv, float spin) override { pushedCar = c; pushedDv = dv; pushedSpin = spin; }
  bool takeHit(int, Hit& out) override { if (!hitPending) return false; hitPending = false; out = hit; return true; }
  bool shown(const std::string& s) const { for (auto& t : texts) if (t.find(s) != std::string::npos) return true; return false; }
};

static LinkState shm;
static float acSpeed = 88;
static uint32_t acBlown = 0;
static Vec3 acVel{};  // the AC car's velocity (AC space)
static float acTurn = 0;  // which way it points: radians to the left of north (GTA space)
static std::string acTitle, acBrand, acTags;  // the AC car's ui_car.json, as the AC app sends it
static void packText(uint32_t* w, int n, const std::string& t) {
  for (int i = 0; i < n; i++) w[i] = 0;
  for (size_t i = 0; i < t.size() && i < static_cast<size_t>(n) * 4; i++)
    w[i / 4] |= static_cast<uint32_t>(static_cast<unsigned char>(t[i])) << (8 * (i % 4));
}
static void acWrite(Vec3 posAc, float rideHeight = 0, float steerDeg = 0, float lockDeg = 0) {
  LinkState s{};
  packText(s.carTitle, 12, acTitle);
  packText(s.carBrand, 6, acBrand);
  packText(s.carTags, 16, acTags);
  s.magic = LINK_MAGIC; s.version = LINK_VERSION;
  s.pos[0] = posAc.x; s.pos[1] = posAc.y; s.pos[2] = posAc.z;
  s.vel[0] = acVel.x; s.vel[1] = acVel.y; s.vel[2] = acVel.z;
  Vec3 way = gtaToAc({-std::sin(acTurn), std::cos(acTurn), 0});
  s.fwd[0] = way.x; s.fwd[1] = way.y; s.fwd[2] = way.z; s.up[1] = 1;
  s.speedKmh = acSpeed;
  s.tyresBlown = acBlown; s.gear = 4; s.rpm = 4200;
  s.rideHeight = rideHeight;
  s.steerDeg = steerDeg;
  s.steerLockDeg = lockDeg;
  s.teleportAck = shm.teleportAck;  // the app keeps reporting its last teleport
  s.teleportStatus = shm.teleportStatus;
  s.seq = shm.seq;
  seqWrite(&shm, s);
}

TEST_CASE("F8 links: spawns the configured car at AC's position and puts the player in") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  acWrite({100, 30, -200});
  g.key = true;
  p.tick(1.0, &shm);
  REQUIRE(p.linked());
  CHECK(g.spawnedModel == "sultan");
  CHECK(g.inVehicle == 7);
  CHECK(g.pos.x == doctest::Approx(100));
  CHECK(g.pos.y == doctest::Approx(200));
}

TEST_CASE("refuses to link when it can't see AC's data at all") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  g.key = true;
  p.tick(1.0, nullptr);
  CHECK_FALSE(p.linked());
  CHECK(g.shown("can't see"));
}

TEST_CASE("shows why the shared memory couldn't be opened") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  g.key = true;
  p.tick(1.0, nullptr, "Windows error 5");
  CHECK(g.shown("Windows error 5"));
}

TEST_CASE("shows why AC's data was rejected") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  acWrite({0, 30, 0});
  shm.version = 99;
  g.key = true;
  p.tick(1.0, &shm);
  CHECK_FALSE(p.linked());
  CHECK(g.shown("version"));
}

TEST_CASE("refuses to link when AC's data stopped updating, and says so") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  acWrite({0, 30, 0});
  p.tick(1.0, &shm);
  g.key = true;
  p.tick(2.0, &shm);  // seen, but no update for a second
  CHECK_FALSE(p.linked());
  CHECK(g.shown("not updating"));
}

TEST_CASE("follows AC every frame and shows speed and gear") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({5, 30, 0});
  p.tick(1.016, &shm);
  CHECK(g.lastPose.pos.x == doctest::Approx(5));
  CHECK(g.shown("88 km/h"));
  CHECK(g.shown("gear 4"));
}

TEST_CASE("AC stops: car freezes where it was and HUD says so; resumes by itself") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  p.tick(1.5, &shm);  // no new seq for 0.5 s
  CHECK(p.linked());
  CHECK(g.lastPose.vel.x == doctest::Approx(0));
  CHECK(g.lastPose.pos.x == doctest::Approx(0));
  CHECK(g.shown("waiting for Assetto Corsa"));
  acWrite({3, 30, 0});
  g.texts.clear();
  p.tick(1.6, &shm);
  CHECK(g.lastPose.pos.x == doctest::Approx(3));
  CHECK_FALSE(g.shown("waiting"));
}

TEST_CASE("getting out keeps the link: you drive the empty car from AC (remote control); F8 ends it, the car stays") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  g.inVehicle = 0;  // out of the car
  acWrite({5, 30, 0}); p.tick(1.016, &shm);
  CHECK(p.linked());
  CHECK(g.lastPose.pos.x == doctest::Approx(5));  // still following AC
  g.key = true; acWrite({6, 30, 0}); p.tick(1.032, &shm);  // F8 on foot: off
  CHECK_FALSE(p.linked());
  CHECK(g.exists(7));                  // the car stays where it is ...
  CHECK(g.left == std::vector<int>{7});  // ... as an ordinary GTA car
}

TEST_CASE("dying, getting arrested or getting into another car ends the link") {
  for (int which = 0; which < 2; which++) {
    shm = {}; FakeGame g; Puppet p(g, "sultan");
    acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
    if (which == 0) g.dead = true; else { g.alive.push_back(42); g.inVehicle = 42; }
    acWrite({1, 30, 0});
    p.tick(1.016, &shm);
    CHECK_FALSE(p.linked());
  }
}

TEST_CASE("a trainer teleport (car jumps > 20 m by itself) unlinks") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({1, 30, 0}); p.tick(1.016, &shm);
  g.externalMove = true; g.externalPos = {500, 500, 30};
  acWrite({2, 30, 0}); p.tick(1.032, &shm);
  CHECK_FALSE(p.linked());
  CHECK(p.message().find("teleport") != std::string::npos);
}

TEST_CASE("a reset in AC (big jump in AC's own data) does not unlink") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({400, 30, -400}); p.tick(1.016, &shm);
  CHECK(p.linked());
  CHECK(g.lastPose.pos.x == doctest::Approx(400));
}

TEST_CASE("off the generated map shows a warning") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  g.ground = 30;
  acWrite({0, 10, 0}); g.key = true; p.tick(1.0, &shm);  // car at z=10, GTA ground at 30
  acWrite({0, 10, 0}); p.tick(1.016, &shm);
  CHECK(g.shown("Off the map"));
}

TEST_CASE("F8 again unlinks; the car stays as an ordinary GTA car") {
  shm = {}; FakeGame g; Puppet p(g, "sultan");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  g.key = true; acWrite({0, 30, 0}); p.tick(1.016, &shm);
  CHECK_FALSE(p.linked());
  CHECK(g.left == std::vector<int>{7});
}

TEST_CASE("lifts the GTA car by the difference in ride height plus trim") {
  shm = {}; FakeGame g; Puppet p(g, "sultan", {.heightTrim = 0.05f});
  g.originH = 0.55f;
  acWrite({0, 30, 0}, 0.30f); g.key = true; p.tick(1.0, &shm);
  acWrite({1, 30, 0}, 0.30f); p.tick(1.016, &shm);
  CHECK(g.lastPose.pos.z == doctest::Approx(30 + 0.25f + 0.05f));
}

TEST_CASE("without AC ride height only the trim applies") {
  shm = {}; FakeGame g; Puppet p(g, "sultan", {.heightTrim = 0.1f});
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({1, 30, 0}); p.tick(1.016, &shm);
  CHECK(g.lastPose.pos.z == doctest::Approx(30.1f));
}

TEST_CASE("link message shows the height match") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  g.originH = 0.62f;
  acWrite({0, 30, 0}, 0.30f); g.key = true; p.tick(1.0, &shm);
  CHECK(p.message().find("AC 0.30") != std::string::npos);
  CHECK(p.message().find("GTA 0.62") != std::string::npos);
  CHECK(p.message().find("+0.32") != std::string::npos);
}

TEST_CASE("without AC ride height, measures it against GTA's ground at link time") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  g.originH = 0.61f;
  g.ground = 29.85f;  // AC car position is 0.15 m above GTA's road
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  CHECK(p.message().find("AC 0.15") != std::string::npos);
  acWrite({1, 30, 0}); p.tick(1.016, &shm);
  CHECK(g.lastPose.pos.z == doctest::Approx(30 + 0.46f));
}

TEST_CASE("ground measurement ignores silly values") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  g.originH = 0.61f;
  g.ground = 25.0f;  // 5 m below: probably a gap or bridge, don't trust it
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({1, 30, 0}); p.tick(1.016, &shm);
  CHECK(g.lastPose.pos.z == doctest::Approx(30));
}

TEST_CASE("if GTA's ground isn't loaded at link time, keeps trying and lifts once it is") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  g.originH = 0.61f;
  g.hasGround = false;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({0, 30, 0}); p.tick(1.016, &shm);
  CHECK(g.lastPose.pos.z == doctest::Approx(30));  // not measured yet
  g.hasGround = true; g.ground = 29.85f;
  acWrite({0, 30, 0}); p.tick(1.032, &shm);
  acWrite({0, 30, 0}); p.tick(1.048, &shm);
  CHECK(g.lastPose.pos.z == doctest::Approx(30.46f));
  CHECK(p.message().find("lift +0.46") != std::string::npos);
}

// 28 Dec, in GTA (Countach S1, a sloped alley): the height was taken the moment AC put its car down, still dropping
// and tilting onto the slope (0.42 instead of 0.00), and kept: the GTA car was pushed into the road
TEST_CASE("height taken while the AC car still drops onto its wheels: taken again once it has settled") {
  shm = {}; FakeGame g; Puppet p(g, "torero");
  g.originH = 0.49f; g.ground = 30;
  double t = 1.0;
  acWrite({0, 30.42f, 0}); g.key = true; p.tick(t, &shm);
  CHECK(p.message().find("AC 0.42") != std::string::npos);
  for (int i = 1; i <= 25; i++) { acWrite({0, 30.42f * (1 - i / 25.f) + 30.f * (i / 25.f), 0}); p.tick(t += 0.016, &shm); }
  for (int i = 0; i < 40; i++) { acWrite({0, 30, 0}); p.tick(t += 0.016, &shm); }
  CHECK(g.lastPose.pos.z == doctest::Approx(30.49f).epsilon(0.0005));
  CHECK(p.message().find("lift +0.49") != std::string::npos);
}

TEST_CASE("height sent by AC while its wheels still hang: the settled one counts, what the message said besides stays") {
  shm = {}; FakeGame g; Puppet p(g, "nosuchcar");
  g.missingModels = {"nosuchcar"};
  g.originH = 0.55f;
  double t = 1.0;
  acWrite({0, 30, 0}, 0.45f); g.key = true; p.tick(t, &shm);
  for (int i = 1; i <= 10; i++) { acWrite({0, 30, 0}, 0.45f - 0.015f * i); p.tick(t += 0.016, &shm); }
  for (int i = 0; i < 40; i++) { acWrite({0, 30, 0}, 0.30f); p.tick(t += 0.016, &shm); }
  CHECK(g.lastPose.pos.z == doctest::Approx(30.25f).epsilon(0.0005));
  CHECK(p.message().find("lift +0.25") != std::string::npos);
  CHECK(p.message().find("No nosuchcar in this GTA") != std::string::npos);
}

TEST_CASE("height settling while something else is on the screen: that message stays") {
  shm = {}; LinkCommand c{}; FakeGame g; Puppet p(g, "torero");
  g.originH = 0.49f; g.ground = 30;
  double t = 1.0;
  acWrite({0, 30.42f, 0}); g.key = true; p.tick(t, &shm, "", &c);
  g.reset = true;  // F9 right after linking
  acWrite({0, 30, 0}); p.tick(t += 0.016, &shm, "", &c);
  std::string other = p.message();
  REQUIRE(other.find("lift") == std::string::npos);
  for (int i = 0; i < 40; i++) { acWrite({0, 30, 0}); p.tick(t += 0.016, &shm, "", &c); }
  CHECK(p.message() == other);
  CHECK(g.lastPose.pos.z == doctest::Approx(30.49f).epsilon(0.0005));  // the height is right all the same
}

TEST_CASE("height settled: it stays, a kerb or a bump a moment later changes nothing") {
  shm = {}; FakeGame g; Puppet p(g, "torero");
  g.originH = 0.49f; g.ground = 30;
  double t = 1.0;
  acWrite({0, 30, 0}); g.key = true; p.tick(t, &shm);
  for (int i = 0; i < 40; i++) { acWrite({0, 30, 0}); p.tick(t += 0.016, &shm); }
  g.ground = 29.85f;  // beside a kerb
  for (int i = 0; i < 60; i++) { acWrite({0, 30, 0}); p.tick(t += 0.016, &shm); }
  CHECK(g.lastPose.pos.z == doctest::Approx(30.49f).epsilon(0.0005));
}

TEST_CASE("steers the GTA car's wheels from AC's steering (right in AC = right in GTA)") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.steerLead = 0});
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({0, 30, 0}, 0, 225, 450); p.tick(1.016, &shm);  // half lock to the right
  CHECK(g.steer == doctest::Approx(-0.5f));
  acWrite({0, 30, 0}, 0, -900, 450); p.tick(1.032, &shm);  // past full lock left: clamped
  CHECK(g.steer == doctest::Approx(1.0f));
}

TEST_CASE("steer_invert flips the direction; unknown lock uses 450 degrees") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.steerInvert = true, .steerLead = 0});
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({0, 30, 0}, 0, 225, 0); p.tick(1.016, &shm);
  CHECK(g.steer == doctest::Approx(0.5f));
}

TEST_CASE("steer_scale widens or narrows the range, steer_offset moves the centre") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.steerScale = 0.5f, .steerOffset = 0.1f, .steerLead = 0});
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({0, 30, 0}, 0, 225, 450); p.tick(1.016, &shm);  // half right
  CHECK(g.steer == doctest::Approx(-0.25f + 0.1f));
  acWrite({0, 30, 0}, 0, 0, 450); p.tick(1.032, &shm);
  CHECK(g.steer == doctest::Approx(0.1f));
}

struct LayeredGame : FakeGame {
  // ground at 30 (overpass) and at 20 (road under it); probes return the highest ground below the probe point
  bool groundZ(Vec3 p, float& z) override {
    if (p.z >= 30) { z = 30; return true; }
    if (p.z >= 20) { z = 20; return true; }
    return false;
  }
};

TEST_CASE("driving under an overpass is not 'off the map'") {
  shm = {}; LayeredGame g; Puppet p(g, "zr350");
  acWrite({0, 20.3f, 0}); g.key = true; p.tick(1.0, &shm);  // car on the lower road, z 20.3
  acWrite({0, 20.3f, 0}); p.tick(1.016, &shm);
  CHECK_FALSE(g.shown("Off the map"));
}

TEST_CASE("really under the map is still detected") {
  shm = {}; LayeredGame g; Puppet p(g, "zr350");
  acWrite({0, 10, 0}); g.key = true; p.tick(1.0, &shm);  // 10 m below the lowest ground
  acWrite({0, 10, 0}); p.tick(1.016, &shm);
  CHECK(g.shown("Off the map"));
}

TEST_CASE("AC's throttle and brake go to GTA so its engine revs and brake lights work") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  LinkState s = shm; s.gas = 0.7f; s.brake = 0.2f; seqWrite(&shm, s);
  p.tick(1.016, &shm);
  CHECK(g.gas == doctest::Approx(0.7f));
  CHECK(g.brake == doctest::Approx(0.2f));
}

TEST_CASE("GTA's dials get AC's rpm (rev limiter = end of the scale) and speed") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.dashRpmReal = false});
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  LinkState s = shm; s.rpm = 3000; s.rpmLimiter = 6000; s.speedKmh = 72; seqWrite(&shm, s);
  p.tick(1.016, &shm);
  CHECK(g.dashRev == doctest::Approx(0.5f));
  CHECK(g.dashSpeed == doctest::Approx(20.f));
}

TEST_CASE("once GTA's rev needle is ours, GTA's own engine gets no throttle (brake lights still do)") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  g.dashWorks = true;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  LinkState s = shm; s.gas = 0.7f; s.brake = 0.2f; seqWrite(&shm, s);
  p.tick(1.016, &shm);
  p.tick(1.032, &shm);
  CHECK(g.gas == doctest::Approx(0));
  CHECK(g.brake == doctest::Approx(0.2f));
}

TEST_CASE("dials switched off: GTA keeps its own and gets the throttle as before") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.dashRpm = false, .dashSpeed = false});
  g.dashWorks = true;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  LinkState s = shm; s.gas = 0.7f; seqWrite(&shm, s);
  p.tick(1.016, &shm);
  p.tick(1.032, &shm);
  CHECK(g.dashRev < 0);
  CHECK(g.dashSpeed < 0);
  CHECK(g.gas == doctest::Approx(0.7f));
}

static void acWheels(float wheelDeg, float steerDeg) {
  LinkState s = shm; s.wheelAngleDeg = wheelDeg; s.steerDeg = steerDeg; s.steerLockDeg = 450; seqWrite(&shm, s);
}

// the steering held there for half a second (AC's angle is smoothed a little, so one frame isn't all of it)
static double holdWheels(Puppet& p, double t, float wheelDeg, float steerDeg, int frames = 30) {
  for (int i = 0; i < frames; i++) { acWheels(wheelDeg, steerDeg); p.tick(t += 0.016, &shm); }
  return t;
}

TEST_CASE("steering: GTA's wheels at AC's real wheel angle, against GTA's own lock (steer_scale not used)") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.steerScale = 0.5f, .wheelTurn = 1.f});
  g.lockRad = 40 * 0.0174533f;                   // GTA lets this car's wheels turn 40 degrees
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  holdWheels(p, 1.0, 10, 120);                    // AC: wheels 10 degrees right (steering wheel 120)
  CHECK(g.direct == doctest::Approx(-0.25f).epsilon(0.02));  // a quarter of GTA's lock, to the right (the soft end
                                                              // takes a hair off even here)
}

TEST_CASE("steering: AC's wheels turning further than GTA's lock raise GTA's lock (when switched on)") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.steerFullLock = true, .wheelTurn = 1.f, .steerLead = 0});
  g.lockRad = 40 * 0.0174533f;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  holdWheels(p, 1.0, -55, -450);                             // a drift car at full lock to the left
  CHECK(g.raisedTo == doctest::Approx(55 * 0.0174533f).epsilon(0.01));
  CHECK(g.steer == doctest::Approx(1.f));          // GTA's input all the way
  CHECK(g.direct == doctest::Approx(kGtaSteerShare));  // which turns GTA's wheels ~3/4 of its lock
}

TEST_CASE("steering: without GTA's lock or AC's wheel angle, the steering wheel's share x steer_scale as before") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.steerScale = 0.5f, .steerLead = 0});
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWheels(10, 225);
  p.tick(1.016, &shm);
  CHECK(g.direct == doctest::Approx(-9));         // nothing written directly
  CHECK(g.steer == doctest::Approx(-0.25f));      // 225 / 450 x 0.5
  shm = {}; FakeGame g2; Puppet p2(g2, "zr350", {.steerScale = 0.5f, .steerLead = 0});
  g2.lockRad = 0.7f;
  acWrite({0, 30, 0}); g2.key = true; p2.tick(1.0, &shm);
  g2.direct = -9;
  acWheels(-999, 225);                            // old AC app: wheel angle unknown
  p2.tick(1.016, &shm);
  CHECK(g2.direct == doctest::Approx(-9));
  CHECK(g2.steer == doctest::Approx(-0.25f));
}

TEST_CASE("pedals can be switched off") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.pedals = false});
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  LinkState s = shm; s.gas = 0.7f; seqWrite(&shm, s);
  p.tick(1.016, &shm);
  CHECK(g.gas == doctest::Approx(-1));
}

static LinkCommand cmd;
static void acAck(uint32_t id, int32_t status) {
  LinkState s = shm; s.teleportAck = id; s.teleportStatus = status; seqWrite(&shm, s);
}

TEST_CASE("F8 in a GTA car asks AC to move there, then uses that car") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.alive.push_back(42); g.inVehicle = 42; g.pos = {100, 200, 30}; g.ground = 29.5f;
  acWrite({0, 30, 0});
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  CHECK_FALSE(p.linked());
  REQUIRE(cmd.magic == LINK_MAGIC);
  CHECK(cmd.teleportId == 1);
  CHECK(cmd.pos[0] == doctest::Approx(100));     // AC = (gta.x, gta.z, -gta.y), dropped from 1 m above GTA's ground
  CHECK(cmd.pos[1] == doctest::Approx(30.5f));
  CHECK(cmd.pos[2] == doctest::Approx(-200));
  CHECK(cmd.fwd[2] == doctest::Approx(-1));      // facing GTA north = AC -Z
  CHECK(g.shown("moving the Assetto Corsa car"));
  acAck(1, 1); acWrite({100, 30.5f, -200});
  p.tick(1.1, &shm, "", &cmd);
  REQUIRE(p.linked());
  CHECK(g.spawnedModel.empty());                 // didn't spawn: uses the car you were in
  CHECK(g.prepared == std::vector<int>{42});
  g.key = true; acWrite({100, 30.5f, -200}); p.tick(1.2, &shm, "", &cmd);  // F8 again
  CHECK_FALSE(p.linked());
  CHECK(g.released == std::vector<int>{42});
  CHECK(g.exists(42));                           // your car stays
}

TEST_CASE("if AC can't teleport, you keep your car and it is brought to the AC car") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.alive.push_back(42); g.inVehicle = 42; g.pos = {100, 200, 30};
  acWrite({0, 30, 0});
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  acAck(1, -1); acWrite({0, 30, 0});
  p.tick(1.1, &shm, "", &cmd);
  CHECK(p.linked());
  CHECK(g.spawnedModel.empty());   // no new car: you keep the look you picked
  CHECK(g.prepared == std::vector<int>{42});
  CHECK(p.message().find("can't move") != std::string::npos);
}

TEST_CASE("if AC says moved but the AC car isn't there after 3 s, same: keep your car, say why") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.alive.push_back(42); g.inVehicle = 42; g.pos = {100, 200, 30};
  acWrite({0, 30, 0});
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  acAck(1, 1); acWrite({0, 30, 0}); p.tick(2.0, &shm, "", &cmd);  // "moved", but still far away
  CHECK_FALSE(p.linked());
  acWrite({0, 30, 0}); p.tick(4.1, &shm, "", &cmd);
  CHECK(p.linked());
  CHECK(g.spawnedModel.empty());
  CHECK(p.message().find("didn't move") != std::string::npos);
}

TEST_CASE("an AC car already a few metres away doesn't count as having teleported") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.alive.push_back(42); g.inVehicle = 42; g.pos = {6, 0, 30};
  acWrite({0, 30, 0});  // AC car 6 m from your GTA car, before any teleport
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  acAck(1, 1); acWrite({0, 30, 0}); p.tick(1.1, &shm, "", &cmd);
  CHECK_FALSE(p.linked());  // still waiting for the AC car to really arrive
}

TEST_CASE("link message names GTA's version, the script version and build") {
  shm = {}; FakeGame g; PuppetOptions o; o.gameVersion = "1.0.889.22"; Puppet p(g, "zr350", o);
  acWrite({0, 30, 0}, 0.3f); g.key = true; p.tick(1.0, &shm);
  CHECK(p.message().find("[GTA 1.0.889.22, link v") != std::string::npos);
}

TEST_CASE("F7 shows diagnostics while linked") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  g.diag = true; acWrite({0, 30, 0}); g.texts.clear(); p.tick(1.016, &shm);
  CHECK(g.shown("GTA speed 42 km/h"));
  CHECK(g.shown("AC gas"));
  g.diag = true; acWrite({0, 30, 0}); g.texts.clear(); p.tick(1.032, &shm);
  CHECK_FALSE(g.shown("GTA speed"));
}

TEST_CASE("falling through is logged once per fall") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30;
  acWrite({0, 10, 0}); g.key = true; p.tick(1.0, &shm);
  for (int i = 1; i <= 5; i++) { acWrite({float(i), 10, 0}); p.tick(1.0 + i * 0.016, &shm); }
  REQUIRE(g.holes.size() == 1);
  CHECK(g.holes[0].z == doctest::Approx(10));
  acWrite({0, 30.3f, 0}); p.tick(2.0, &shm);       // back on the road (reset)
  acWrite({50, 10, 0}); p.tick(2.1, &shm);         // falls again elsewhere
  CHECK(g.holes.size() == 2);
}

TEST_CASE("F9 puts the AC car back on its wheels at the current spot, facing the way you drove") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.ground = 29.5f;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  acWrite({10, 30, -20}); p.tick(1.016, &shm, "", &cmd);
  g.reset = true; acWrite({10, 30, -20}); p.tick(1.032, &shm, "", &cmd);
  REQUIRE(cmd.teleportId == 1);
  CHECK(cmd.pos[0] == doctest::Approx(10));
  CHECK(cmd.pos[1] == doctest::Approx(30.5f));  // GTA ground + 1 m
  CHECK(cmd.pos[2] == doctest::Approx(-20));
  CHECK(cmd.fwd[1] == doctest::Approx(0));      // level
  CHECK(cmd.fwd[2] == doctest::Approx(-1));
  CHECK(p.linked());
}

TEST_CASE("stuck under the map for over a second resets by itself (unless auto_reset is off)") {
  for (int autoReset = 0; autoReset < 2; autoReset++) {
    shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350", {.autoReset = autoReset == 1});
    g.ground = 30;
    acWrite({0, 10, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
    for (int i = 1; i <= 80; i++) { acWrite({0, 10, 0}); p.tick(1.0 + i * 0.016, &shm, "", &cmd); }
    CHECK(cmd.teleportId == (autoReset ? 1u : 0u));
    if (autoReset) CHECK(cmd.pos[1] == doctest::Approx(31));  // onto the ground above, + 1 m
  }
}

TEST_CASE("crashing into a hillside: the car going into the ground is put back on top at once (round 26)") {
  // round 26: "crashing into them can cause you to fall through. Hitting them with the wheels is fine though" - AC's
  // body went into the slope and dropped through; it was only caught 3 m under, and put back further on
  for (int autoReset = 0; autoReset < 2; autoReset++) {
    shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350", {.autoReset = autoReset == 1});
    g.ground = 30;
    double t = 1.0;
    float z = 0;
    acWrite({0, 30.4f, z}); g.key = true; p.tick(t, &shm, "", &cmd);  // (GTA: the car's middle 0.55 m above the ground)
    for (int i = 0; i < 60; i++) { t += 0.016; z -= 0.4f; acWrite({0, 30.4f, z}); p.tick(t, &shm, "", &cmd); }
    REQUIRE(cmd.teleportId == 0);
    for (int i = 0; i < 4; i++) {  // nose first into it: its middle 0.6 m into the ground
      t += 0.016; z -= 0.4f; acWrite({0, 29.3f, z}); p.tick(t, &shm, "", &cmd);
    }
    CHECK(cmd.teleportId == (autoReset ? 1u : 0u));
    if (autoReset) {
      CHECK(cmd.pos[1] == doctest::Approx(31));  // on top, + 1 m
      CHECK(-cmd.pos[2] == doctest::Approx(-z).epsilon(0.05));  // right where it went in
      REQUIRE(g.resets.size() == 1);
      CHECK(g.resets[0].find("into the ground") != std::string::npos);
    }
  }
}

struct HillGame : FakeGame {  // flat at 30 up to 60 m north, then a mountainside; nothing under it
  float slope = 1.f;
  float at(float y) const { return y < 60 ? 30.f : 30.f + slope * (y - 60); }
  bool groundZ(Vec3 p, float& z) override { z = at(p.y); return p.z >= z; }
};

TEST_CASE("full speed into a mountainside: stopped in front of it, not through it (25 Dec)") {
  for (float slope : {0.7f, 1.f, 3.f, 40.f}) {  // the last one: a cliff
    for (float v : {25.f, 55.f, 80.f}) {
      CAPTURE(slope); CAPTURE(v);
      shm = {}; cmd = {}; HillGame g; g.slope = slope; Puppet p(g, "zr350", {.autoReset = true});
      double t = 1.0;
      float y = -60;
      acWrite({0, 30.4f, -y}); g.key = true; p.tick(t, &shm, "", &cmd);
      double in = -1;
      for (int i = 0; i < 400 && cmd.teleportId == 0; i++) {
        t += 0.016; y += v * 0.016f;
        acWrite({0, 30.4f, -y}); p.tick(t, &shm, "", &cmd);
        if (in < 0 && g.at(y) > 31.4f) in = t;
      }
      REQUIRE(cmd.teleportId == 1);
      CHECK(t - in < 0.1);                      // caught at once
      CHECK(-cmd.pos[2] < 60);                  // in front of it ...
      CHECK(-cmd.pos[2] > 45);                  // ... not far back
      CHECK(cmd.pos[1] == doctest::Approx(31)); // on the ground there
      REQUIRE(g.resets.size() == 1);
      CHECK(g.resets[0].find("mountain") != std::string::npos);
    }
  }
}

TEST_CASE("put back in front of a mountain the car stands still, and falling in again goes further back (25 Dec)") {
  // the resets log: put back at 138 km/h (AC keeps the speed for a reset on the spot), so it drove in again, was put on
  // top inside the mountain, fell through, ...
  shm = {}; cmd = {}; HillGame g; g.slope = 3; Puppet p(g, "zr350", {.autoReset = true});
  double t = 1.0;
  float y = -120;
  acWrite({0, 30.4f, -y}); g.key = true; p.tick(t, &shm, "", &cmd);
  for (int i = 0; i < 600 && cmd.teleportId == 0; i++) {
    CHECK((cmd.options & 2u) == 0u);
    t += 0.016; y += 0.6f; acWrite({0, 30.4f, -y}); p.tick(t, &shm, "", &cmd);
  }
  REQUIRE(cmd.teleportId == 1);
  CHECK((cmd.options & 2u) == 2u);  // held: with the same message that puts it back
  float back = -cmd.pos[2];
  double held = t;
  for (int i = 0; i < 200 && (cmd.options & 2u); i++) { t += 0.016; acWrite({0, 30.4f, -back}); p.tick(t, &shm, "", &cmd); }
  CHECK(t - held > 0.3);
  CHECK(t - held < 1.0);            // and then it's yours again
  CHECK(cmd.teleportId == 1);
  // it ends up deep under the mountain all the same: far back along the road, not on top of the same spot
  for (int i = 0; i < 100 && cmd.teleportId == 1; i++) { t += 0.016; acWrite({0, 22, -64}); p.tick(t, &shm, "", &cmd); }
  REQUIRE(cmd.teleportId == 2);
  CHECK(-cmd.pos[2] < 30);
  CHECK(cmd.pos[1] == doctest::Approx(31));
}

TEST_CASE("a tunnel through a mountain is not driving into it (the road is under the car)") {
  struct Tunnel : HillGame {
    bool groundZ(Vec3 p, float& z) override { z = at(p.y); if (p.z >= z) return true; z = 30; return p.z >= 30; }
  };
  shm = {}; cmd = {}; Tunnel g; Puppet p(g, "zr350", {.autoReset = true});
  double t = 1.0;
  float y = -60;
  acWrite({0, 30.4f, -y}); g.key = true; p.tick(t, &shm, "", &cmd);
  for (int i = 0; i < 300; i++) { t += 0.016; y += 0.8f; acWrite({0, 30.4f, -y}); p.tick(t, &shm, "", &cmd); }
  CHECK(cmd.teleportId == 0);
}

TEST_CASE("a hard landing squashing the car a little into the road isn't going into the ground") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30;
  double t = 1.0;
  float z = 0;
  acWrite({0, 30.4f, z}); g.key = true; p.tick(t, &shm, "", &cmd);
  for (int i = 0; i < 60; i++) { t += 0.016; z -= 0.4f; acWrite({0, 30.4f, z}); p.tick(t, &shm, "", &cmd); }
  for (int i = 0; i < 30; i++) { t += 0.016; z -= 0.4f; acWrite({0, 29.55f, z}); p.tick(t, &shm, "", &cmd); }  // 0.3 m under
  CHECK(cmd.teleportId == 0);
  CHECK(g.resets.empty());
}

TEST_CASE("falling through says where the car was last on the ground (round 26: the mountainsides)") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30;
  double t = 1.0;
  float z = 0;  // AC -z = GTA north
  acWrite({0, 30.4f, z}); g.key = true; p.tick(t, &shm, "", &cmd);
  for (int i = 0; i < 60; i++) { t += 0.016; z -= 0.4f; acWrite({0, 30.4f, z}); p.tick(t, &shm, "", &cmd); }
  float lastNorth = -z;  // the last frame on the ground: GTA y
  float y = 30.4f;
  for (int i = 0; i < 120 && g.resets.empty(); i++) {  // nose first through the ground, still going north
    t += 0.016; z -= 0.4f; y -= 0.25f;
    acWrite({0, y, z}); p.tick(t, &shm, "", &cmd);
  }
  REQUIRE(g.resets.size() == 1);
  const std::string& why = g.resets[0];
  CHECK(why.find("fell through") != std::string::npos);
  auto at = why.find("last on the ground at 0.0, ");
  REQUIRE(at != std::string::npos);
  float north = std::stof(why.substr(at + 27));
  CHECK(north > lastNorth - 0.1f);   // where it went in, not where it was found
  CHECK(north < lastNorth + 1.5f);   // (its middle not under GTA's ground yet)
  INFO(why);
  CHECK(why.find("heading 0") != std::string::npos);
  CHECK(why.find("88 km/h") != std::string::npos);
}

TEST_CASE("F8 in a car sends the GTA car's own heading (here: facing east), level") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.alive.push_back(42); g.inVehicle = 42; g.pos = {100, 200, 30};
  g.fwd = {0.97f, 0, 0.24f};  // east, nose slightly up
  acWrite({0, 30, 0});
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  CHECK(cmd.fwd[0] == doctest::Approx(1).epsilon(0.01));  // GTA east = AC +X
  CHECK(cmd.fwd[1] == doctest::Approx(0));                // level
  CHECK(cmd.fwd[2] == doctest::Approx(0));
}

TEST_CASE("steer_lead feeds GTA where the steering will be, to hide GTA's smoothing") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.steerLead = 0.1f});
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({0, 30, 0}, 0, 0, 450); p.tick(1.0, &shm);
  acWrite({0, 30, 0}, 0, 45, 450); p.tick(1.05, &shm);  // turning right at 900 deg/s
  // now -45/450 = -0.1, plus 0.1 s ahead at -2.0/s = -0.2 more
  CHECK(g.steer == doctest::Approx(-0.3f).epsilon(0.02));
  acWrite({0, 30, 0}, 0, 45, 450); p.tick(1.10, &shm);  // holding still: no lead
  CHECK(g.steer == doctest::Approx(-0.1f).epsilon(0.02));
}

TEST_CASE("sunk into the road and not moving for 1 s resets onto the road (unless auto_reset is off)") {
  for (int autoReset = 0; autoReset < 2; autoReset++) {
    shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350", {.autoReset = autoReset == 1});
    g.ground = 30; acSpeed = 0;
    acWrite({0, 29.6f, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);  // car centre 0.4 m under GTA's road
    for (int i = 1; i <= 70; i++) { acWrite({0, 29.6f, 0}); p.tick(1.0 + i * 0.016, &shm, "", &cmd); }
    CHECK(cmd.teleportId == (autoReset ? 1u : 0u));
    if (autoReset) CHECK(cmd.pos[1] == doctest::Approx(31));  // on top of the road, + 1 m
    // logged with why (round 22: resets "for seemingly no reason")
    if (autoReset) { REQUIRE(g.resets.size() == 1); CHECK(g.resets[0].find("sunk") != std::string::npos); }
    else CHECK(g.resets.empty());
    acSpeed = 88;
  }
}

TEST_CASE("a bump the AC car meets at speed is written down with where GTA's road is") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30; acSpeed = 100;
  float z = 0;  // AC z = -GTA y: driving north
  acVel = {0, 0, -27.8f};
  acWrite({0, 30.5f, z}, 0.5f); g.key = true; p.tick(1.0, &shm, "", &cmd);
  double t = 1.0;
  auto frames = [&](int n, float vUp) {
    for (int i = 0; i < n; i++) {
      t += 1.0 / 60; z -= 27.8f / 60;
      acVel = {0, vUp, -27.8f};
      acWrite({0, 30.5f, z}, 0.5f);
      p.tick(t, &shm, "", &cmd);
    }
  };
  frames(60, 0);
  CHECK(g.bumps.empty());
  frames(3, -1.5f);  // dropped into something
  frames(60, 0);
  REQUIRE(g.bumps.size() == 1);
  CHECK(g.bumps[0].find("100 km/h") != std::string::npos);
  CHECK(g.bumps[0].find("dropped") != std::string::npos);
  CHECK(g.bumps[0].find("GTA's road 0.00 m above AC's") != std::string::npos);  // AC's road where GTA's is
  acVel = {}; acSpeed = 88;
}

TEST_CASE("driving normally on the road is not 'sunk'") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30; acSpeed = 0;
  acWrite({0, 30.4f, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  for (int i = 1; i <= 200; i++) { acWrite({0, 30.4f, 0}); p.tick(1.0 + i * 0.016, &shm, "", &cmd); }
  CHECK(cmd.teleportId == 0u);
  acSpeed = 88;
}

TEST_CASE("a GTA car hitting ours is sent to the AC app as an impulse, scaled by hit_strength") {
  for (float strength : {1.f, 0.5f, 0.f}) {
    shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350", {.hitStrength = strength, .hitSideways = 1.2f});
    acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
    acWrite({0, 30, 0}); p.tick(2.5, &shm, "", nullptr, &hits);  // well after linking
    // we go 10 m/s east into a parked car of our weight: GTA pushed us back to 6 m/s and the other to 4 m/s
    g.hit = {{10, 0, 0}, {6, 0, 0}, {4, 0, 0}, {100, 200, 30}, {-1, 0, 0}, {100, 200, 30}, 1300};
    g.hitPending = true;
    acWrite({0, 30, 0}); p.tick(2.516, &shm, "", nullptr, &hits);
    if (strength == 0) { CHECK(hits.count == 0); continue; }
    REQUIRE(hits.count == 1);
    float m = shm.massKg > 100 ? shm.massKg : 1300;
    // closing 10 m/s, same mass, restitution 0.2: we lose 1.2 * 10 / 2 = 6 m/s; the car faces north, so this hit
    // from the east is sideways: x 1.2
    Vec3 want = gtaToAc({-6.f * 1.2f * m * strength, 0, 0});
    CHECK(hits.impulse[0] == doctest::Approx(want.x));
    CHECK(hits.impulse[1] == doctest::Approx(want.y));
    CHECK(hits.impulse[2] == doctest::Approx(want.z));
    Vec3 at = gtaToAc({100, 200, 30});
    CHECK(hits.point[0] == doctest::Approx(at.x));
    CHECK(hits.point[2] == doctest::Approx(at.z));
    CHECK(hits.seq % 2 == 0);
  }
}

TEST_CASE("a head-on hit: the GTA car takes its new speed at once, not ramming on until AC's answer is back (round 25)") {
  // round 25: "opponents coming towards you have a lot more effect to them than you". AC's answer to a hit takes a
  // few frames to come back; meanwhile the GTA car was driven on at the old speed into the other car - a ram GTA's
  // physics can't slow down, shoving the other car again every frame. Now it goes at the speed after the hit at
  // once, until AC's car has it too.
  shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350");
  acVel = {0, 0, 0};
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
  acWrite({0, 30, 0}); p.tick(2.5, &shm, "", nullptr, &hits);
  // we go 15 m/s north (GTA +y = AC -z) into a car coming the other way at 15 m/s, head-on
  acVel = gtaToAc({0, 15, 0});
  acWrite({0, 30, 0}); p.tick(2.516, &shm, "", nullptr, &hits);
  g.hit = {{0, 15, 0}, {0, 10, 0}, {0, -10, 0}, {0, 2, 30}, {0, -1, 0}, {0, 4.5f, 30}, 1300};
  g.hit.other = 77;
  g.hitPending = true;
  acWrite({0, 30, 0}); p.tick(2.532, &shm, "", nullptr, &hits);
  REQUIRE(hits.count == 1);
  Vec3 dv = acToGta({hits.impulse[0] / 1300.f, hits.impulse[1] / 1300.f, hits.impulse[2] / 1300.f});
  REQUIRE(dv.y < -10.f);  // a big hit backwards
  CHECK(g.lastPose.vel.y == doctest::Approx(15.f + dv.y).epsilon(0.02));  // shown at once
  acWrite({0, 30, 0}); p.tick(2.548, &shm, "", nullptr, &hits);           // AC hasn't got it yet
  CHECK(g.lastPose.vel.y == doctest::Approx(15.f + dv.y).epsilon(0.02));
  acVel = gtaToAc({0, 15.f + dv.y, 0});                                    // now it has
  acWrite({0, 30, 0}); p.tick(2.564, &shm, "", nullptr, &hits);
  CHECK(g.lastPose.vel.y == doctest::Approx(15.f + dv.y).epsilon(0.02));  // AC's own, not twice
  acVel = {0, 0, 0};
}

// AC's car turning at rate rad/s (+ = to the left), standing still or sliding at acVel; hands the puppet one frame
static void turnTick(Puppet& p, HitBlock& hits, double t, float rate) {
  float a = rate * static_cast<float>(t - 2.5);
  acTurn = a;
  acWrite({0, 30, 0});
  p.tick(t, &shm, "", nullptr, &hits);
  acTurn = 0;
}

TEST_CASE("your tail swinging into a car: its own swing counts in the hit (26 Dec: \"it should bounce back\")") {
  // handbrake turn: we slide north and swing round to the right, so our tail goes left, into a car standing there
  float turned[2] = {0, 0};
  for (int swing = 0; swing < 2; swing++) {
    shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350");
    acVel = {0, 0, 0};
    acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
    acVel = gtaToAc({-4, 0, 0});  // sliding left at 4 m/s
    float rate = swing ? -2.3f : 0.f;
    for (int i = 0; i < 6; i++) turnTick(p, hits, 2.5 + i / 60., rate);
    g.hit = {{-4, 0, 0}, {-3, 0, 0}, {0, 0, 0}, {-0.9f, -2.f, 30}, {1, 0, 0}, {0, 0, 30}, 1300};
    g.hit.other = 77;
    g.hit.otherCentre = {-1.8f, -4.f, 30};
    g.hitPending = true;
    turnTick(p, hits, 2.5 + 6 / 60., rate);
    REQUIRE(hits.count == 1);
    Vec3 j = acToGta({hits.impulse[0], hits.impulse[1], hits.impulse[2]}), at = acToGta({hits.point[0], hits.point[1], hits.point[2]});
    turned[swing] = at.x * j.y - at.y * j.x;  // + = turns us to the left, back the other way
    if (swing) {
      // the GTA car stops ramming on with the old swing at once, not when AC's answer is back
      CHECK(g.lastPose.angVel.z > rate + 1.f);
    }
    acVel = {0, 0, 0};
  }
  CHECK(turned[0] > 0);
  CHECK(turned[1] > 1.6f * turned[0]);  // the tail hits at 4 + 2.3 x 2 m/s, not at 4
}

TEST_CASE("a hit's new speed shown ahead of AC ends after a moment even if AC never takes it") {
  shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350");
  acVel = {0, 0, 0};
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
  acWrite({0, 30, 0}); p.tick(2.5, &shm, "", nullptr, &hits);
  acVel = gtaToAc({0, 15, 0});
  g.hit = {{0, 15, 0}, {0, 10, 0}, {0, -10, 0}, {0, 2, 30}, {0, -1, 0}, {0, 4.5f, 30}, 1300};
  g.hit.other = 77;
  g.hitPending = true;
  acWrite({0, 30, 0}); p.tick(2.516, &shm, "", nullptr, &hits);
  REQUIRE(hits.count == 1);
  REQUIRE(g.lastPose.vel.y < 10.f);
  acWrite({0, 30, 0}); p.tick(3.0, &shm, "", nullptr, &hits);  // AC (an old app?) never did
  CHECK(g.lastPose.vel.y == doctest::Approx(15.f));
  acVel = {0, 0, 0};
}

TEST_CASE("a hit on a GTA car is kept for the police chase: which car and how hard (the speed between you)") {
  shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
  acWrite({0, 30, 0}); p.tick(2.5, &shm, "", nullptr, &hits);
  int car = 0;
  float speed = 0;
  CHECK_FALSE(p.takeCarHit(car, speed));
  g.hit = {{20, 0, 0}, {12, 0, 0}, {4, 0, 0}, {100, 200, 30}, {-1, 0, 0}, {100, 200, 30}, 1300};
  g.hit.other = 77;
  g.hitPending = true;
  acWrite({0, 30, 0}); p.tick(2.516, &shm, "", nullptr, &hits);
  REQUIRE(p.takeCarHit(car, speed));
  CHECK(car == 77);
  CHECK(speed == doctest::Approx(16.f));  // 20 m/s into one doing 4
  CHECK_FALSE(p.takeCarHit(car, speed));  // once
}

TEST_CASE("no hits are sent right after linking (the car jumping into place is not a hit)") {
  shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
  g.hit = {{10, 0, 0}, {6, 0, 0}, {4, 0, 0}, {0, 0, 0}, {-1, 0, 0}, {0, 0, 0}, 1300};
  g.hitPending = true;
  acWrite({0, 30, 0}); p.tick(1.016, &shm, "", nullptr, &hits);
  CHECK(hits.count == 0);
}

TEST_CASE("one hit per contact: GTA pressing the cars together again next frame is not a second hit") {
  shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
  acWrite({0, 30, 0}); p.tick(2.5, &shm, "", nullptr, &hits);
  for (int i = 1; i <= 6; i++) {  // 6 frames of contact
    g.hit = {{10, 0, 0}, {6, 0, 0}, {4, 0, 0}, {0, 0, 0}, {-1, 0, 0}, {0, 0, 0}, 1300};
    g.hitPending = true;
    acWrite({0, 30, 0}); p.tick(2.5 + i * 0.016, &shm, "", nullptr, &hits);
  }
  CHECK(hits.count == 1);
}

TEST_CASE("a tyre GTA bursts is blown in AC too; GTA's stays burst while AC's is, and is fixed after AC's repair") {
  shm = {}; cmd = {}; acBlown = 0; FakeGame g; Puppet p(g, "zr350");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  acWrite({0, 30, 0}); p.tick(2.5, &shm, "", &cmd);
  uint32_t tele = cmd.teleportId;
  g.gtaBurst = 4;  // spike strip: rear left
  acWrite({0, 30, 0}); p.tick(2.516, &shm, "", &cmd);
  CHECK(cmd.blowId == 1);
  CHECK(cmd.blowMask == 4u);
  CHECK(cmd.teleportId == tele);  // not a teleport request
  CHECK(g.kept == 4u);            // GTA keeps it burst while AC catches up
  acBlown = 4;                    // AC blew it
  for (int i = 0; i < 10; i++) { acWrite({0, 30, 0}); p.tick(2.6 + i * 0.016, &shm, "", &cmd); }
  CHECK(cmd.blowId == 1);         // asked once
  CHECK(g.gtaBurst == 4u);
  acBlown = 0;                    // repaired in AC
  acWrite({0, 30, 0}); p.tick(3.0, &shm, "", &cmd);
  CHECK(g.gtaBurst == 0u);        // fixed in GTA too
  CHECK(cmd.blowId == 1);         // and not asked again
}

TEST_CASE("one hit never turns you faster than kMostHitSpin (26 Dec: a corner spun you \"a lot, a lot\")") {
  struct Hit { Vec3 shove; float turn; };
  // a car drives into our left side near the tail while we turn at `before` rad/s: that turns us to the left
  auto hit = [](float speed, float before, float spin) {
    shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350", {.hitSpin = spin});
    acVel = {0, 0, 0};
    acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
    for (int i = 0; i < 6; i++) turnTick(p, hits, 2.5 + i / 60., before);
    g.hit = {{0, 0, 0}, {1, 0, 0}, {speed, 0, 0}, {-0.9f, -2.f, 30}, {1, 0, 0}, {0, 0, 30}, 1500};
    g.hit.other = 77;
    g.hit.otherCentre = {-3.2f, -2.f, 30};
    g.hitPending = true;
    turnTick(p, hits, 2.5 + 6 / 60., before);
    REQUIRE(hits.count == 1);
    Vec3 j = acToGta({hits.impulse[0], hits.impulse[1], hits.impulse[2]});
    Vec3 at = acToGta({hits.point[0], hits.point[1], hits.point[2]});
    return Hit{j, (at.x * j.y - at.y * j.x) / (1300 * kYawInertiaPerKg)};
  };
  struct { float speed, before; } runs[] = {{8, 0}, {25, 0}, {40, 0}, {25, 1.5f}, {25, -1.5f}};
  for (auto& r : runs) {
    Hit h = hit(r.speed, r.before, 0.6f), straight = hit(r.speed, r.before, 0);
    CAPTURE(r.speed); CAPTURE(r.before); CAPTURE(h.turn);
    CHECK(h.turn > 0.5f);                                    // it still turns you
    CHECK(r.before + h.turn < kMostHitSpin + 0.05f);         // the two together, not on top of each other
    if (r.speed == 8) CHECK(h.turn < kMostHitSpin - 0.5f);   // an ordinary hit isn't touched
    else CHECK(r.before + h.turn > kMostHitSpin - 0.05f);
    CHECK(h.shove.x == doctest::Approx(straight.shove.x));   // the shove itself stays as it was
    CHECK(h.shove.y == doctest::Approx(straight.shove.y));
  }
}

TEST_CASE("hit_spin moves the hit point towards the car's centre (0 = no spin)") {
  for (float spin : {1.f, 0.5f, 0.f}) {
    shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350", {.hitSpin = spin});
    acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
    acWrite({0, 30, 0}); p.tick(2.5, &shm, "", nullptr, &hits);
    // hit on the rear right: point 0.9 m right, 2 m behind our centre (GTA x right, y forward)
    g.hit = {{10, 0, 0}, {6, 0, 0}, {4, 0, 0}, {100.9f, 198, 30}, {-1, 0, 0}, {100, 200, 30}, 1300};
    g.hitPending = true;
    acWrite({0, 30, 0}); p.tick(2.516, &shm, "", nullptr, &hits);
    REQUIRE(hits.count == 1);
    Vec3 want = gtaToAc({100 + 0.9f * spin, 200 - 2 * spin, 30});
    CHECK(hits.point[0] == doctest::Approx(want.x));
    CHECK(hits.point[2] == doctest::Approx(want.z));
  }
}

TEST_CASE("hit weights (2 Dec: a truck pushed about as much as a car; a parked car's front shoved you back)") {
  PuppetOptions o;
  float me = 1400, car = 1500 * o.trafficWeight, truck = 9000 * o.trafficWeight;
  // hit from the side at 50 km/h (14 m/s) by a car, then by a truck: the truck clearly harder
  auto sideHit = [&](float other) {
    Vec3 dv = collisionDv({0, 0, 0}, {0.5f, 0, 0}, {14, 0, 0}, me, other, {1, 0, 0});
    return std::hypot(dv.x, dv.y);
  };
  CHECK(sideHit(truck) > 1.4f * sideHit(car));
  // you at 40 km/h (11 m/s) into a parked car's front, nose to nose: you lose most of your speed but don't bounce back
  Vec3 dv = collisionDv({0, 11, 0}, {0, 10.5f, 0}, {0, 0, 0}, me, car, {0, -1, 0});
  CHECK(11 + dv.y > 0.f);
  CHECK(11 + dv.y < 7.f);
}

TEST_CASE("spin from hits by default: 0.6 of the real lever (2 Dec: T-bones at 50-70 km/h turned you a quarter)") {
  CHECK(PuppetOptions{}.hitSpin == doctest::Approx(0.6f));
}

TEST_CASE("a refuel request is a new fuel id only: no teleport, no tyres") {
  shm = {}; cmd = {}; acBlown = 0; FakeGame g; Puppet p(g, "zr350");
  cmd.teleportId = 7; cmd.blowId = 3; cmd.fuelId = 5;  // left from earlier
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  acWrite({0, 30, 0}); p.tick(2.5, &shm, "", &cmd);
  p.requestFuel(1.5f);
  CHECK(cmd.fuelId == 6);
  CHECK(cmd.fuelAdd == doctest::Approx(1.5f));
  CHECK(cmd.teleportId == 7);
  CHECK(cmd.blowId == 3);
}

TEST_CASE("a trainer teleport while linked: the car is held until the ground loads, then the AC car follows") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "sultan");
  g.ground = 30;
  acWrite({0, 30.5f, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  acWrite({1, 30.5f, 0}); p.tick(1.016, &shm, "", &cmd);
  REQUIRE(p.linked());
  g.externalMove = true; g.externalPos = {500, 500, 60};  // the trainer's teleport
  g.hasGround = false;                                     // GTA hasn't loaded it yet
  acWrite({2, 30.5f, 0}); p.tick(1.032, &shm, "", &cmd);
  CHECK(g.held);
  CHECK_FALSE(p.linked());
  uint32_t before = cmd.teleportId;
  for (int i = 1; i <= 30; i++) { acWrite({2, 30.5f, 0}); p.tick(1.032 + i * 0.016, &shm, "", &cmd); }
  CHECK(cmd.teleportId == before);  // still waiting
  CHECK(g.shown("Loading the ground"));
  g.hasGround = true; g.ground = 58;                         // loaded
  acWrite({2, 30.5f, 0}); p.tick(2.0, &shm, "", &cmd);
  CHECK_FALSE(g.held);
  REQUIRE(cmd.teleportId == before + 1);
  CHECK(cmd.pos[0] == doctest::Approx(500));
  CHECK(cmd.pos[1] == doctest::Approx(59));  // GTA ground 58 + 1 m
  CHECK(cmd.pos[2] == doctest::Approx(-500));
}

TEST_CASE("falling through at the same hole again puts you back along the road you came by") {
  shm = {}; cmd = {}; acSpeed = 88; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30;
  double t = 1;
  acWrite({0, 30.4f, 0}); g.key = true; p.tick(t, &shm, "", &cmd);
  for (float x = 0; x <= 100; x += 2) { acWrite({x, 30.4f, 0}); p.tick(t += 0.1, &shm, "", &cmd); }  // drive east
  for (int i = 0; i < 20; i++) { acWrite({100, 10, 0}); p.tick(t += 0.1, &shm, "", &cmd); }        // fall at x 100
  REQUIRE(cmd.teleportId == 1);
  CHECK(cmd.pos[0] == doctest::Approx(100));  // first time: right where you fell
  for (int i = 0; i < 5; i++) { acWrite({100, 30.4f, 0}); p.tick(t += 0.1, &shm, "", &cmd); }
  for (int i = 0; i < 20; i++) { acWrite({101, 10, 0}); p.tick(t += 0.1, &shm, "", &cmd); }        // and again
  REQUIRE(cmd.teleportId == 2);
  CHECK(cmd.pos[0] < 61);                     // at least 40 m back
  CHECK(cmd.pos[0] > 20);
  CHECK(cmd.fwd[2] == doctest::Approx(-1).epsilon(0.01));  // facing the way the car faced there
}

TEST_CASE("hits use the GTA vehicle's weight: the same crash knocks a motorbike about and barely moves a truck") {
  auto hitWith = [](float ownMass, bool useGta) {
    shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350", {.hitUsesGtaWeight = useGta});
    acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
    acWrite({0, 30, 0}); p.tick(2.5, &shm, "", nullptr, &hits);
    // a 1500 kg car (counts as 2250) at 10 m/s from the side hits us standing still
    g.hit = {{0, 0, 0}, {0, 3, 0}, {0, 7, 0}, {0, 0, 0}, {0, 1, 0}, {0, 0, 0}, 2250, ownMass};
    g.hitPending = true;
    acWrite({0, 30, 0}); p.tick(2.516, &shm, "", nullptr, &hits);
    return hits.count ? std::hypot(hits.impulse[0], hits.impulse[2]) : 0.f;
  };
  float bike = hitWith(250, true), car = hitWith(1300, true), truck = hitWith(9000, true), off = hitWith(250, false);
  CHECK(bike > car);
  CHECK(car > truck);
  CHECK(off == doctest::Approx(car));  // off: the AC car's own weight (1300 in these tests)
}

TEST_CASE("T-boning a GTA car shoves it sideways and spins it (traffic_push scales it, 0 = off)") {
  for (float k : {1.f, 0.f}) {
    shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350", {.trafficPush = k});
    acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
    acWrite({0, 30, 0}); p.tick(2.5, &shm, "", nullptr, &hits);
    // we drive north at 15 m/s into the side of a parked car (1500 kg, counts 2250); contact off its centre
    Game::Hit h{{0, 15, 0}, {0, 14, 0}, {0, 0.6f, 0}, {0.8f, 2.2f, 0}, {0, -1, 0}, {0, 0, 0}, 2250, 1300};
    h.other = 77;
    h.otherCentre = {0, 3.2f, 0};
    g.hit = h;
    g.hitPending = true;
    acWrite({0, 30, 0}); p.tick(2.516, &shm, "", nullptr, &hits);
    if (k == 0) { CHECK(g.pushedCar == 0); continue; }
    CHECK(g.pushedCar == 77);
    CHECK(g.pushedDv.y > 3.f);           // shoved the way we were going
    CHECK(std::fabs(g.pushedSpin) > 0.3f);
  }
}

TEST_CASE("vehicle_weight: the AC car is asked to weigh like the GTA vehicle, and back to normal on unlink") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350", {.vehicleWeight = false});
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  acWrite({0, 30, 0}); p.tick(1.1, &shm, "", &cmd);
  CHECK(cmd.massId == 0);  // off
  p.options().vehicleWeight = true;  // switched on in F6
  acWrite({0, 30, 0}); p.tick(1.2, &shm, "", &cmd);
  CHECK(cmd.massId == 1);
  CHECK(cmd.massFactor == doctest::Approx(2.2f));
  acWrite({0, 30, 0}); p.tick(1.3, &shm, "", &cmd);
  CHECK(cmd.massId == 1);  // asked once
  g.key = true; acWrite({0, 30, 0}); p.tick(1.4, &shm, "", &cmd);  // F8: unlink
  CHECK_FALSE(p.linked());
  CHECK(cmd.massId == 2);
  CHECK(cmd.massFactor == doctest::Approx(1));
}

TEST_CASE("steering: GTA lagging while you steer in and out doesn't push the learnt gain up") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.steerLead = 0});
  g.lockRad = 40 * 0.0174533f;
  g.gtaGain = 1;  // GTA does exactly what it's asked ...
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  double t = 1.0;
  float lagged = 0;
  for (int i = 0; i < 2000; i++) {  // ... but lags: steering slowly in and out, all the time
    float wheel = 12.f * std::sin(static_cast<float>(i) * 0.01f);
    acWheels(wheel, wheel * 12);
    g.gtaGain = 1;
    p.tick(t += 0.016, &shm);
    lagged = 0.9f * lagged + 0.1f * g.steer;  // what GTA's smoothing would show
    g.gtaGain = std::fabs(g.steer) > 1e-4f ? lagged / g.steer : 1;
  }
  // the wheels still get asked for about what AC's are at (not a fraction of it)
  acWheels(10, 120);
  for (int i = 0; i < 60; i++) { g.gtaGain = 1; acWheels(10, 120); p.tick(t += 0.016, &shm); }
  CHECK(std::fabs(g.steer) > 0.2f);  // a quarter of the lock (-0.25), give or take
}

TEST_CASE("vehicle_top_speed: a heavy GTA vehicle's top speed goes to the AC app, and is lifted on unlink") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "mule", {.vehicleWeight = false});
  g.cap = 100;  // a truck
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  acWrite({0, 30, 0}); p.tick(1.1, &shm, "", &cmd);
  CHECK(cmd.speedCapKmh == doctest::Approx(100));
  p.options().vehicleTopSpeed = false;  // switched off in F6
  acWrite({0, 30, 0}); p.tick(1.2, &shm, "", &cmd);
  CHECK(cmd.speedCapKmh == doctest::Approx(0));
  p.options().vehicleTopSpeed = true;
  acWrite({0, 30, 0}); p.tick(1.3, &shm, "", &cmd);
  CHECK(cmd.speedCapKmh == doctest::Approx(100));
  g.key = true; acWrite({0, 30, 0}); p.tick(1.4, &shm, "", &cmd);  // F8: unlink
  CHECK_FALSE(p.linked());
  CHECK(cmd.speedCapKmh == doctest::Approx(0));
}

TEST_CASE("capPushed: a car you push never ends up faster than you (plus a little)") {
  // you at 5 m/s pushing a parked car: a big shove would send it off at 12 m/s
  Vec3 dv = capPushed({0, 0, 0}, {12, 0, 0}, {5, 0, 0});
  CHECK(std::hypot(dv.x, dv.y) == doctest::Approx(7.f));  // 5 + 2
  // a fair hit stays as it is
  Vec3 ok = capPushed({0, 0, 0}, {4, 0, 0}, {10, 0, 0});
  CHECK(ok.x == doctest::Approx(4));
  // a car already faster than you (it ran into you, or an earlier push) gets no faster: pushes don't stack up
  // (round 22: "stacking pushes and then shooting them")
  Vec3 fast = capPushed({20, 0, 0}, {3, 0, 0}, {5, 0, 0});
  CHECK(std::hypot(20 + fast.x, fast.y) == doctest::Approx(20.f));
  Vec3 again = capPushed({7, 0, 0}, {2, 0, 0}, {5, 0, 0});  // pushed to 7 already, you still at 5
  CHECK(std::hypot(7 + again.x, again.y) == doctest::Approx(7.f));
}

TEST_CASE("placeAt: a race puts the linked car on its start, facing along it, however close it already is (round 23)") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  acWrite({0, 30, 0}); p.tick(2.5, &shm, "", &cmd);
  uint32_t before = cmd.teleportId;
  CHECK(p.placeAt({5, 3, 30}, 90.f, 2.6));  // 6 m away, GTA heading 90 = facing west
  CHECK(cmd.teleportId == before + 1);       // the AC car moved (a small move used to be undone by the next frame)
  Vec3 at = gtaToAc({5, 3, 31});
  CHECK(cmd.pos[0] == doctest::Approx(at.x));
  CHECK(cmd.pos[2] == doctest::Approx(at.z));
  Vec3 west = gtaToAc({-1, 0, 0});
  CHECK(cmd.fwd[0] == doctest::Approx(west.x).epsilon(0.01));
  CHECK(cmd.fwd[2] == doctest::Approx(west.z).epsilon(0.01));
}

TEST_CASE("5-star chase: hard hits damage your engine (round 22: your car never caught fire); none otherwise") {
  for (bool fiveStars : {true, false}) {
    CAPTURE(fiveStars);
    shm = {}; HitBlock hits{}; FakeGame g; PuppetOptions o; Puppet p(g, "zr350", o);
    acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
    acWrite({0, 30, 0}); p.tick(2.5, &shm, "", nullptr, &hits);
    p.options().carDamage = fiveStars;
    // a police car T-bones you at 20 m/s
    g.hit = {{0, 0, 0}, {1, 0, 0}, {20, 0, 0}, {99, 200, 30}, {1, 0, 0}, {100, 200, 30}, 1500};
    g.hit.other = 77;
    g.hit.otherCentre = {96, 200, 30};
    g.hitPending = true;
    acWrite({0, 30, 0}); p.tick(2.516, &shm, "", nullptr, &hits);
    if (fiveStars) {
      REQUIRE(g.engineHits.size() == 1);
      CHECK(g.engineHits[0] > 300.f);  // three of these and it burns
      CHECK(g.engineHits[0] < 1000.f);
    } else {
      CHECK(g.engineHits.empty());
    }
  }
}

TEST_CASE("head-on into a bus coming at you: its speed from before the crash counts (round 22)") {
  // you 15 m/s north into a bus coming south at 15; by the frame GTA reports the touch its physics has nearly
  // stopped the bus (2 m/s) - the crash is a 30 m/s one all the same
  auto impulse = [](bool before) {
    shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350");
    acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
    acWrite({0, 30, 0}); p.tick(2.5, &shm, "", nullptr, &hits);
    g.hit = {{0, 15, 0}, {0, 13, 0}, {0, -2, 0}, {100, 202, 30}, {0, -1, 0}, {100, 200, 30}, 6000};
    g.hit.other = 77;
    g.hit.otherCentre = {100, 206, 30};
    if (before) { g.hit.vOtherBefore = {0, -15, 0}; g.hit.otherBefore = true; }
    g.hitPending = true;
    acWrite({0, 30, 0}); p.tick(2.516, &shm, "", nullptr, &hits);
    REQUIRE(hits.count == 1);
    return std::hypot(hits.impulse[0], hits.impulse[2]);
  };
  CHECK(impulse(true) > 1.5f * impulse(false));
}

TEST_CASE("steering matched: GTA is asked for exactly AC's angle through its input, without the steer bias on top") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.wheelTurn = 1.f, .steerLead = 0});
  g.lockRad = 40 * 0.0174533f;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  holdWheels(p, 1.0, 10, 120);
  CHECK(g.steer == doctest::Approx(-0.25f / kGtaSteerShare).epsilon(0.02));  // a third more: GTA gives ~3/4
  CHECK(g.steerAsInput);
  CHECK_FALSE(g.steerBias);
}


TEST_CASE("steering matched: the wheel turn setting scales GTA's wheels against AC's angle") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.wheelTurn = 1.5f, .steerLead = 0});
  g.lockRad = 40 * 0.0174533f;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  holdWheels(p, 1.0, 10, 120);
  CHECK(g.direct == doctest::Approx(-0.375f).epsilon(0.02));    // 15 of 40 degrees
  CHECK(g.steer == doctest::Approx(-0.375f / kGtaSteerShare).epsilon(0.02));
}

TEST_CASE("steering: with a big wheel turn, GTA's full lock comes with AC's, not before (soft end)") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.wheelTurn = 2.75f, .steerLead = 0});
  g.lockRad = 41 * 0.0174533f;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  double t = 1.0;
  // this AC car: 39 degrees at the wheels at 450 degrees of steering (a ratio of ~11.5)
  t = holdWheels(p, t, -10, -115, 60);
  float small = g.steer;
  t = holdWheels(p, t, -30, -346);
  float big = g.steer;
  t = holdWheels(p, t, -39, -450);
  CHECK(small > 0.3f);       // to the left, already well turned
  CHECK(big < 0.999f);       // not yet at GTA's end at 30 degrees ...
  CHECK(big > 0.85f);        // ... but close, no flat spot after a kink
  CHECK(g.steer == doctest::Approx(1.f).epsilon(0.02));  // ... only at AC's full lock
  // switched off: even all the way, so GTA's end comes early
  p.options().steerSoftEnd = false;
  t = holdWheels(p, t, -30, -346);
  CHECK(g.steer == doctest::Approx(1.f));
}

TEST_CASE("softSteerEnd: even at first, smooth, 1 exactly at AC's full lock") {
  CHECK(softSteerEnd(0.2f, 1.7f) == doctest::Approx(0.2f).epsilon(0.01));
  CHECK(softSteerEnd(1.7f, 1.7f) == doctest::Approx(1.f));
  CHECK(softSteerEnd(2.5f, 1.7f) == doctest::Approx(1.f));
  CHECK(softSteerEnd(0.8f, 0.9f) == doctest::Approx(0.8f));  // GTA's lock is enough: no change
  float prev = 0, prevSlope = 2;
  for (float x = 0.05f; x <= 1.7f; x += 0.05f) {  // rising, and the slope only ever falls (no kink)
    float y = softSteerEnd(x, 1.7f), slope = (y - prev) / 0.05f;
    CHECK(y > prev);
    CHECK(slope <= prevSlope + 1e-3f);
    prev = y;
    prevSlope = slope;
  }
}

TEST_CASE("steering lead: GTA drawing two frames per AC update doesn't shake the wheels") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.wheelTurn = 1.f, .steerLead = 0.06f});
  g.lockRad = 40 * 0.0174533f;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  double t = 1.0;
  float wheel = 0, lo = 9, hi = -9;
  for (int i = 0; i < 120; i++) {  // steering in steadily; AC updates every other GTA frame
    if (i % 2 == 0) { wheel += 0.1f; acWheels(wheel, wheel * 12); }
    p.tick(t += 0.008, &shm);
    if (i > 40) {  // the steady part: how far GTA's input jumps around the steady climb
      float d = g.steer + wheel / 40.f / kGtaSteerShare;  // ~0 plus the lead
      lo = std::fmin(lo, d);
      hi = std::fmax(hi, d);
    }
  }
  CHECK(hi - lo < 0.01f);  // a smooth climb, not a shake
}

TEST_CASE("rev needle test: GTA's needle held at fixed values in turn, with the step on screen") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  p.options().needleTest = true;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({0, 30, 0}); p.tick(4.5, &shm);   // 4..8 s: step 2
  CHECK(g.dashRev == doctest::Approx(0.4f));
  CHECK(g.shown("REV NEEDLE TEST  step 2 of 5"));
}

TEST_CASE("rev dial prompt: GTA's needle held where the dial's last number should be; the real rpm otherwise") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  LinkState s = shm; s.rpm = 3500; seqWrite(&shm, s);
  p.tick(1.016, &shm);
  CHECK(g.dashRev == doctest::Approx(0.42f));  // 3500 of a 7000 dial whose end is at 0.84
  p.options().needleHold = 0.84f;
  seqWrite(&shm, s); p.tick(1.032, &shm);
  CHECK(g.dashRev == doctest::Approx(0.84f));
  p.options().needleHold = -1;
  p.options().dashNeedleAtEnd = 0.9f;          // this car's own
  seqWrite(&shm, s); p.tick(1.048, &shm);
  CHECK(g.dashRev == doctest::Approx(0.45f));
}

TEST_CASE("vehicleKind: trucks by their class, a lawnmower among them like a car, trains heaviest") {
  VehicleKind truck = vehicleKind(11, 9000, 120);  // utility truck
  CHECK(truck.massFactor == doctest::Approx(2.2f));
  CHECK(truck.capKmh == doctest::Approx(140));
  CHECK(truck.hitMass == doctest::Approx(5000));
  VehicleKind mower = vehicleKind(11, 520, 30);    // a lawnmower is "utility" too: an ordinary car then
  CHECK(mower.massFactor == doctest::Approx(1.f));   // (lighter made the AC car spin like a top)
  CHECK(mower.capKmh == doctest::Approx(0));         // (and a 30 km/h hold spun the wheels of a strong car)
  CHECK(mower.hitMass == doctest::Approx(1400));
  VehicleKind train = vehicleKind(21, 0, 0);
  CHECK(train.massFactor == doctest::Approx(3.f));
  CHECK(train.capKmh == doctest::Approx(130));
  CHECK(vehicleKind(6, 1400, 300).massFactor == doctest::Approx(1));  // a sports car: the AC car's own weight
  CHECK(vehicleKind(6, 1400, 300).capKmh == doctest::Approx(0));
  CHECK(vehicleKind(8, 200, 200).massFactor == doctest::Approx(0.55f));  // motorbikes as before
  CHECK(vehicleKind(12, 0, 0).massFactor == doctest::Approx(1.8f));      // weight unknown: by class
}

TEST_CASE("F5 rewinds: back about 5 s along the road you drove, facing the way you went; again goes further") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.ground = 29.5f;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  double t = 1.0;
  for (int i = 1; i <= 100; i++) { acWrite({0, 30, -2.f * i}); p.tick(t += 0.1, &shm, "", &cmd); }  // 20 m/s north
  g.rewind = true; acWrite({0, 30, -200}); p.tick(t += 0.016, &shm, "", &cmd);
  REQUIRE(cmd.teleportId == 1);
  CHECK(cmd.pos[2] == doctest::Approx(-100).epsilon(0.1));  // where you were 5 s ago (100 m back)
  CHECK(cmd.pos[1] == doctest::Approx(30.5f));               // on GTA's ground
  CHECK(cmd.fwd[2] == doctest::Approx(-1));                  // facing the way you drove
  CHECK(g.shown("Back 5 s"));
  g.rewind = true; acWrite({0, 30, -100}); p.tick(t += 0.016, &shm, "", &cmd);
  CHECK(cmd.pos[2] > -100);                                  // and further back again
}

// GTA's side of one frame for MeasuredSteering alone: the input reaches GTA's wheels, then the frame is measured
static double msFrames(MeasuredSteering& ms, FakeGame& g, double t, int frames, float speed, float (*steer)(double),
                       float wanted = 0) {
  for (int i = 0; i < frames; i++) {
    t += 0.016;
    float in = ms.sweeping(t) ? ms.sweepInput(t) : steer(t);
    g.drawWheels(in, speed < 1.f);
    ms.tick(7, t, in, g.lockRad, speed, wanted);
  }
  return t;
}
static float noSteer(double) { return 0; }
static float weave(double t) { return 0.5f * static_cast<float>(std::sin(t * 2.0)); }
static float rightOnly(double t) { return 0.3f + 0.2f * static_cast<float>(std::sin(t * 2.0)); }
static float holdLeft(double) { return 0.714f; }  // asks for 0.3 rad at share 0.6 and lock 0.7

TEST_CASE("measured steering: the sweep on linking finds the wheel angle standing still and this car's share") {
  FakeGame g; g.lockRad = 0.7f; g.initWheels(); g.wheelShare = 0.6f;
  MeasuredSteering ms(g);
  ms.start(7, 1.0, true, 0, -1);
  CHECK(ms.sweeping(1.01));
  double t = msFrames(ms, g, 1.0, 150, 0, noSteer);  // 2.4 s
  REQUIRE(ms.found());
  CHECK(ms.slot().slot == 111);
  CHECK(ms.share() == doctest::Approx(0.6f).epsilon(0.03));
  CHECK_FALSE(ms.sweeping(t));
  CHECK(g.wheelWritesCount[0] == 0);  // GTA keeps them up to date standing still: nothing written
}

TEST_CASE("measured steering: GTA's wheels read in one go per wheel; learning skips frames standing still") {
  FakeGame g; g.lockRad = 0.7f; g.initWheels();
  MeasuredSteering ms(g);
  ms.start(7, 1.0, true, 0, -1);
  msFrames(ms, g, 1.0, 1, 0, noSteer);  // a frame of the sweep
  CHECK(g.blockReads == 4);             // one read per wheel ...
  CHECK(g.singleReads == 0);            // ... not 4 x 256 single floats
  MeasuredSteering learn(g);
  learn.start(7, 1.0, false, 0, -1);    // linked moving: learning from your driving
  g.blockReads = 0;
  msFrames(learn, g, 1.0, 30, 0, noSteer);  // then standing at the lights: nothing to learn from
  CHECK(g.blockReads == 0);
}

TEST_CASE("measured steering: standing still stuck - found from driving, then the wheels are written standing still") {
  FakeGame g; g.lockRad = 0.7f; g.initWheels(); g.standingUpdates = false;
  MeasuredSteering ms(g);
  ms.start(7, 1.0, true, 0, -1);
  double t = msFrames(ms, g, 1.0, 150, 0, noSteer);
  CHECK_FALSE(ms.found());               // nothing moved in the sweep
  t = msFrames(ms, g, t, 650, 8.f, weave);  // ~10 s driving, steering both ways
  REQUIRE(ms.found());
  CHECK(ms.slot().slot == 111);
  t = msFrames(ms, g, t, 5, 0, noSteer, 0.3f);  // standing, the wheels should show 0.3 rad
  CHECK(ms.standingWrite());
  CHECK(g.lastWrite[0] == doctest::Approx(0.3f));
  CHECK(g.lastWrite[1] == doctest::Approx(0.3f));
  CHECK(g.wheelWritesCount[2] == 0);
  CHECK(g.wheelWritesCount[3] == 0);
}

TEST_CASE("measured steering: GTA overwriting the standing-still write stops it") {
  FakeGame g; g.lockRad = 0.7f; g.initWheels(); g.standingUpdates = false;
  MeasuredSteering ms(g);
  ms.start(7, 1.0, false, 0, -1);
  double t = msFrames(ms, g, 1.0, 650, 8.f, weave);
  REQUIRE(ms.found());
  g.keepWrites = false;  // GTA puts its own value back every frame
  t = msFrames(ms, g, t, 4, 0, holdLeft, 0.3f);
  CHECK_FALSE(ms.standingWrite());
  int writes = g.wheelWritesCount[0];
  CHECK(writes > 0);  // it did try
  msFrames(ms, g, t, 20, 0, holdLeft, 0.3f);
  CHECK(g.wheelWritesCount[0] == writes);  // stopped for good on this car
}

TEST_CASE("measured steering: GTA showing what it's asked standing still - nothing written, even past its lock") {
  FakeGame g; g.lockRad = 0.7f; g.initWheels();  // GTA updates its wheels standing still
  MeasuredSteering ms(g);
  ms.start(7, 1.0, true, 0, -1);
  double t = msFrames(ms, g, 1.0, 150, 0, noSteer);
  REQUIRE(ms.found());
  msFrames(ms, g, t, 30, 0, [](double) { return 1.f; }, 0.9f);  // full lock, more wanted than GTA can show
  CHECK(g.wheelWritesCount[0] == 0);
  CHECK_FALSE(ms.standingWrite());
}

TEST_CASE("measured steering: no sweep while moving; nothing found before the steering has moved both ways") {
  FakeGame g; g.lockRad = 0.7f; g.initWheels();
  MeasuredSteering ms(g);
  ms.start(7, 1.0, false, 0, -1);
  CHECK_FALSE(ms.sweeping(1.01));
  double t = msFrames(ms, g, 1.0, 650, 8.f, rightOnly);  // only ever steering one way
  CHECK_FALSE(ms.found());
  msFrames(ms, g, t, 650, 8.f, weave);
  CHECK(ms.found());
}

TEST_CASE("measured steering: known offsets are confirmed by a short sweep") {
  FakeGame g; g.lockRad = 0.7f; g.initWheels();
  MeasuredSteering ms(g);
  ms.start(7, 1.0, true, 0xB40, 111);
  double t = msFrames(ms, g, 1.0, 66, 0, noSteer);  // ~1.06 s
  CHECK_FALSE(ms.sweeping(t));
  CHECK(ms.found());
  CHECK(ms.slot().slot == 111);
}

TEST_CASE("measured steering: no wheels in GTA's memory - nothing measured, steering as before") {
  FakeGame g; g.lockRad = 0.7f;  // no wheel lists
  MeasuredSteering ms(g);
  ms.start(7, 1.0, true, 0, -1);
  CHECK_FALSE(ms.sweeping(1.01));
  CHECK_FALSE(ms.found());
}

TEST_CASE("steering measured: GTA's drawn wheels end at AC's angle x wheel_turn_seen on any share") {
  for (float share : {0.5f, 0.9f}) {
    shm = {}; FakeGame g; Puppet p(g, "zr350", {.steerLead = 0});
    g.lockRad = 40 * 0.0174533f; g.initWheels(); g.wheelShare = share;
    acSpeed = 0;  // linked standing still: the calibration sweep
    acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
    double t = holdWheels(p, 1.0, 0, 0, 160);  // the sweep (~2.5 s)
    t = holdWheels(p, t, 10, 120, 80);         // then AC's wheels 10 degrees right for a second
    CHECK(std::fabs(g.wheelVals[0][111]) == doctest::Approx(10 * 0.0174533f).epsilon(0.05));
    acSpeed = 88;
  }
}

TEST_CASE("steering measured: GTA's wheels following the direct write instead - still AC's angle after a while of driving") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.steerLead = 0});
  g.lockRad = 40 * 0.0174533f; g.initWheels(); g.wheelShare = 0.6f; g.wheelsFromDirect = true;
  acSpeed = 0;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  double t = holdWheels(p, 1.0, 0, 0, 160);  // the sweep
  acSpeed = 88;                              // driving off, AC's wheels 10 degrees right
  t = holdWheels(p, t, 10, 120, 400);        // ~6 s: the measured share must not feed on itself
  CHECK(std::fabs(g.wheelVals[0][111]) == doctest::Approx(10 * 0.0174533f).epsilon(0.05));
}

TEST_CASE("steering measured: during the sweep GTA gets the sweep, not AC's steering; F7 says calibrating") {
  shm = {}; FakeGame g; Puppet p(g, "zr350", {.steerLead = 0});
  g.lockRad = 40 * 0.0174533f; g.initWheels();
  acSpeed = 0;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  double t = holdWheels(p, 1.0, 0, 0, 30);  // ~0.5 s in: the sweep at full left
  CHECK(g.steer == doctest::Approx(1.f).epsilon(0.1));
  g.diag = true; acWheels(0, 0); g.texts.clear(); p.tick(t + 0.016, &shm);
  CHECK(g.shown("calibrating steering"));
  acSpeed = 88;
}

TEST_CASE("measured steering: nothing found after 2 minutes of driving - gives up, steering as before") {
  FakeGame g; g.lockRad = 0.7f; g.initWheels(); g.wheelShare = 0;  // GTA's wheels never follow
  MeasuredSteering ms(g);
  ms.start(7, 1.0, false, 0, -1);
  msFrames(ms, g, 1.0, 7700, 8.f, weave);  // ~123 s
  CHECK_FALSE(ms.found());
  CHECK(ms.status() == "steering not measured (nothing found)");
}

TEST_CASE("F7 shows the ground under each wheel (surface and grip from the AC app)") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  LinkState s = shm;
  const float grip[4] = {0.72f, 0.72f, 0.70f, 0.70f};
  for (int i = 0; i < 4; i++) s.surfaceGrip[i] = grip[i];
  s.surfaceTypes = 4u | 4u << 8 | 3u << 16 | 3u << 24;  // gravel in front, grass behind
  seqWrite(&shm, s);
  g.diag = true; g.texts.clear(); p.tick(1.016, &shm);
  CHECK(g.shown("ground FL gravel x0.72  FR gravel x0.72  RL grass x0.70  RR grass x0.70"));
  s = shm; for (int i = 0; i < 4; i++) s.surfaceGrip[i] = 0; s.surfaceTypes = 0; seqWrite(&shm, s);
  g.texts.clear(); p.tick(1.032, &shm);
  CHECK(g.shown("ground: unknown"));
}

TEST_CASE("speed effects: nothing below 50 km/h, full from 200, times the strength, 0 = off") {
  CHECK_FALSE(speedFx(1, 40).on);
  SpeedFx full = speedFx(1, 200);
  CHECK(full.on);
  CHECK(full.blurScale == doctest::Approx(3));
  CHECK(full.blurMax == doctest::Approx(1));
  CHECK(full.shake == doctest::Approx(0.25));
  SpeedFx faster = speedFx(1, 300);
  CHECK(faster.blurScale == doctest::Approx(3));
  CHECK(faster.shake == doctest::Approx(0.25));
  SpeedFx half = speedFx(1, 125);
  CHECK(half.blurScale == doctest::Approx(2));
  CHECK(half.shake == doctest::Approx(0.125));
  SpeedFx twice = speedFx(2, 200);
  CHECK(twice.shake == doctest::Approx(0.5));
  CHECK(twice.blurMax <= 1.f);
  CHECK_FALSE(speedFx(0, 200).on);
  CHECK(speedFx(1, -200).shake == doctest::Approx(0.25));  // reversing: by its size
}

TEST_CASE("speed effects: applied while linked, all off once when unlinked or paused") {
  shm = {}; FakeGame g; PuppetOptions o; Puppet p(g, "zr350", o);
  acSpeed = 88;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  REQUIRE(p.linked());
  acWrite({0, 30, 0}); p.tick(1.016, &shm);
  REQUIRE_FALSE(g.fx.empty());
  CHECK(g.fx.back().on);
  CHECK(g.fx.back().shake > 0);
  p.options().speedFxPaused = true;  // F6 opened
  g.fx.clear();
  acWrite({0, 30, 0}); p.tick(1.032, &shm);
  acWrite({0, 30, 0}); p.tick(1.048, &shm);
  REQUIRE(g.fx.size() == 1);  // one "all off", then quiet
  CHECK_FALSE(g.fx.back().on);
  p.options().speedFxPaused = false;
  acWrite({0, 30, 0}); p.tick(1.064, &shm);
  CHECK(g.fx.back().on);
  g.fx.clear();
  g.key = true; acWrite({0, 30, 0}); p.tick(1.08, &shm);  // F8 again: unlinked
  REQUIRE_FALSE(p.linked());
  REQUIRE_FALSE(g.fx.empty());
  CHECK_FALSE(g.fx.back().on);
}

TEST_CASE("speed effects: AC stops updating at speed - all off once (no shake over the frozen car)") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  acSpeed = 200;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({0, 30, 0}); p.tick(1.016, &shm);
  REQUIRE(g.fx.back().on);
  g.fx.clear();
  double t = 1.016;
  for (int i = 0; i < 60; i++) p.tick(t += 0.016, &shm);  // AC paused: no new data for a second
  REQUIRE(p.linked());
  REQUIRE_FALSE(g.fx.empty());
  CHECK_FALSE(g.fx.back().on);  // stopped ...
  int offs = 0;
  for (auto& x : g.fx) offs += x.on ? 0 : 1;
  CHECK(offs == 1);             // ... once, and quiet after that
  acSpeed = 88;
}

TEST_CASE("speed effects: a trainer teleport at speed - all off once") {
  shm = {}; FakeGame g; Puppet p(g, "zr350"); LinkCommand cmd{};  // with AC's command channel: held, followed
  acSpeed = 200;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  acWrite({1, 30, 0}); p.tick(1.016, &shm, "", &cmd);
  REQUIRE(g.fx.back().on);
  g.fx.clear();
  g.externalMove = true; g.externalPos = {500, 500, 30};
  acWrite({2, 30, 0}); p.tick(1.032, &shm, "", &cmd);
  acWrite({2, 30, 0}); p.tick(1.048, &shm, "", &cmd);
  REQUIRE_FALSE(g.fx.empty());
  CHECK_FALSE(g.fx.back().on);
  acSpeed = 88;
}

TEST_CASE("Shift+F8 links the GTA lookalike of the AC car, F8 the usual one") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  acTitle = "BMW M3 E30"; acBrand = "BMW"; acTags = "street";
  acWrite({0, 30, 0}); g.matchKey = true; p.tick(1.0, &shm);
  REQUIRE(p.linked());
  CHECK(g.spawnedModel == "sentinel3");
  g.key = true; acWrite({0, 30, 0}); p.tick(1.016, &shm);  // off
  REQUIRE_FALSE(p.linked());
  g.key = true; acWrite({0, 30, 0}); p.tick(1.032, &shm);  // plain F8
  CHECK(g.spawnedModel == "zr350");
  acTitle = acBrand = acTags = "";
}

TEST_CASE("F6 'GTA car like the AC car' on: F8 links the lookalike; the player's own list first") {
  shm = {}; FakeGame g; PuppetOptions o; o.matchCar = true; o.matchList = parseMatchList("bmw e30 = futo\n");
  Puppet p(g, "zr350", o);
  acTitle = "BMW M3 E30"; acBrand = "BMW";
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  REQUIRE(p.linked());
  CHECK(g.spawnedModel == "futo");
  acTitle = acBrand = "";
}

TEST_CASE("a lookalike GTA can't spawn: the usual car, and it says so") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  g.missingModels = {"sentinel3"};
  acTitle = "BMW M3 E30"; acBrand = "BMW";
  acWrite({0, 30, 0}); g.matchKey = true; p.tick(1.0, &shm);
  REQUIRE(p.linked());
  CHECK(g.spawnedModel == "zr350");
  CHECK(p.message().find("sentinel3") != std::string::npos);
  acTitle = acBrand = "";
}

// 28 Dec: Shift+F8 only worked on foot (These_Location4540: "I tried it but saw no difference"): in a car it linked
// that same car again, and while linked it only switched the link off
static void arrive(Puppet& p, double now) {  // the AC app moves the AC car where it was asked, and says so
  acAck(cmd.teleportId, 1);
  acWrite({cmd.pos[0], cmd.pos[1], cmd.pos[2]});
  p.tick(now, &shm, "", &cmd);
}

TEST_CASE("Shift+F8 while linked in another car: that car becomes the lookalike, right there") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350"); g.ground = 29.5f;
  acTitle = "BMW M3 E30"; acBrand = "BMW";
  acWrite({100, 30, -200}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  REQUIRE(p.linked());
  int first = g.inVehicle;
  g.matchKey = true; acWrite({100, 30, -200}); p.tick(2.0, &shm, "", &cmd);
  CHECK(g.spawnedModel == "sentinel3");
  CHECK(g.pos.x == doctest::Approx(100));
  CHECK(g.pos.y == doctest::Approx(200));
  CHECK(g.inVehicle != first);        // you in the new one
  CHECK(g.exists(g.inVehicle));
  CHECK_FALSE(g.exists(first));       // the old one was ours: gone
  arrive(p, 2.1);
  REQUIRE(p.linked());
  CHECK(p.vehicle() == g.inVehicle);
  g.matchKey = true; acWrite({100, 30.5f, -200}); p.tick(3.0, &shm, "", &cmd);  // again: it is the lookalike
  CHECK_FALSE(p.linked());            // off, as before
  CHECK(g.spawns == 2);
  CHECK(p.message().find("looks most like your BMW M3 E30") != std::string::npos);
  acTitle = acBrand = "";
}

TEST_CASE("Shift+F8 in the car left from the last link: the lookalike, not the same car again") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350"); g.ground = 29.5f;
  acTitle = "BMW M3 E30"; acBrand = "BMW";
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  g.key = true; acWrite({0, 30, 0}); p.tick(2.0, &shm, "", &cmd);
  REQUIRE_FALSE(p.linked());
  int first = g.inVehicle;
  g.matchKey = true; acWrite({0, 30, 0}); p.tick(3.0, &shm, "", &cmd);
  CHECK(g.spawnedModel == "sentinel3");
  CHECK_FALSE(g.exists(first));
  arrive(p, 3.1);
  CHECK(p.linked());
  // off, and Shift+F8 once more: already the lookalike, so that car is linked again (no new one)
  g.key = true; acWrite({0, 30.5f, 0}); p.tick(4.0, &shm, "", &cmd);
  REQUIRE_FALSE(p.linked());
  g.matchKey = true; acWrite({0, 30.5f, 0}); p.tick(5.0, &shm, "", &cmd);
  arrive(p, 5.1);
  CHECK(p.linked());
  CHECK(g.spawns == 2);
  acTitle = acBrand = "";
}

TEST_CASE("Shift+F8 in a GTA car of your own: it stays, the lookalike comes next to it; plain F8 still links your car") {
  for (bool linkedFirst : {false, true}) {
    shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
    g.alive.push_back(42); g.inVehicle = 42; g.pos = {100, 200, 30}; g.ground = 29.5f;
    acTitle = "BMW M3 E30"; acBrand = "BMW";
    acWrite({0, 30, 0});
    if (linkedFirst) {
      g.key = true; p.tick(1.0, &shm, "", &cmd);
      arrive(p, 1.1);
      REQUIRE(p.vehicle() == 42);
      g.pos = {100, 200, 30};
    }
    g.matchKey = true; acWrite({100, 30, -200}); p.tick(2.0, &shm, "", &cmd);
    CHECK(g.spawnedModel == "sentinel3");
    CHECK(std::hypot(g.pos.x - 100, g.pos.y - 200) == doctest::Approx(kBesideYou));
    CHECK(g.exists(42));
    CHECK(g.inVehicle != 42);
    arrive(p, 2.1);
    CHECK(p.linked());
    CHECK(p.vehicle() == g.inVehicle);
    acTitle = acBrand = "";
  }
}

TEST_CASE("Shift+F8 in your own car: the lookalike on the road's side of it, the other side when a car stands there") {
  for (int which = 0; which < 3; which++) {
    shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
    g.alive.push_back(42); g.inVehicle = 42; g.pos = {100, 200, 30}; g.ground = 29.5f;
    g.hasNode = true; g.node = {90, 200, 30};  // the road is on your left (facing north)
    if (which == 1) g.takenSpot = {96, 200, 30};
    if (which == 2) { g.takenSpot = {100, 200, 30}; g.takenAll = true; }
    acTitle = "BMW M3 E30"; acBrand = "BMW";
    acWrite({0, 30, 0}); g.matchKey = true; p.tick(1.0, &shm, "", &cmd);
    if (which == 2) {
      CHECK(g.spawns == 0);                // no room: nothing happens, and it says why
      CHECK(g.inVehicle == 42);
      CHECK(p.message().find("no room") != std::string::npos);
    } else {
      CHECK(g.pos.x == doctest::Approx(which == 0 ? 96 : 104));
    }
    acTitle = acBrand = "";
  }
}

TEST_CASE("Shift+F8 in a car, but GTA doesn't have the lookalike: you keep your car and link, and it says so") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350"); g.ground = 29.5f;
  g.missingModels = {"sentinel3"};
  acTitle = "BMW M3 E30"; acBrand = "BMW";
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  int first = g.inVehicle;
  g.matchKey = true; acWrite({0, 30, 0}); p.tick(2.0, &shm, "", &cmd);
  CHECK(p.linked());
  CHECK(p.vehicle() == first);
  CHECK(p.message().find("sentinel3") != std::string::npos);
  acTitle = acBrand = "";
}

TEST_CASE("F6 'GTA car like the AC car' on: F8 swaps the car left from the last link too, but never your own") {
  shm = {}; cmd = {}; FakeGame g; PuppetOptions o; Puppet p(g, "zr350", o); g.ground = 29.5f;
  acTitle = "BMW M3 E30"; acBrand = "BMW";
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  p.options().matchCar = true;  // switched on while driving
  g.key = true; acWrite({0, 30, 0}); p.tick(2.0, &shm, "", &cmd);
  CHECK_FALSE(p.linked());      // F8 still switches the link off
  g.key = true; acWrite({0, 30, 0}); p.tick(3.0, &shm, "", &cmd);
  CHECK(g.spawnedModel == "sentinel3");
  arrive(p, 3.1);
  CHECK(p.linked());
  g.key = true; acWrite({0, 30.5f, 0}); p.tick(4.0, &shm, "", &cmd);
  g.alive.push_back(42); g.inVehicle = 42;
  g.key = true; acWrite({0, 30.5f, 0}); p.tick(5.0, &shm, "", &cmd);
  arrive(p, 5.1);
  CHECK(p.vehicle() == 42);
  CHECK(g.spawns == 2);
  acTitle = acBrand = "";
}

TEST_CASE("the key again on foot next to the car you left: the new one takes its place, not inside it") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350"); g.ground = 29.5f;
  acTitle = "BMW M3 E30"; acBrand = "BMW";
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  g.key = true; acWrite({0, 30, 0}); p.tick(2.0, &shm, "", &cmd);
  int first = g.inVehicle;
  g.inVehicle = 0; g.onFoot = true; g.footPos = {3, 0, 30};
  g.matchKey = true; acWrite({0, 30, 0}); p.tick(3.0, &shm, "", &cmd);
  CHECK(p.linked());
  CHECK(g.spawnedModel == "sentinel3");
  CHECK_FALSE(g.exists(first));
  // somewhere else meanwhile: it isn't in the way, it stays
  int second = p.vehicle();
  g.key = true; acWrite({0, 30, 0}); p.tick(4.0, &shm, "", &cmd);
  g.inVehicle = 0; g.pos = {15, 0, 30};
  g.matchKey = true; acWrite({0, 30, 0}); p.tick(5.0, &shm, "", &cmd);
  CHECK(p.linked());
  CHECK(g.exists(second));
  acTitle = acBrand = "";
}

TEST_CASE("the swapped-in lookalike is only the look too: no weight or top speed of its GTA kind") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350"); g.ground = 29.5f;
  g.factor = 1.8f; g.cap = 160;
  acTitle = "BMW M3 E30"; acBrand = "BMW";
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  g.matchKey = true; acWrite({0, 30, 0}); p.tick(2.0, &shm, "", &cmd);
  arrive(p, 2.1);
  REQUIRE(p.linked());
  for (int i = 0; i < 5; i++) { acWrite({0, 30.5f, 0}); p.tick(2.2 + i * 0.1, &shm, "", &cmd); }
  CHECK(cmd.massFactor == doctest::Approx(1));
  CHECK(cmd.speedCapKmh == doctest::Approx(0));
  acTitle = acBrand = "";
}

TEST_CASE("F7 shows the match and why") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  acTitle = "BMW M3 E30"; acBrand = "BMW";
  acWrite({0, 30, 0}); g.matchKey = true; p.tick(1.0, &shm);
  g.diag = true; g.texts.clear(); acWrite({0, 30, 0}); p.tick(1.016, &shm);
  CHECK(g.shown("car: BMW M3 E30 -> sentinel3 (list: bmw m3 e30)"));
  acTitle = acBrand = "";
}

TEST_CASE("a lookalike is only the look: the AC car keeps its own weight and top speed") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");  // vehicle_weight and vehicle_top_speed on (defaults)
  g.factor = 1.8f; g.cap = 160;  // the lookalike GTA picked counts as a van
  acTitle = "Some Pickup"; acTags = "suv";
  acWrite({0, 30, 0}); g.matchKey = true; p.tick(1.0, &shm, "", &cmd);
  REQUIRE(p.linked());
  acWrite({0, 30, 0}); p.tick(1.1, &shm, "", &cmd);
  acWrite({0, 30, 0}); p.tick(1.2, &shm, "", &cmd);
  CHECK(cmd.massId == 0);              // no heavier AC car
  CHECK(cmd.speedCapKmh == 0.f);       // no top speed cap
  acTitle = acTags = "";
}

TEST_CASE("the GTA car chosen in F6 is used from the next link") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  p.setModel("elegy2");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  REQUIRE(p.linked());
  CHECK(g.spawnedModel == "elegy2");
}

TEST_CASE("a GTA car name GTA doesn't know: a Sultan instead of no car, and it says so") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  g.missingModels = {"elegyrh8"};
  p.setModel("elegyrh8");  // typed the shown name instead of the model name
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  REQUIRE(p.linked());
  CHECK(g.spawnedModel == "sultan");
  CHECK(p.message().find("elegyrh8") != std::string::npos);
}

TEST_CASE("falling through again right after being put back still puts you back (not left for AC's start)") {
  shm = {}; cmd = {}; acSpeed = 88; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30;
  double t = 1;
  acWrite({0, 30.4f, 0}); g.key = true; p.tick(t, &shm, "", &cmd);
  for (float x = 0; x <= 100; x += 2) { acWrite({x, 30.4f, 0}); p.tick(t += 0.1, &shm, "", &cmd); }
  for (int i = 0; i < 6; i++) { acWrite({100, 10, 0}); p.tick(t += 0.1, &shm, "", &cmd); }  // falls at x 100
  REQUIRE(cmd.teleportId == 1);
  acWrite({100, 30.4f, 0}); p.tick(t += 0.1, &shm, "", &cmd);
  for (int i = 0; i < 6; i++) { acWrite({100, 10, 0}); p.tick(t += 0.1, &shm, "", &cmd); }  // straight through again
  REQUIRE(cmd.teleportId == 2);  // within a second: put back again, before the hole
  CHECK(cmd.pos[0] < 61);
}

TEST_CASE("AC putting the car back at its start after a fall: brought back to the road you drove") {
  shm = {}; cmd = {}; acSpeed = 88; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30;
  double t = 1;
  acWrite({0, 30.4f, 0}); g.key = true; p.tick(t, &shm, "", &cmd);
  for (float x = 0; x <= 100; x += 2) { acWrite({x, 30.4f, 0}); p.tick(t += 0.1, &shm, "", &cmd); }
  for (int i = 0; i < 2; i++) { acWrite({100, 10, 0}); p.tick(t += 0.1, &shm, "", &cmd); }  // falls; AC is quicker
  REQUIRE(cmd.teleportId == 0);
  acSpeed = 0;  // AC: back to its start, standing there
  for (int i = 0; i < 3; i++) { acWrite({-900, 30.4f, 400}); p.tick(t += 0.1, &shm, "", &cmd); }
  acSpeed = 88;  // before any check: later tests expect it
  REQUIRE(cmd.teleportId == 1);
  CHECK(cmd.pos[0] > 80);  // the last place you drove fine, near the hole
  CHECK(cmd.pos[0] <= 100);
  CHECK(cmd.pos[2] == doctest::Approx(0).epsilon(0.01));
}

TEST_CASE("tumbling fast after a crash, AC's data a moment late: not taken for AC's reset (round 24)") {
  // round 24: crashed, rolled onto the roof - and was put back on the road behind as if AC had sent the car to its
  // start. Rolling at 90 km/h, a hitch of a third of a second is a 25 m jump between two AC frames.
  shm = {}; cmd = {}; acSpeed = 88; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30;
  double t = 1;
  acWrite({0, 30.4f, 0}); g.key = true; p.tick(t, &shm, "", &cmd);
  for (float x = 0; x <= 100; x += 2) { acWrite({x, 30.4f, 0}); p.tick(t += 0.1, &shm, "", &cmd); }
  acSpeed = 90;
  acWrite({102, 30.4f, 0}); shm.up[1] = -1; p.tick(t += 0.1, &shm, "", &cmd);  // on its roof, still going
  acWrite({127, 30.4f, 0}); shm.up[1] = -1; p.tick(t += 0.35, &shm, "", &cmd);  // 25 m on in a late frame
  acWrite({129, 30.4f, 0}); shm.up[1] = -1; p.tick(t += 0.1, &shm, "", &cmd);
  acSpeed = 88;
  CHECK(cmd.teleportId == 0);  // left where it is (F9, or put back on its wheels once it stops)
}

TEST_CASE("on the roof: put back on its wheels only after 3 s (nearly) stopped - time for F9 yourself (round 24)") {
  shm = {}; cmd = {}; acSpeed = 88; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30;
  double t = 1;
  acWrite({0, 30.4f, 0}); g.key = true; p.tick(t, &shm, "", &cmd);
  for (float x = 0; x <= 60; x += 2) { acWrite({x, 30.4f, 0}); p.tick(t += 0.1, &shm, "", &cmd); }
  acSpeed = 30;  // sliding along on the roof: never
  for (int i = 0; i < 40; i++) { acWrite({60 + i * 0.8f, 30.4f, 0}); shm.up[1] = -1; p.tick(t += 0.1, &shm, "", &cmd); }
  CHECK(cmd.teleportId == 0);
  acSpeed = 0;  // stopped: after 3 s
  for (int i = 0; i < 25; i++) { acWrite({92, 30.4f, 0}); shm.up[1] = -1; p.tick(t += 0.1, &shm, "", &cmd); }
  CHECK(cmd.teleportId == 0);
  for (int i = 0; i < 10; i++) { acWrite({92, 30.4f, 0}); shm.up[1] = -1; p.tick(t += 0.1, &shm, "", &cmd); }
  acSpeed = 88;  // before any check: later tests expect it
  CHECK(cmd.teleportId == 1);
}

TEST_CASE("a jump of the AC car with nothing wrong before it is left alone (AC's own place buttons)") {
  shm = {}; cmd = {}; acSpeed = 88; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30;
  double t = 1;
  acWrite({0, 30.4f, 0}); g.key = true; p.tick(t, &shm, "", &cmd);
  for (float x = 0; x <= 100; x += 2) { acWrite({x, 30.4f, 0}); p.tick(t += 0.1, &shm, "", &cmd); }
  for (int i = 0; i < 3; i++) { acWrite({-900, 30.4f, 400}); p.tick(t += 0.1, &shm, "", &cmd); }
  CHECK(cmd.teleportId == 0);
}

TEST_CASE("lying on the roof: put back on the wheels right there, and a jump to AC's start brings you back") {
  shm = {}; cmd = {}; acSpeed = 88; FakeGame g; Puppet p(g, "zr350");
  g.ground = 30;
  double t = 1;
  acWrite({0, 30.4f, 0}); g.key = true; p.tick(t, &shm, "", &cmd);
  for (float x = 0; x <= 60; x += 2) { acWrite({x, 30.4f, 0}); p.tick(t += 0.1, &shm, "", &cmd); }
  acSpeed = 0;
  for (int i = 0; i < 35; i++) { acWrite({60, 30.4f, 0}); shm.up[1] = -1; p.tick(t += 0.1, &shm, "", &cmd); }
  acSpeed = 88;  // before any check: later tests expect it
  REQUIRE(cmd.teleportId == 1);  // after 3 s on the roof
  CHECK(cmd.pos[0] == doctest::Approx(60));
  CHECK(cmd.pos[1] == doctest::Approx(31));  // GTA's ground + 1 m, upright (teleports are always wheels down)
  CHECK(g.shown("roof"));
}

TEST_CASE("steering measured: the AC car is held still during the sweep (driving off would spoil it), then let go") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350", {.steerLead = 0});
  g.lockRad = 40 * 0.0174533f; g.initWheels();
  acSpeed = 0;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  double t = 1.0;
  for (int i = 0; i < 30; i++) { acWheels(0, 0); g.texts.clear(); p.tick(t += 0.016, &shm, "", &cmd); }
  CHECK((cmd.options & 2u) != 0);
  CHECK(g.shown("Measuring the steering"));
  for (int i = 0; i < 130; i++) { acWheels(0, 0); g.texts.clear(); p.tick(t += 0.016, &shm, "", &cmd); }
  CHECK((cmd.options & 2u) == 0);
  CHECK_FALSE(g.shown("Measuring the steering"));
  acSpeed = 88;
}

TEST_CASE("steering measured: steering yourself during the sweep holds it off; it starts over once you let go") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350", {.steerLead = 0});
  g.lockRad = 40 * 0.0174533f; g.initWheels();
  acSpeed = 0;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  double t = 1.0;
  for (int i = 0; i < 30; i++) { acWheels(0, 0); p.tick(t += 0.016, &shm, "", &cmd); }         // 0.5 s in
  for (int i = 0; i < 60; i++) { acWheels(8, 90); g.texts.clear(); p.tick(t += 0.016, &shm, "", &cmd); }  // you steer
  CHECK(g.shown("let go of the wheel"));
  CHECK((cmd.options & 2u) != 0);
  for (int i = 0; i < 90; i++) { acWheels(0, 0); g.texts.clear(); p.tick(t += 0.016, &shm, "", &cmd); }  // 1.4 s after
  CHECK(g.shown("Measuring the steering"));  // the whole sweep again from letting go
  for (int i = 0; i < 60; i++) { acWheels(0, 0); g.texts.clear(); p.tick(t += 0.016, &shm, "", &cmd); }
  CHECK_FALSE(g.shown("Measuring the steering"));
  g.diag = true; acWheels(0, 0); g.texts.clear(); p.tick(t += 0.016, &shm, "", &cmd);
  CHECK(g.shown("steering measured"));
  acSpeed = 88;
}

TEST_CASE("steering measured: steering all along - after 3.5 s it gives up waiting and learns from your driving") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350", {.steerLead = 0});
  g.lockRad = 40 * 0.0174533f; g.initWheels();
  acSpeed = 0;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  double t = 1.0;
  for (int i = 0; i < 180; i++) { acWheels(8, 90); g.texts.clear(); p.tick(t += 0.016, &shm, "", &cmd); }  // 2.9 s
  bool waitingAt3 = g.shown("let go of the wheel");
  for (int i = 0; i < 120; i++) { acWheels(8, 90); g.texts.clear(); p.tick(t += 0.016, &shm, "", &cmd); }  // 4.8 s
  bool measuringAt5 = g.shown("Measuring the steering");
  bool heldAt5 = (cmd.options & 2u) != 0;
  g.diag = true; acWheels(8, 90); g.texts.clear(); p.tick(t += 0.016, &shm, "", &cmd);
  bool learning = g.shown("learning from your steering");
  acSpeed = 88;  // before any check: later tests expect it
  CHECK(waitingAt3);
  CHECK_FALSE(measuringAt5);
  CHECK_FALSE(heldAt5);  // let go before the AC app's own 6 s limit on holding
  CHECK(learning);
}

TEST_CASE("F8 in a GTA car after GTA restarted (AC kept running): the teleport id goes on from AC's last one") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  cmd.teleportId = 1;  // the last GTA session's F8, AC has seen it
  g.alive.push_back(42); g.inVehicle = 42; g.pos = {100, 200, 30}; g.ground = 29.5f;
  acWrite({0, 30, 0});
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  CHECK(cmd.teleportId == 2);
}

TEST_CASE("a hits block left mid-write (GTA died while writing it): the next hit starts a clean block") {
  shm = {}; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350");
  hits.seq = 7;            // odd: the old GTA never finished its write
  hits.count = 123456;     // whatever was half written
  for (float& v : hits.impulse) v = NAN;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", nullptr, &hits);
  acWrite({0, 30, 0}); p.tick(2.5, &shm, "", nullptr, &hits);
  g.hit = {{10, 0, 0}, {6, 0, 0}, {4, 0, 0}, {100.9f, 198, 30}, {-1, 0, 0}, {100, 200, 30}, 1300};
  g.hitPending = true;
  acWrite({0, 30, 0}); p.tick(2.516, &shm, "", nullptr, &hits);
  CHECK(hits.count == 1);
  CHECK(hits.seq % 2 == 0);
  for (int i = 3; i < 48; i++) CHECK_FALSE(std::isnan(hits.impulse[i]));  // nothing old left in the other slots
  CHECK(std::isfinite(hits.impulse[0]));
}

TEST_CASE("a tyre GTA bursts right after a hit (spikes while a cop pushes you) stays burst and goes to AC after") {
  shm = {}; cmd = {}; acBlown = 0; HitBlock hits{}; FakeGame g; Puppet p(g, "zr350");
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd, &hits);
  acWrite({0, 30, 0}); p.tick(2.5, &shm, "", &cmd, &hits);
  g.hit = {{10, 0, 0}, {6, 0, 0}, {4, 0, 0}, {100.9f, 198, 30}, {-1, 0, 0}, {100, 200, 30}, 1300};
  g.hitPending = true;
  acWrite({0, 30, 0}); p.tick(2.516, &shm, "", &cmd, &hits);  // a hit: 0.2 s quiet
  g.gtaBurst = 3;  // both fronts on the stinger
  acWrite({0, 30, 0}); p.tick(2.532, &shm, "", &cmd, &hits);
  CHECK(g.gtaBurst == 3u);  // not repaired meanwhile
  for (int i = 1; i <= 20; i++) { acWrite({0, 30, 0}); p.tick(2.532 + i * 0.016, &shm, "", &cmd, &hits); }
  CHECK(cmd.blowId == 1);
  CHECK(cmd.blowMask == 3u);
}

TEST_CASE("a trainer teleport given up (you got out while the ground loads): the AC car gets its own weight back") {
  shm = {}; cmd = {}; FakeGame g; g.factor = 3; g.cap = 95; Puppet p(g, "mule");
  g.ground = 30;
  acWrite({0, 30.5f, 0}); g.key = true; p.tick(1.0, &shm, "", &cmd);
  acWrite({1, 30.5f, 0}); p.tick(1.016, &shm, "", &cmd);
  REQUIRE(cmd.massFactor == doctest::Approx(3));
  REQUIRE(cmd.speedCapKmh == doctest::Approx(95));
  int truck = g.inVehicle;
  g.externalMove = true; g.externalPos = {500, 500, 60};
  g.hasGround = false;
  acWrite({2, 30.5f, 0}); p.tick(1.032, &shm, "", &cmd);
  REQUIRE_FALSE(p.linked());
  g.inVehicle = 0;  // out of the car while it waits
  acWrite({2, 30.5f, 0}); p.tick(1.048, &shm, "", &cmd);
  CHECK(cmd.massFactor == doctest::Approx(1));
  CHECK(cmd.speedCapKmh == doctest::Approx(0));
  CHECK(g.left == std::vector<int>{truck});  // our truck stays as an ordinary GTA car
}

TEST_CASE("F7's ground line says where you are (to look the ground up there)") {
  shm = {}; FakeGame g; Puppet p(g, "zr350");
  acWrite({1234.5f, 30, -2345.5f}); g.key = true; p.tick(1.0, &shm);
  g.diag = true; acWrite({1234.5f, 30, -2345.5f}); g.texts.clear(); p.tick(1.016, &shm);
  CHECK(g.shown("at 1234, 2346"));  // GTA x, y (AC's -z)
}

TEST_CASE("GTA damage: dents and glass by default (never wrecked), F6 switches it off at once") {
  shm = {}; FakeGame g; PuppetOptions o; Puppet p(g, "zr350", o);
  CHECK(p.options().gtaDamage);          // on unless turned off (2 Dec: the user wants it on by default)
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({1, 30, 0}); p.tick(1.016, &shm);
  REQUIRE(g.damageCalls.size() == 1);    // right after linking (prepare() made it damage-proof)
  CHECK(g.damageCalls[0] == CarDamage::kLooks);
  acWrite({2, 30, 0}); p.tick(1.032, &shm);
  CHECK(g.damageCalls.size() == 1);      // once, not every frame
  p.options().gtaDamage = false;         // F6: off
  acWrite({3, 30, 0}); p.tick(1.048, &shm);
  REQUIRE(g.damageCalls.size() == 2);
  CHECK(g.damageCalls[1] == CarDamage::kOff);
}

TEST_CASE("GTA damage off: nothing to switch after linking, the car stays damage-proof") {
  shm = {}; FakeGame g; PuppetOptions o; o.gtaDamage = false; Puppet p(g, "zr350", o);
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({1, 30, 0}); p.tick(1.016, &shm);
  acWrite({2, 30, 0}); p.tick(1.032, &shm);
  CHECK(g.damageCalls.empty());
}

TEST_CASE("5-star chase: GTA's full damage meanwhile (they can wreck you), then back to your choice") {
  for (bool choice : {true, false}) {
    CAPTURE(choice);
    shm = {}; FakeGame g; PuppetOptions o; o.gtaDamage = choice; Puppet p(g, "zr350", o);
    CarDamage after = choice ? CarDamage::kLooks : CarDamage::kOff;
    acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
    acWrite({1, 30, 0}); p.tick(1.016, &shm);
    g.damageCalls.clear();
    p.options().carDamage = true;          // main: a 5-star chase is on
    acWrite({2, 30, 0}); p.tick(1.032, &shm);
    acWrite({3, 30, 0}); p.tick(1.048, &shm);
    REQUIRE(g.damageCalls.size() == 1);    // once
    CHECK(g.damageCalls[0] == CarDamage::kFull);
    p.options().carDamage = false;
    acWrite({4, 30, 0}); p.tick(1.064, &shm);
    REQUIRE(g.damageCalls.size() == 2);
    CHECK(g.damageCalls[1] == after);
  }
}

TEST_CASE("speed boost effect: on above its speed, off again 15 km/h below it (no flicker), 0 = never") {
  for (float from : {150.f, 0.f}) {
    shm = {}; FakeGame g; PuppetOptions o; o.speedBoostFrom = from; o.speedEffects = 0; Puppet p(g, "zr350", o);
    double t = 1.0;
    auto at = [&](float kmh) {
      acSpeed = kmh;
      acWrite({0, 30, 0}); p.tick(t += 0.016, &shm);
      return !g.fx.empty() && g.fx.back().boost;
    };
    acSpeed = 88;
    acWrite({0, 30, 0}); g.key = true; p.tick(t, &shm);
    bool slow = at(140), fast = at(160), little = at(140), slower = at(130);
    acSpeed = 88;  // before any check: later tests expect it
    CHECK_FALSE(slow);
    CHECK(fast == (from > 0));
    CHECK(little == (from > 0));  // within 15 km/h of it: stays on
    CHECK_FALSE(slower);
  }
}

TEST_CASE("F8 on foot away from the AC car: a new car on the road next to you, and the AC car is moved to it") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.onFoot = true; g.footPos = {500, 600, 40}; g.footHeading = 90; g.ground = 39.5f;
  g.hasNode = true; g.node = {508, 600, 39.6f}; g.nodeHeading = 180;
  acWrite({0, 30, 0});  // the AC car is where you left the old car, far away
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  CHECK(g.spawnedModel == "zr350");
  CHECK(g.pos.x == doctest::Approx(508));  // on the road next to you, not at the AC car
  CHECK(g.pos.y == doctest::Approx(600));
  CHECK(g.inVehicle == 0);                 // you stay on foot: get in, or drive it from AC
  REQUIRE(cmd.teleportId == 1);            // and the AC car is asked over
  CHECK(cmd.pos[0] == doctest::Approx(508));
  CHECK(cmd.pos[2] == doctest::Approx(-600));
  acAck(1, 1); acWrite({508, 40.5f, -600});
  p.tick(1.1, &shm, "", &cmd);
  REQUIRE(p.linked());
  acWrite({509, 40.5f, -600}); p.tick(1.15, &shm, "", &cmd);
  CHECK(p.linked());                       // on foot: remote control
  g.key = true; acWrite({509, 40.5f, -600}); p.tick(1.2, &shm, "", &cmd);  // F8 off
  CHECK_FALSE(p.linked());
  CHECK(g.exists(7));                      // it stays
}

TEST_CASE("F8 inside a building: never spawned indoors (GTA crashed) - you out to the road first, then the car (you in it)") {
  for (bool road : {true, false}) {
    shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
    g.onFoot = true; g.indoors = true; g.footPos = {500, 600, 40};
    g.hasNode = road; g.node = {540, 600, 39.6f};
    acWrite({0, 30, 0});
    g.key = true; p.tick(1.0, &shm, "", &cmd);
    if (road) {
      // round 23: spawning a car while you were still in Trevor's house crashed GTA. You go out first, at the
      // road's edge on your side, and the car comes a moment later, once GTA has the street around you
      REQUIRE(g.moves.size() == 1);
      CHECK(g.moves[0].x == doctest::Approx(540 - kRoadEdge));
      CHECK(g.alive.empty());
      CHECK(cmd.teleportId == 0);
      acWrite({0, 30, 0}); p.tick(1.5, &shm, "", &cmd);
      CHECK(g.alive.empty());                  // still waiting
      acWrite({0, 30, 0}); p.tick(1.0 + kOutsideWait + 0.05, &shm, "", &cmd);
      CHECK(g.pos.x == doctest::Approx(540));  // on the road
      CHECK(cmd.teleportId == 1);
      CHECK(g.inVehicle == 7);                 // and you in it (2 Dec: from indoors you couldn't even see it)
      CHECK(g.moves.size() == 1);
    } else {
      CHECK(g.moves.empty());
      CHECK(g.pos.x == doctest::Approx(0));    // at the AC car, as before: you're put in it there
      CHECK(g.inVehicle == 7);
      CHECK(cmd.teleportId == 0);
    }
  }
}

TEST_CASE("F8 inside a building: still inside after going out (it didn't work) - the car on the road as before, no going round") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.onFoot = true; g.indoors = true; g.footPos = {500, 600, 40}; g.moveWorks = false;
  g.hasNode = true; g.node = {540, 600, 39.6f};
  acWrite({0, 30, 0});
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  acWrite({0, 30, 0}); p.tick(1.0 + kOutsideWait + 0.05, &shm, "", &cmd);
  CHECK(g.moves.size() == 1);
  CHECK(g.pos.x == doctest::Approx(540));
  CHECK(g.inVehicle == 7);
  CHECK(cmd.teleportId == 1);
}

TEST_CASE("F8 inside a building, then F8 again while going out: cancelled, no car comes") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.onFoot = true; g.indoors = true; g.footPos = {500, 600, 40};
  g.hasNode = true; g.node = {540, 600, 39.6f};
  acWrite({0, 30, 0});
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  g.key = true; acWrite({0, 30, 0}); p.tick(1.2, &shm, "", &cmd);
  acWrite({0, 30, 0}); p.tick(1.0 + kOutsideWait + 0.5, &shm, "", &cmd);
  CHECK(g.alive.empty());
  CHECK(cmd.teleportId == 0);
}

TEST_CASE("link steps: each part of the frame noted the first time after linking, a few frame counts, then quiet") {
  // round 24: linking the Omnis crashed GTA right after "steering known for this car" - where exactly?
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.alive.push_back(42); g.inVehicle = 42; g.pos = {100, 200, 30}; g.ground = 29.5f;
  acWrite({0, 30, 0});
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  acAck(1, 1); acWrite({100, 30.5f, -200}); p.tick(1.05, &shm, "", &cmd);
  REQUIRE(p.linked());
  auto has = [&](const std::string& s) { return std::find(g.steps.begin(), g.steps.end(), s) != g.steps.end(); };
  CHECK(g.steps.front() == "the AC car is here: linking");
  CHECK(has("first: steering"));
  CHECK(has("first: dashboard"));
  size_t once = std::count(g.steps.begin(), g.steps.end(), std::string("first: dashboard"));
  for (int i = 1; i <= 70; i++) { acWrite({100, 30.5f, -200}); p.tick(1.05 + i * 0.016, &shm, "", &cmd); }
  CHECK(std::count(g.steps.begin(), g.steps.end(), std::string("first: dashboard")) == once);  // once only
  CHECK(has("frame 1 fine"));  // (noted when the next one starts)
  CHECK(has("frame 60 fine"));
  CHECK_FALSE(g.stage.empty());
  size_t n = g.steps.size();
  for (int i = 0; i < 400; i++) { acWrite({100, 30.5f, -200}); p.tick(2.2 + i * 0.016, &shm, "", &cmd); }
  CHECK(g.steps.back() == "linked and fine for 5 s");
  CHECK(g.steps.size() <= n + 3);  // then nothing more
}

TEST_CASE("F8 on foot right by the AC car: the car comes at the AC car's place straight away, as before") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.onFoot = true; g.footPos = {5, 3, 30};
  acWrite({0, 30, 0});
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  CHECK(p.linked());
  CHECK(cmd.teleportId == 0);
}

TEST_CASE("first-person speed view: wider with speed, a bit more above 120 km/h, wanted (kept) also while slow") {
  SpeedFx slow = speedFx(1, 30, 12), at120 = speedFx(1, 120, 12), at200 = speedFx(1, 200, 12),
          fast = speedFx(1, 300, 12), off = speedFx(1, 250, 0);
  CHECK(slow.fpView);
  CHECK(slow.on);
  CHECK(slow.fovExtra == doctest::Approx(0));
  // up to 120 as before (round 24: "until 100-120 it feels good"), then half as fast again: "slightly more at
  // higher speeds"
  CHECK(at120.fovExtra == doctest::Approx(12 * 70.f / 150));
  CHECK(at200.fovExtra == doctest::Approx(12 * (70.f / 150 + 80 * 1.5f / 150)));
  CHECK(fast.fovExtra == doctest::Approx(12 * kFpMostRamp));  // no further than this
  CHECK(speedFx(1, 160, 12).fovExtra - speedFx(1, 140, 12).fovExtra >
        speedFx(1, 100, 12).fovExtra - speedFx(1, 80, 12).fovExtra);
  CHECK_FALSE(off.fpView);
  CHECK_FALSE(speedFx(1, 30, 0).on);
  CHECK_FALSE(speedFx(0, 200, 12).blur);  // speed effects 0: no blur or shake, the view still widens
}

TEST_CASE("first-person speed view: off, normal or strong (round 24: degrees said nothing)") {
  CHECK(fpViewDegrees(0) == doctest::Approx(0));
  CHECK(fpViewDegrees(1) == doctest::Approx(8));   // what the user drove with
  CHECK(fpViewDegrees(2) == doctest::Approx(12));
  CHECK(fpViewDegrees(7) == doctest::Approx(12));
  CHECK(fpViewDegrees(-1) == doctest::Approx(0));
  // an older saved "degrees wider" setting: 0 off, up to 10 normal, more strong
  CHECK(fpViewFromDegrees(0) == doctest::Approx(0));
  CHECK(fpViewFromDegrees(8) == doctest::Approx(1));
  CHECK(fpViewFromDegrees(15) == doctest::Approx(2));
}

TEST_CASE("first-person speed view: the camera's angles relative to the car, wrapped") {
  float pitch, yaw;
  relativeView(-5, 350, 2, 10, pitch, yaw);   // camera yaw 350, car heading 10
  CHECK(pitch == doctest::Approx(-7));
  CHECK(yaw == doctest::Approx(-20));
  relativeView(0, -170, 0, 175, pitch, yaw);
  CHECK(yaw == doctest::Approx(15));
}

TEST_CASE("first-person speed view: kept looking straight ahead, never GTA's sideways look (round 25)") {
  float pitch, yaw;
  // GTA's camera turned 12 degrees aside when its place was taken (after linking, or switching to first person
  // while looking to the side): ours still looks along the car
  CHECK(fpHomeView(-3, 12, pitch, yaw));
  CHECK(yaw == doctest::Approx(0));
  CHECK(pitch == doctest::Approx(-3));
  // looking well up or down: no further than kFpHomePitch
  CHECK(fpHomeView(-15, 0, pitch, yaw));
  CHECK(pitch == doctest::Approx(-kFpHomePitch));
  // looking round (behind, out of the side window): not taken at all, wait for GTA's camera to come back
  CHECK_FALSE(fpHomeView(0, 40, pitch, yaw));
  CHECK_FALSE(fpHomeView(30, 0, pitch, yaw));
}

static Vec3 between(Vec3 a, Vec3 b, float k) { return {a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k, a.z + (b.z - a.z) * k}; }

// one second is 100 frames here; the camera at `off` in the car, looking `yaw` degrees aside
static bool fpFeed(FpPlace& p, double& now, double secs, int car, Vec3 off, bool entering = false, bool look = false,
                   bool firstPerson = true) {
  bool ready = false;
  for (int i = 0, n = int(secs * 100 + 0.5); i < n; i++) ready = p.feed(now += 0.01, car, firstPerson, entering, look, off);
  return ready;
}

TEST_CASE("first-person speed view: getting back in, never the place at the door (round 29)") {
  const Vec3 seat{-0.37f, -0.2f, 0.6f}, door{-1.05f, 0.15f, 0.65f};
  FpPlace p; double now = 10;
  CHECK(fpFeed(p, now, 5, 7, seat));  // a quiet drive: the seat's place is good
  p.feed(now += 0.01, 0, true, false, false, {});  // out of the car (GTA's script then stops asking)
  now += 20;
  // back in: the first frame inside the head is still at the door, and it moves in while the door closes
  CHECK_FALSE(p.feed(now += 0.01, 7, true, true, false, door));
  bool early = false;
  for (int i = 0; i < 120; i++) {
    float k = i / 120.f;
    early |= p.feed(now += 0.01, 7, true, true, false, between(door, seat, k));
  }
  CHECK_FALSE(early);
  CHECK(fpFeed(p, now, 1.2, 7, seat));  // sitting: soon there
}

TEST_CASE("first-person speed view: a head still moving in the car is waited for, also when GTA calls it seated") {
  const Vec3 seat{-0.37f, -0.2f, 0.6f}, door{-1.05f, 0.15f, 0.65f};
  FpPlace p; double now = 10; bool early = false;
  for (int i = 0; i < 200; i++) early |= p.feed(now += 0.01, 7, true, false, false, between(door, seat, i / 200.f));
  CHECK_FALSE(early);
  CHECK(fpFeed(p, now, 1.2, 7, seat));
}

TEST_CASE("first-person speed view: waits after looking around, a view change and another car") {
  const Vec3 seat{-0.37f, -0.2f, 0.6f};
  FpPlace p; double now = 10;
  CHECK(fpFeed(p, now, 2, 7, seat));
  CHECK_FALSE(fpFeed(p, now, 0.1, 7, seat, false, true));   // looking around
  CHECK_FALSE(fpFeed(p, now, 0.5, 7, seat));
  CHECK(fpFeed(p, now, 1.0, 7, seat));
  CHECK_FALSE(fpFeed(p, now, 0.1, 7, seat, false, false, false));  // third person, and back
  CHECK_FALSE(fpFeed(p, now, 0.5, 7, seat));
  CHECK(fpFeed(p, now, 1.0, 7, seat));
  CHECK_FALSE(fpFeed(p, now, 0.5, 8, seat));  // another car
  CHECK(fpFeed(p, now, 1.0, 8, seat));
}

TEST_CASE("first-person speed view: a head that keeps bobbing on a rough road doesn't hold it up for good") {
  FpPlace p; double now = 10; bool ready = false;
  for (int i = 0; i < 400; i++) ready = p.feed(now += 0.01, 7, true, false, false, {-0.37f, -0.2f, i / 10 % 2 ? 0.66f : 0.58f});
  CHECK(ready);
}

TEST_CASE("first-person speed view: the setting reaches the effects while driving") {
  shm = {}; FakeGame g; PuppetOptions o; o.fpView = 1; Puppet p(g, "zr350", o);
  acSpeed = 120;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWrite({1, 30, 0}); p.tick(1.016, &shm);
  acSpeed = 88;  // before any check: later tests expect it
  REQUIRE_FALSE(g.fx.empty());
  CHECK(g.fx.back().fovExtra == doctest::Approx(8 * 70.f / 150));
}

TEST_CASE("measured steering: a car's result as text and back (saved per GTA model)") {
  WheelSlot s;
  s.list = 0; s.slot = 115; s.front = {0, 1}; s.share = -0.84f;
  WheelSlot back;
  REQUIRE(slotFromText(slotToText(s), back));
  CHECK(back.list == 0);
  CHECK(back.slot == 115);
  CHECK(back.front == std::vector<int>{0, 1});
  CHECK(back.share == doctest::Approx(-0.84f));
  CHECK_FALSE(slotFromText("", back));
  CHECK_FALSE(slotFromText("0,115,0.8,", back));  // no front wheels
}

TEST_CASE("measured steering: a car measured before is used straight away - no sweep") {
  FakeGame g; g.lockRad = 0.7f; g.initWheels();
  MeasuredSteering ms(g);
  WheelSlot saved;
  saved.list = 0; saved.slot = 111; saved.front = {0, 1}; saved.share = 0.84f;
  ms.start(7, 1.0, true, 0xB40, 111, &saved);
  CHECK_FALSE(ms.sweeping(1.01));
  CHECK(ms.found());
  CHECK(ms.share() == doctest::Approx(0.84f));
  CHECK_FALSE(ms.slotChanged());  // nothing new to save
  WheelSlot other = saved;
  other.slot = 99;                // saved for another slot (GTA updated): measured again
  ms.start(7, 2.0, true, 0xB40, 111, &other);
  CHECK(ms.sweeping(2.01));
}

TEST_CASE("steering: linking a car model measured before needs no measuring; a new one is saved once") {
  shm = {}; FakeGame g; g.lockRad = 40 * 0.0174533f; g.initWheels();
  PuppetOptions o; o.knownWheelList = 0xB40; o.knownWheelSlot = 111;
  o.steerByModel["zr350"] = "0,111,0.9,0;1";
  Puppet p(g, "zr350", o);
  acSpeed = 0;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  acWheels(0, 0); g.texts.clear(); p.tick(1.016, &shm);
  bool measuring = g.shown("Measuring the steering");
  int list = 0, slot = -1;
  std::string model, text;
  bool toSave = p.wheelSlotFound(list, slot, model, text);
  acSpeed = 88;  // before any check: later tests expect it
  CHECK_FALSE(measuring);
  CHECK_FALSE(toSave);
}

TEST_CASE("F8 on foot: the road spot taken by a car (traffic) - the car comes at the road's edge by you instead") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.onFoot = true; g.footPos = {500, 600, 40}; g.footHeading = 90;
  g.hasNode = true; g.node = {510, 600, 39.6f}; g.nodeHeading = 180;
  g.takenSpot = {510, 600, 39.6f};  // a taxi on the node
  acWrite({0, 30, 0});
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  CHECK(std::hypot(g.pos.x - 510, g.pos.y - 600) > 2.5f);  // not on top of it
  CHECK(std::hypot(g.pos.x - 500, g.pos.y - 600) < 10.f);  // still near you
}

TEST_CASE("F8 on foot standing right where the car would come: it comes next to you, not around you") {
  // 28 Dec, in GTA: standing on the road's own spot, the Sultan appeared around Trevor
  for (float off : {0.f, 2.f, -2.f})
    for (bool taxi : {false, true}) {
      shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
      g.onFoot = true; g.footPos = {500, 600, 40}; g.footHeading = 0;
      g.hasNode = true; g.node = {500 + off, 600, 39.6f};
      if (taxi) g.takenSpot = {500 + kBesideYou, 600, 40};  // a car to your right: then to your left
      acWrite({0, 30, 0});
      g.key = true; p.tick(1.0, &shm, "", &cmd);
      CAPTURE(off); CAPTURE(taxi);
      float d = std::hypot(g.pos.x - 500, g.pos.y - 600);
      CHECK(d >= kSpawnClear);
      CHECK(d < 10.f);
      if (taxi) CHECK(g.spotFree(g.pos, kSpawnClear));
      CHECK(cmd.pos[0] == doctest::Approx(g.pos.x));  // the AC car goes there too
    }
}

TEST_CASE("F8 on foot 3.5 m from a road spot with a taxi on it: not around you at the road's edge") {
  shm = {}; cmd = {}; FakeGame g; Puppet p(g, "zr350");
  g.onFoot = true; g.footPos = {500, 600, 40}; g.footHeading = 0;
  g.hasNode = true; g.node = {503.5f, 600, 39.6f};
  g.takenSpot = g.node;
  acWrite({0, 30, 0});
  g.key = true; p.tick(1.0, &shm, "", &cmd);
  CHECK(std::hypot(g.pos.x - 500, g.pos.y - 600) >= kSpawnClear);
  CHECK(g.spotFree(g.pos, kSpawnClear));
}

TEST_CASE("a GTA version the memory reading doesn't know: said once, plainly (GTA's own needle until an update)") {
  shm = {}; FakeGame g; PuppetOptions o; o.gameVersion = "1.0.999.1"; Puppet p(g, "zr350", o);
  g.dashWorks = false;  // the dashboard's place in GTA's memory wasn't found
  g.dashFound = false;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  int shown = 0;
  for (int i = 1; i <= 400; i++) {  // ~6 s
    g.texts.clear();
    acWrite({0, 30, 0}); p.tick(1.0 + i * 0.016, &shm);
    if (g.shown("isn't known to Los Setto yet")) shown++;
  }
  CHECK(shown > 0);
  // once: not again on the next link
  g.key = true; acWrite({0, 30, 0}); p.tick(10.0, &shm);  // off
  g.key = true; acWrite({0, 30, 0}); p.tick(10.1, &shm);  // on again
  bool again = false;
  for (int i = 1; i <= 400; i++) {
    g.texts.clear();
    acWrite({0, 30, 0}); p.tick(10.1 + i * 0.016, &shm);
    again = again || g.shown("isn't known to Los Setto yet");
  }
  CHECK_FALSE(again);
}

TEST_CASE("a known GTA version but one car's dashboard can't be read: not blamed on the GTA version (review)") {
  shm = {}; FakeGame g; PuppetOptions o; o.gameVersion = "1.0.1158.16"; Puppet p(g, "zr350", o);
  g.dashWorks = false;  // this car's values there look odd
  g.dashFound = true;   // but the places were found: GTA's version is fine
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  bool shown = false;
  for (int i = 1; i <= 400; i++) {
    g.texts.clear();
    acWrite({0, 30, 0}); p.tick(1.0 + i * 0.016, &shm);
    shown = shown || g.shown("isn't known");
  }
  CHECK_FALSE(shown);
}

TEST_CASE("a known GTA version (the dashboard found): no such message") {
  shm = {}; FakeGame g; PuppetOptions o; o.gameVersion = "1.0.889.22"; Puppet p(g, "zr350", o);
  g.dashWorks = true;
  acWrite({0, 30, 0}); g.key = true; p.tick(1.0, &shm);
  bool shown = false;
  for (int i = 1; i <= 400; i++) {
    g.texts.clear();
    acWrite({0, 30, 0}); p.tick(1.0 + i * 0.016, &shm);
    shown = shown || g.shown("isn't known");
  }
  CHECK_FALSE(shown);
}
