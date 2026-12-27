// GtaAcLink.asi: ScriptHookV entry point. Reads gta_link.ini next to the .asi, then ticks the puppet every frame.
#include <sstream>
#include <fstream>
#include <windows.h>
#include <shlobj.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include "game_shv.hpp"
#include "main.h"
#include "puppet.hpp"
#include "keys.hpp"
#include "race_shv.hpp"
#include "pattern.hpp"
#include "pursuit.hpp"
#include "settings.hpp"
#include "drift.hpp"
#include "fuel_shv.hpp"
#include "natives_min.hpp"
#include "telemetry.hpp"
#include "shm_win.hpp"
#include "crash_note.hpp"
#include "user_dir.hpp"

static HMODULE g_module = nullptr;

static std::string besideAsi(const char* file) {
  char path[MAX_PATH];
  GetModuleFileNameA(g_module, path, MAX_PATH);
  std::string p(path);
  return p.substr(0, p.find_last_of("\\/") + 1) + file;
}

// Your own settings (the F6 menu saves here): Documents\GtaAcLink\settings.ini. Overrides gta_link.ini and needs no
// admin rights (gta_link.ini sits in Program Files).
static std::string userDir() {
  std::string docs = documentsDir();
  if (!docs.empty()) return docs + "\\GtaAcLink";
  const char* home = std::getenv("USERPROFILE");  // Documents may be in OneDrive: the call above knows where
  return home ? std::string(home) + "\\Documents\\GtaAcLink" : besideAsi("GtaAcLink");
}
static std::string userIni() { return userDir() + "\\settings.ini"; }

static void saveUserSetting(const std::string& key, const std::string& value) {
  CreateDirectoryA(userDir().c_str(), nullptr);
  WritePrivateProfileStringA("link", key.c_str(), value.c_str(), userIni().c_str());
}

static bool dialSaved(const std::string& model, const char* what);
// Settings kept per GTA car (the dials differ per model): [dials] in settings.ini, e.g. ZR350_speed=0.85.
static float dialScale(const std::string& model, const char* what, float fallback) {
  if (model.empty()) return fallback;
  char b[64];
  GetPrivateProfileStringA("dials", (model + "_" + what).c_str(), "", b, sizeof b, userIni().c_str());
  return b[0] ? std::strtof(b, nullptr) : fallback;
}

static bool dialSaved(const std::string& model, const char* what) {
  char b[64];
  GetPrivateProfileStringA("dials", (model + "_" + what).c_str(), "", b, sizeof b, userIni().c_str());
  return b[0] != 0;
}

#ifdef _MSC_VER
#pragma comment(lib, "version.lib")  // GetFileVersionInfo
#endif

// GTA's version from its exe ("1.0.889.22"; "" if Windows can't say): for messages and the logs
static std::string gameVersion() {
  char exe[MAX_PATH] = {};
  GetModuleFileNameA(nullptr, exe, MAX_PATH);
  DWORD ignored = 0, size = GetFileVersionInfoSizeA(exe, &ignored);
  if (!size) return "";
  std::vector<char> data(size);
  if (!GetFileVersionInfoA(exe, 0, size, data.data())) return "";
  VS_FIXEDFILEINFO* fi = nullptr;
  UINT len = 0;
  if (!VerQueryValueA(data.data(), "\\", reinterpret_cast<void**>(&fi), &len) || !fi) return "";
  char b[48];
  std::snprintf(b, sizeof b, "%u.%u.%u.%u", HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS),
                HIWORD(fi->dwFileVersionLS), LOWORD(fi->dwFileVersionLS));
  return b;
}

// GTA's exe size and date: which GTA build this is (offsets found in its memory belong to one build)
static std::string gameBuild() {
  char exe[MAX_PATH] = {};
  GetModuleFileNameA(nullptr, exe, MAX_PATH);
  WIN32_FILE_ATTRIBUTE_DATA d{};
  if (!GetFileAttributesExA(exe, GetFileExInfoStandard, &d)) return "";
  char b[48];
  std::snprintf(b, sizeof b, "%lu-%lu", static_cast<unsigned long>(d.nFileSizeLow),
                static_cast<unsigned long>(d.ftLastWriteTime.dwLowDateTime));
  return b;
}

// A setting from gta_link.ini only (no longer in the F6 menu: a value saved there before is ignored)
static std::string shippedValue(const char* key, const char* fallback);

static std::string iniValue(const char* key, const char* fallback) {
  char mine[256];
  GetPrivateProfileStringA("link", key, "\x01", mine, sizeof mine, userIni().c_str());
  if (std::string(mine) != "\x01") return mine;  // set in the F6 menu
  return shippedValue(key, fallback);
}

static std::string shippedValue(const char* key, const char* fallback) {
  char path[MAX_PATH];
  GetModuleFileNameA(g_module, path, MAX_PATH);
  std::string ini(path);
  ini = ini.substr(0, ini.find_last_of("\\/") + 1) + "gta_link.ini";
  char buf[256];
  GetPrivateProfileStringA("link", key, fallback, buf, sizeof buf, ini.c_str());
  return buf;
}

// A key from gta_link.ini (key_link=F8 ...); the default when missing or not a key name.
static int iniKey(const char* key, const char* fallback, std::string* name = nullptr) {
  std::string v = iniValue(key, fallback);
  int code = keyCode(v);
  if (!code) { v = fallback; code = keyCode(fallback); }
  if (name) *name = v;
  return code;
}

// Telemetry panel drawing with GTA's rectangles and the race UI's text.
class ShvCanvas : public Canvas {
 public:
  explicit ShvCanvas(RaceWorld& ui) : ui_(ui) {}
  void rect(float cx, float cy, float w, float h, int r, int g, int b, int a) override { nat::drawRect(cx, cy, w, h, r, g, b, a); }
  void label(float x, float y, const std::string& s, float scale) override { ui_.text(x, y, s, scale); }

 private:
  RaceWorld& ui_;
};

// The drift angle bar under the drift score: -90..90 degrees, the scoring zone in green, a marker at your angle.
static void drawDriftAngle(Canvas& c, float angle, const DriftOptions& o, float y) {
  const float w = 0.22f, x0 = 0.5f - w / 2;
  auto at = [&](float deg) { return x0 + w * (std::fmax(-90.f, std::fmin(90.f, deg)) + 90.f) / 180.f; };
  c.rect(0.5f, y, w, 0.012f, 0, 0, 0, 150);
  for (int side : {-1, 1}) {  // scoring zones: minAngle .. maxScoredAngle either way
    float a = at(side * o.minAngleDeg), b = at(side * o.maxScoredAngle);
    c.rect((a + b) / 2, y, std::fabs(b - a), 0.012f, 40, 200, 70, 140);
  }
  c.rect(0.5f, y, 0.0015f, 0.018f, 255, 255, 255, 200);  // straight
  float a = std::fabs(angle);
  bool scoring = a >= o.minAngleDeg && a <= o.spinAngleDeg;
  c.rect(at(angle), y, 0.004f, 0.026f, scoring ? 255 : 200, scoring ? 220 : 200, scoring ? 40 : 200, 255);
}

static void ScriptMain() {
  ShvOptions opt;
  opt.frozen = iniValue("frozen", "0") == "1";
  opt.iniPath = besideAsi("gta_link.ini");
  opt.iniFound = GetFileAttributesA(opt.iniPath.c_str()) != INVALID_FILE_ATTRIBUTES;
  opt.engineAudio = iniValue("engine_audio", "voltic");
  opt.tyresBurst = iniValue("tyres_burst", "1") == "1";
  std::string linkName, resetName, rewindName, diagName;
  opt.keyLink = iniKey("key_link", "F8", &linkName);
  opt.keyDiag = iniKey("key_diag", "F7", &diagName);
  opt.keyReset = iniKey("key_reset", "F9", &resetName);
  opt.keyRewind = iniKey("key_rewind", "F5", &rewindName);
  ShvGame game(opt);
  game.holesFile = besideAsi("gta_link_holes.txt");
  game.stuckFile = besideAsi("gta_link_stuck.txt");
  game.hitsFile = userDir() + "\\gta_link_hits.txt";
  game.resetsFile = userDir() + "\\gta_link_resets.txt";
  game.bumpsFile = userDir() + "\\gta_link_bumps.txt";
  game.stepsFile = userDir() + "\\gta_link_steps.txt";
  setCrashNoteFile(game.stepsFile);  // a crash in our frame: which part, as the file's last line
  SharedLink shm(iniValue("shm_name", LINK_STATE_NAME));
  SharedCommand cmd(LINK_CMD_NAME);
  SharedHits hits(LINK_HITS_NAME);
  PuppetOptions po;
  po.heightTrim = std::strtof(iniValue("height_trim", "0").c_str(), nullptr);
  po.steerInvert = shippedValue("steer_invert", "0") == "1";
  po.steerScale = std::strtof(shippedValue("steer_scale", "1").c_str(), nullptr);
  po.steerInput = shippedValue("steer_input", "1") == "1";
  po.steerMatch = shippedValue("steer_match", "1") == "1";
  po.steerFullLock = iniValue("steer_full_lock", "0") == "1";
  po.wheelTurn = std::strtof(shippedValue("wheel_turn", "1.5").c_str(), nullptr);
  po.wheelTurnSeen = std::strtof(iniValue("wheel_turn_seen", "1").c_str(), nullptr);
  // where GTA keeps its wheels' angle, found before by the measured steering - only for the same GTA build
  const std::string gtaBuild = gameBuild();
  {
    char b[64];
    GetPrivateProfileStringA("memory", "build", "", b, sizeof b, userIni().c_str());
    if (gtaBuild == b) {
      GetPrivateProfileStringA("memory", "wheel_list", "0", b, sizeof b, userIni().c_str());
      po.knownWheelList = static_cast<int>(std::strtol(b, nullptr, 0));
      GetPrivateProfileStringA("memory", "wheel_slot", "-1", b, sizeof b, userIni().c_str());
      po.knownWheelSlot = static_cast<int>(std::strtol(b, nullptr, 0));
      // each model's own measured steering (round 20: linking the same car measured it every time)
      std::vector<char> all(32768);
      DWORD n = GetPrivateProfileSectionA("steer", all.data(), static_cast<DWORD>(all.size()), userIni().c_str());
      for (const char* e = all.data(); e < all.data() + n && *e; e += std::strlen(e) + 1) {
        std::string kv = e;
        size_t eq = kv.find('=');
        if (eq != std::string::npos) po.steerByModel[kv.substr(0, eq)] = kv.substr(eq + 1);
      }
    }
  }
  po.steerSoftEnd = iniValue("steer_soft_end", "1") == "1";
  po.speedEffects = std::strtof(iniValue("speed_effects", "1").c_str(), nullptr);
  po.speedBoostFrom = std::strtof(iniValue("speed_boost_from", "0").c_str(), nullptr);
  po.gtaDamage = iniValue("car_damage", "1") == "1";
  po.gameVersion = gameVersion();
  {  // first-person speed view: off / normal / strong (round 24); before, degrees wider (speed_view_fp). Strong
     // unless chosen otherwise (round 25: "really nice on strong ... should now be the default")
    std::string level = iniValue("fp_view", ""), old = iniValue("speed_view_fp", "");
    po.fpView = !level.empty() ? std::strtof(level.c_str(), nullptr)
              : !old.empty()   ? fpViewFromDegrees(std::strtof(old.c_str(), nullptr))
                               : 2.f;
  }
  po.matchCar = iniValue("match_car", "0") == "1";
  {  // your own lookalikes, before the built-in list: Documents\GtaAcLink\car_match.txt ("bmw e36 = sentinel")
    std::ifstream in(userDir() + "\\car_match.txt");
    std::stringstream text;
    text << in.rdbuf();
    po.matchList = parseMatchList(text.str());
  }
  po.steerOffset = std::strtof(iniValue("steer_offset", "0").c_str(), nullptr);
  po.pedals = iniValue("pedals", "1") == "1";
  po.autoReset = iniValue("auto_reset", "1") == "1";
  po.steerLead = std::strtof(shippedValue("steer_lead", "0.06").c_str(), nullptr);
  po.hitStrength = std::strtof(iniValue("hit_strength", "1").c_str(), nullptr);
  po.hitSideways = std::strtof(iniValue("hit_sideways", "1").c_str(), nullptr);
  po.hitSpin = std::strtof(iniValue("hit_spin", "0.6").c_str(), nullptr);
  po.hitUsesGtaWeight = shippedValue("hit_gta_weight", "1") == "1";
  po.trafficPush = std::strtof(iniValue("traffic_push", "1").c_str(), nullptr);
  po.trafficWeight = std::strtof(iniValue("traffic_weight", "1.2").c_str(), nullptr);
  po.vehicleWeight = iniValue("vehicle_weight", "1") == "1";
  po.vehicleTopSpeed = iniValue("vehicle_top_speed", "1") == "1";
  po.warmTyres = iniValue("warm_tyres", "0") == "1";
  po.hitFriction = std::strtof(iniValue("hit_friction", "0.5").c_str(), nullptr);
  po.dashRpm = iniValue("dash_rpm", "1") == "1";
  po.dashRpmScale = std::strtof(iniValue("dash_rpm_scale", "1").c_str(), nullptr);
  po.dashRpmReal = shippedValue("dash_rpm_real", "1") == "1";
  po.dashRpmDialEnd = std::strtof(iniValue("dash_rpm_dial", "7000").c_str(), nullptr);
  po.dashSpeed = iniValue("dash_speed", "1") == "1";
  po.dashSpeedScale = std::strtof(iniValue("dash_speed_scale", "1").c_str(), nullptr);
  float globalRev = po.dashRpmScale, globalSpeed = po.dashSpeedScale, globalDial = po.dashRpmDialEnd;  // cars without their own
  po.linkKey = linkName;
  po.resetKey = resetName;
  po.rewindKey = rewindName;
  std::string carModel = iniValue("model", "sultan");  // the GTA car F8 links (F6's first line)
  Puppet puppet(game, carModel, po);
  RaceOptions ro;
  ro.opponents = std::atoi(iniValue("race_opponents", "3").c_str());
  if (ro.opponents < 0) ro.opponents = 0;
  if (ro.opponents > 7) ro.opponents = 7;
  std::string cars = iniValue("race_cars", "");
  if (!cars.empty()) {
    ro.cars.clear();
    size_t at = 0;
    while (at <= cars.size()) {
      size_t comma = cars.find(',', at);
      std::string c = cars.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
      c.erase(0, c.find_first_not_of(" \t"));
      c.erase(c.find_last_not_of(" \t") + 1);
      if (!c.empty()) ro.cars.push_back(c);
      if (comma == std::string::npos) break;
      at = comma + 1;
    }
    if (ro.cars.empty()) ro.cars = RaceOptions{}.cars;
  }
  ro.maxSpeed = std::strtof(iniValue("race_top_speed_kmh", "290").c_str(), nullptr) / 3.6f;
  ro.catchUp = std::strtof(iniValue("race_catch_up", "1").c_str(), nullptr);  // now the pack's strength x the level's
  ro.directorInfo = iniValue("race_director_info", "0") == "1";
  ro.startPos = std::atoi(iniValue("race_start", "0").c_str());  // 0 back of the grid, 1 middle, 2 front
  ro.power = std::strtof(iniValue("race_power", "1").c_str(), nullptr);
  ro.rejoin = iniValue("race_rejoin", "1") == "1";
  ro.teleportToStart = iniValue("race_teleport_start", "1") == "1";
  ro.drivingStyle = std::atoi(iniValue("race_driving_style", "787004").c_str());
  ro.difficulty = std::atoi(iniValue("race_difficulty", "1").c_str());  // 0 easy, 1 medium, 2 hard, 3 chaotic
  ro.laps = std::atoi(iniValue("race_laps", "3").c_str());
  if (ro.difficulty < 0 || ro.difficulty >= kDifficulties) ro.difficulty = 1;
  if (ro.laps < 1) ro.laps = 1;
  ShvRaceWorld raceWorld;
  raceWorld.settled = [&puppet] { return !puppet.moving(); };
  double frameNow = 0;  // this frame's time, for the callbacks below
  raceWorld.placeCar = [&puppet, &frameNow](Vec3 p, float h) { return puppet.placeAt(p, h, frameNow); };
  raceWorld.keys[RaceWorld::kPolice] = iniKey("key_police", "F10", &ro.policeKey);
  raceWorld.keys[RaceWorld::kRace] = iniKey("key_race", "F11", &ro.raceKey);
  raceWorld.keys[RaceWorld::kUp] = iniKey("key_menu_up", "UP");
  raceWorld.keys[RaceWorld::kDown] = iniKey("key_menu_down", "DOWN");
  raceWorld.keys[RaceWorld::kLeft] = iniKey("key_menu_left", "LEFT");
  raceWorld.keys[RaceWorld::kRight] = iniKey("key_menu_right", "RIGHT");
  raceWorld.keys[RaceWorld::kEnter] = iniKey("key_menu_enter", "ENTER");
  // your own files: Documents\GtaAcLink (Program Files can block or redirect writes)
  CreateDirectoryA(userDir().c_str(), nullptr);
  raceWorld.resultsFile = userDir() + "\\race_results.txt";
  raceWorld.routesFile = userDir() + "\\race_routes.txt";
  raceWorld.recordsFile = userDir() + "\\race_records.txt";
  raceWorld.paceFile = userDir() + "\\race_pace.txt";
  // drift tracks: best score per track + AC car (not drift_best.txt: that's the drift counter's best and total)
  raceWorld.driftBestFile = userDir() + "\\drift_track_best.txt";
  // routes and results from before they moved here (copied once; never overwrites)
  CopyFileA(besideAsi("gta_race_routes.txt").c_str(), raceWorld.routesFile.c_str(), TRUE);
  CopyFileA(besideAsi("gta_race_results.txt").c_str(), raceWorld.resultsFile.c_str(), TRUE);
  std::string settingsName;
  raceWorld.keys[RaceWorld::kSettings] = iniKey("key_settings", "F6", &settingsName);
  Race race(raceWorld, ro);
  PursuitOptions pso;
  pso.enabled = iniValue("police_pursuit", "1") == "1";
  pso.busted = iniValue("police_busted", "1") == "1";
  pso.power = std::strtof(iniValue("police_power", "1").c_str(), nullptr);
  pso.catchUp = std::strtof(iniValue("police_catch_up", "2").c_str(), nullptr);
  pso.jumpsPerMinute = std::strtof(iniValue("police_jumps", "7").c_str(), nullptr);
  pso.evadeMeters = std::strtof(iniValue("police_lose_distance", "150").c_str(), nullptr);
  pso.evadeSeconds = std::strtof(iniValue("police_lose_seconds", "10").c_str(), nullptr);
  pso.heat = iniValue("police_heat", "1") == "1";
  pso.info = iniValue("police_info", "0") == "1";
  Pursuit pursuit(raceWorld, pso);

  // the dial scales are saved for the GTA car you're in (each model's dials are drawn differently)
  std::string dialModel;
  int dialVeh = -1;
  float shownDial = 0;  // the dial end the needle's value at the end was worked out for
  auto saveSetting = [&](const std::string& k, const std::string& v) {
    if (k.empty()) return;  // a switch that isn't kept (the steering test)
    if (!dialModel.empty() &&
        (k == "dash_rpm_scale" || k == "dash_speed_scale" || k == "dash_rpm_dial" || k == "dash_needle_end")) {
      CreateDirectoryA(userDir().c_str(), nullptr);
      const char* what = k == "dash_rpm_scale"     ? "_rev"
                         : k == "dash_speed_scale" ? "_speed"
                         : k == "dash_rpm_dial"    ? "_dial"
                                                   : "_needle";
      WritePrivateProfileStringA("dials", (dialModel + what).c_str(), v.c_str(), userIni().c_str());
      return;
    }
    saveUserSetting(k, v);
  };
  SettingsMenu settings(raceWorld, saveSetting, settingsName, userIni());
  DialPrompt dialPrompt(raceWorld);
  dialPrompt.openKey = settingsName;
  bool askDials = iniValue("dash_rpm_ask", "1") == "1";
  PuppetOptions& o = puppet.options();
  // features (drift scoring, fuel, telemetry): live settings too
  bool driftOn = iniValue("drift_score", "1") == "1";
  bool driftBarOn = iniValue("drift_bar", "1") == "1";
  Drift drift;
  drift.options().startAngleDeg = std::strtof(iniValue("drift_start_angle", "20").c_str(), nullptr);
  drift.options().minAngleDeg = std::strtof(iniValue("drift_min_angle", "10").c_str(), nullptr);
  std::string driftFile = userDir() + "\\drift_best.txt";
  {
    // best combo, then the total; drift track bests found in it (a build of 1 Dec saved them here by mistake) go to
    // their own file
    std::ifstream in(driftFile);
    std::string line, tracks;
    std::vector<double> nums;
    while (std::getline(in, line)) {
      if (line.find('|') != std::string::npos) tracks += line + "\n";
      else if (!line.empty()) nums.push_back(std::atof(line.c_str()));
    }
    if (nums.size() >= 1) drift.setBest(nums[0]);
    if (nums.size() >= 2) drift.setTotal(nums[1]);  // all drifting so far
    if (!tracks.empty()) {
      std::ifstream had(raceWorld.driftBestFile);
      if (!had.good()) { std::ofstream(raceWorld.driftBestFile) << tracks; }
    }
  }
  uint32_t lastResets = 0;
  bool fuelOn = iniValue("fuel", "1") == "1";
  ShvFuelWorld fuelWorld;
  Fuel fuel(fuelWorld);
  fuel.options().pricePerLitre = std::strtof(iniValue("fuel_price", "3").c_str(), nullptr);
  bool telemetryOn = iniValue("telemetry", "1") == "1";
  bool telemetryMph = iniValue("telemetry_mph", "0") == "1";
  Telemetry telemetry;
  TelemetryOptions tele;
  tele.size = std::strtof(iniValue("telemetry_size", "0.75").c_str(), nullptr);
  tele.x = std::strtof(iniValue("telemetry_x", "0.90").c_str(), nullptr);
  tele.y = std::strtof(iniValue("telemetry_y", "0.80").c_str(), nullptr);
  ShvCanvas canvas(raceWorld);
  float trafficDensity = std::strtof(iniValue("traffic", "1").c_str(), nullptr);
  float pedDensity = std::strtof(iniValue("pedestrians", "1").c_str(), nullptr);
  static const std::vector<std::string> carList = carChoices();
  {
    SettingsMenu::Entry car;  // the first line, above every section
    car.label = "Your GTA car (Enter: type a name)";
    car.key = "model";
    car.text = &carModel;
    car.choices = &carList;
    settings.add(car);
  }
  {  // our first-person camera: GTA's own spot, no head in view, wider as you speed up (round 24: by name; round 25:
     // right under your GTA car, above every section)
    static const std::vector<std::string> kFpNames{"off", "normal", "strong"};
    SettingsMenu::Entry fp{"First-person speed view (wider at speed)", "fp_view", &o.fpView, nullptr, 0, 2, 1, 0};
    fp.names = &kFpNames;
    settings.add(fp);
  }
  // Sorted by how often they're changed (F6 audit, 2 Dec): what you switch on and off all the time first, the tuning
  // further down. Gone from the menu (gta_link.ini only, a value saved before is ignored): the old steering methods
  // (steer_match, wheel_turn, steer_scale, steer_input, steer_lead, steer_invert) and the steering test - the
  // measured steering does it all now -, the rev counter's old limiter mode (dash_rpm_real, dash_rpm_scale) and its
  // needle test, and hit_gta_weight.
  settings.heading("Quick");
  settings.add({"Traffic", "traffic", &trafficDensity, nullptr, 0, 1, 0.1f, 1});
  settings.add({"Pedestrians", "pedestrians", &pedDensity, nullptr, 0, 1, 0.1f, 1});
  settings.add({"GTA damage on your car (dents, glass; never wrecked)", "car_damage", nullptr, &o.gtaDamage});
  settings.add({"Telemetry panel", "telemetry", nullptr, &telemetryOn});
  settings.add({"Drift score", "drift_score", nullptr, &driftOn});
  settings.add({"Drift angle bar", "drift_bar", nullptr, &driftBarOn});
  settings.add({"Fuel and gas stations", "fuel", nullptr, &fuelOn});
  settings.add({"GTA car like the AC car (Shift + the link key: once)", "match_car", nullptr, &o.matchCar});
  settings.add({"Warm tyres (always at working temperature)", "warm_tyres", nullptr, &o.warmTyres});
  settings.add({"Auto reset when stuck", "auto_reset", nullptr, &o.autoReset});
  settings.heading("Look and feel");
  settings.add({"Speed effects (0 = off; blur needs GTA's Motion Blur on)", "speed_effects", &o.speedEffects, nullptr,
                0, 2, 0.1f, 1});
  settings.add({"Speed boost effect from (km/h, 0 = off; every view)", "speed_boost_from", &o.speedBoostFrom, nullptr, 0,
                300, 10, 0});
  settings.add({"Speed in mph", "telemetry_mph", nullptr, &telemetryMph});
  settings.add({"Telemetry panel size", "telemetry_size", &tele.size, nullptr, 0.4f, 1.5f, 0.05f, 2});
  settings.add({"Telemetry panel left/right", "telemetry_x", &tele.x, nullptr, 0.08f, 0.95f, 0.01f, 2});
  settings.add({"Telemetry panel up/down", "telemetry_y", &tele.y, nullptr, 0.1f, 0.95f, 0.01f, 2});
  settings.heading("Races");
  settings.add({"Opponents' power", "race_power", &race.options().power, nullptr, 0.4f, 1.5f, 0.05f, 2});
  settings.add({"Pack strength (x the level's)", "race_catch_up", &race.options().catchUp, nullptr, 0, 3, 0.1f, 1});
  settings.add({"Opponents far behind rejoin", "race_rejoin", nullptr, &race.options().rejoin});
  settings.add({"Teleport to a route's start", "race_teleport_start", nullptr, &race.options().teleportToStart});
  settings.heading("Police chase");
  settings.add({"Pursuit cars from behind (off: GTA's own police)", "police_pursuit", nullptr, &pursuit.options().enabled});
  settings.add({"Busted when boxed in and stopped", "police_busted", nullptr, &pursuit.options().busted});
  settings.add({"Chase gets harder over time (heat)", "police_heat", nullptr, &pursuit.options().heat});
  settings.add({"Police power", "police_power", &pursuit.options().power, nullptr, 0.5f, 1.5f, 0.05f, 2});
  settings.add({"Police catch-up", "police_catch_up", &pursuit.options().catchUp, nullptr, 0, 3, 0.1f, 1});
  settings.add({"Brought back up behind you (per minute)", "police_jumps", &pursuit.options().jumpsPerMinute, nullptr, 0,
                12, 1, 0});
  settings.add({"Search circle where they last saw you (m)", "police_lose_distance", &pursuit.options().evadeMeters,
                nullptr, 50, 400, 25, 0});
  settings.add({"Lose them: unseen, out of the circle (s, +5 a star)", "police_lose_seconds",
                &pursuit.options().evadeSeconds, nullptr, 3, 30, 1, 0});
  settings.heading("Drift scoring");
  settings.add({"Angle to start a drift (deg)", "drift_start_angle", &drift.options().startAngleDeg, nullptr, 5, 45, 1, 0});
  settings.add({"Angle that keeps it going (deg)", "drift_min_angle", &drift.options().minAngleDeg, nullptr, 3, 30, 1, 0});
  {
    SettingsMenu::Entry clear;
    clear.label = "Reset drift total and best combo";
    clear.act = [&drift, &race] { if (!race.driftRunning()) drift.clearScores(); };  // not mid drift track run
    settings.add(clear);
  }
  settings.heading("Car and steering");
  settings.add({"AC car weight like the GTA vehicle", "vehicle_weight", nullptr, &o.vehicleWeight});
  settings.add({"Top speed like the GTA vehicle (trucks, vans)", "vehicle_top_speed", nullptr, &o.vehicleTopSpeed});
  settings.add({"Height trim (m)", "height_trim", &o.heightTrim, nullptr, -0.3f, 0.3f, 0.01f, 2});
  settings.add({"Wheel turn (x AC's angle)", "wheel_turn_seen", &o.wheelTurnSeen, nullptr, 0.5f, 3.f, 0.05f, 2});
  settings.add({"GTA's full lock with AC's (soft end)", "steer_soft_end", nullptr, &o.steerSoftEnd});
  settings.add({"Raise GTA's lock for drift cars", "steer_full_lock", nullptr, &o.steerFullLock});
  settings.add({"Steering centre", "steer_offset", &o.steerOffset, nullptr, -0.2f, 0.2f, 0.005f, 3});
  settings.heading("Hits from GTA traffic");
  settings.add({"Hit strength", "hit_strength", &o.hitStrength, nullptr, 0, 2, 0.1f, 1});
  settings.add({"Spin from hits", "hit_spin", &o.hitSpin, nullptr, 0, 2, 0.1f, 1});
  settings.add({"Traffic weight", "traffic_weight", &o.trafficWeight, nullptr, 1, 4, 0.1f, 1});
  settings.add({"Sideways push", "hit_sideways", &o.hitSideways, nullptr, 1, 2, 0.1f, 1});
  settings.add({"Push on GTA cars", "traffic_push", &o.trafficPush, nullptr, 0, 2, 0.1f, 1});
  settings.add({"Scrape friction", "hit_friction", &o.hitFriction, nullptr, 0, 1, 0.1f, 1});
  settings.heading("GTA dashboard (first person dials)");
  settings.add({"Rev counter shows AC's rpm", "dash_rpm", nullptr, &o.dashRpm});
  settings.add({"Speedometer shows AC's speed", "dash_speed", nullptr, &o.dashSpeed});
  settings.add({"Ask each new car's rev dial", "dash_rpm_ask", nullptr, &askDials});
  settings.add({"Rev dial ends at (this car, rpm)", "dash_rpm_dial", &o.dashRpmDialEnd, nullptr, kMinDial, kMaxDial, 500,
                0});
  settings.add({"Needle onto that number (this car)", "dash_needle_end", &o.dashNeedleAtEnd, nullptr, kMinNeedle,
                kMaxNeedle, 0.01f, 2});
  settings.add({"Speedometer scale (this car)", "dash_speed_scale", &o.dashSpeedScale, nullptr, 0.5f, 2.f, 0.02f, 2});
  settings.heading("Keys");  // each applies at once and is saved as key_... in settings.ini
  auto addKey = [&settings](const char* label, const char* key, int& code, std::string& name, std::function<void()> act = {}) {
    SettingsMenu::Entry e;
    e.label = label;
    e.key = key;
    e.code = &code;
    e.text = &name;
    e.act = std::move(act);
    settings.add(e);
  };
  addKey("Link / unlink (with Shift: the lookalike)", "key_link", game.options().keyLink, o.linkKey);
  addKey("Rewind a few seconds", "key_rewind", game.options().keyRewind, o.rewindKey);
  addKey("Back on its wheels", "key_reset", game.options().keyReset, o.resetKey);
  addKey("Police chase", "key_police", raceWorld.keys[RaceWorld::kPolice], race.options().policeKey);
  addKey("Race menu", "key_race", raceWorld.keys[RaceWorld::kRace], race.options().raceKey);
  addKey("This menu", "key_settings", raceWorld.keys[RaceWorld::kSettings], settingsName, [&] {
    settings.setOpenKey(settingsName);
    dialPrompt.openKey = settingsName;
  });
  addKey("Diagnostics", "key_diag", game.options().keyDiag, diagName);
  for (RaceWorld::Key k : {RaceWorld::kUp, RaceWorld::kDown, RaceWorld::kLeft, RaceWorld::kRight, RaceWorld::kEnter})
    settings.reserveKey(raceWorld.keys[k]);
  settings.heading("Info and extras");
  settings.add({"Race director info (a line per opponent)", "race_director_info", nullptr, &race.options().directorInfo});
  settings.add({"Police info (a line per car)", "police_info", nullptr, &pursuit.options().info});
  settings.add({"Fuel price per litre ($)", "fuel_price", &fuel.options().pricePerLitre, nullptr, 0, 10, 0.5f, 1});
  settings.add({"Pass pedals to GTA (brake lights)", "pedals", nullptr, &o.pedals});
  {  // the sections you left open; at first (or only names from before the 2 Dec re-sort) Quick
    std::string open = iniValue("menu_open", "Quick");
    bool known = false;
    for (const char* h : {"Quick", "Look and feel", "Races", "Police chase", "Drift scoring", "Car and steering",
                          "Hits from GTA traffic", "GTA dashboard (first person dials)", "Keys", "Info and extras"})
      known = known || open.find(h) != std::string::npos;
    settings.setOpenSections(known ? open : "Quick");
  }
  LARGE_INTEGER freq;
  QueryPerformanceFrequency(&freq);
  while (true) {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    double now = static_cast<double>(t.QuadPart) / static_cast<double>(freq.QuadPart);
    frameNow = now;
    game.keysPaused = raceWorld.keysPaused = settings.waitingForKey();  // choosing a key: none does its own thing
    const volatile LinkState* raw = shm.get(now);
    auto linkFrame = [&] { puppet.tick(now, raw, shm.status(), cmd.get(), hits.get()); };
    runNotingCrash([](void* f) { (*static_cast<decltype(linkFrame)*>(f))(); }, &linkFrame);
    // traffic and pedestrians (GTA needs these every frame; 1 = its own amounts)
    if (trafficDensity < 0.999f) {
      nat::setVehicleDensityThisFrame(trafficDensity);
      nat::setRandomVehicleDensityThisFrame(trafficDensity);
      nat::setParkedVehicleDensityThisFrame(trafficDensity);
    }
    race.options().noTraffic = trafficDensity < 0.05f;  // races know: above easy, the whole road (round 25)
    if (pedDensity < 0.999f) {
      nat::setPedDensityThisFrame(pedDensity);
      nat::setScenarioPedDensityThisFrame(pedDensity);
    }
    // a different GTA car: its own dial scales (or the general ones)
    int dv = puppet.linked() ? puppet.vehicle() : 0;
    if (dv != dialVeh) {
      if (dialModel.empty()) {  // no car linked until now: F6 showed (and changed) the general values
        globalRev = o.dashRpmScale;
        globalSpeed = o.dashSpeedScale;
        globalDial = o.dashRpmDialEnd;
      }
      dialVeh = dv;
      dialModel = dv ? game.modelName(dv) : "";
      o.dashRpmScale = dialScale(dialModel, "rev", globalRev);
      o.dashSpeedScale = dialScale(dialModel, "speed", globalSpeed);
      // your own saved dial first, then the ones Los Setto knows (its needle value only goes with its own number)
      const KnownDial* known = dialSaved(dialModel, "dial") ? nullptr : knownDial(dialModel);
      o.dashRpmDialEnd = known ? known->end : dialScale(dialModel, "dial", globalDial);
      o.dashNeedleAtEnd =
          dialScale(dialModel, "needle", known ? known->needle : defaultNeedleAtDialEnd(o.dashRpmDialEnd));
      shownDial = o.dashRpmDialEnd;
      // a car whose rev dial isn't known yet: ask (once it's saved, never again)
      if (dv && askDials && o.dashRpm && o.dashRpmReal && !dialModel.empty() && !known &&
          !dialSaved(dialModel, "dial"))
        dialPrompt.ask(dialModel, o.dashRpmDialEnd, dialSaved(dialModel, "needle") ? o.dashNeedleAtEnd : -1.f);
      else
        dialPrompt.close();
    }
    // the dial end changed in F6: the needle's value at it starts again from what most such dials have (and this
    // car's saved one with it, so the two stay together)
    if (o.dashRpmDialEnd != shownDial) {
      shownDial = o.dashRpmDialEnd;
      o.dashNeedleAtEnd = defaultNeedleAtDialEnd(shownDial);
      if (!dialModel.empty() && dialSaved(dialModel, "needle")) {
        char v[16];
        std::snprintf(v, sizeof v, "%.2f", o.dashNeedleAtEnd);
        saveSetting("dash_needle_end", v);
      }
    }
    const LinkFrame& lf = puppet.frame();
    // the drift counter: when no race is on (if switched on in F6), and always on a drift track's run (its zones
    // count double)
    bool driftTrack = race.driftRunning();
    drift.setBonus(driftTrack ? race.driftBonus() : 1.0);
    if (puppet.linked() && lf.fresh && ((driftOn && race.state() == Race::State::Idle) || driftTrack)) {
      if (lf.resetCounter != lastResets) drift.reset(now);  // a reset or teleport in AC is not a crash: banked
      drift.update(now, lf.velAc, lf.fwdAc, lf.upAc);
      auto lines = drift.hud(now);
      bool bar = driftBarOn && std::fabs(lf.speedKmh) > drift.options().minSpeedKmh &&
                 (!lines.empty() || std::fabs(drift.angle()) > 5.f);
      if (!lines.empty() || bar) {  // a dark panel like the F6 menu's
        using A = RaceWorld::Align;
        auto rowHeight = [](const std::string& l) { return l.rfind("DRIFT", 0) == 0 ? 0.046f : 0.032f; };
        float h = 0.016f + (bar ? 0.032f : 0.f);
        for (auto& line : lines) h += rowHeight(line);
        const float top = 0.13f, w = 0.27f;
        raceWorld.box(0.5f, top + h / 2, w, h, 0, 0, 0, 165);
        float ly = top + 0.01f;
        for (auto& line : lines) {
          if (line.rfind("DRIFT", 0) == 0)  // the running combo
            raceWorld.textStyled(0.5f, ly, line, 0.55f, A::kAlignCentre, 255, 255, 255);
          else if (line.rfind("drift total", 0) == 0)  // total and best
            raceWorld.textStyled(0.5f, ly, line, 0.33f, A::kAlignCentre, 190, 190, 190);
          else  // banked, lost, new best
            raceWorld.textStyled(0.5f, ly, line, 0.4f, A::kAlignCentre, 255, 215, 70);
          ly += rowHeight(line);
        }
        if (bar) drawDriftAngle(canvas, drift.angle(), drift.options(), ly + 0.014f);
      }
    } else {
      drift.reset(now);  // scoring paused (a race, unlinked): a combo still running is banked, not lost
    }
    race.driftFeed(drift.total() + drift.combo());  // a drift track's score: from this, GO to the finish
    if (drift.bestChanged() | drift.totalChanged()) {  // best combo, then the total, kept between sessions
      if (FILE* fb = std::fopen(driftFile.c_str(), "w")) {
        std::fprintf(fb, "%.0f\n%.0f\n", drift.best(), drift.total());
        std::fclose(fb);
      }
    }
    lastResets = lf.resetCounter;
    puppet.options().hudLine = !telemetryOn;
    if (puppet.linked() && lf.fresh) telemetry.sample(now, lf.gas, lf.brake);
    if (telemetryOn && puppet.linked() && lf.fresh) {  // shown while F6 is open too, to see size and position
      TelemetryOptions to = tele;
      to.units = telemetryMph ? 2.23694f : 3.6f;
      to.unitName = telemetryMph ? "mph" : "km/h";
      telemetry.draw(canvas, lf, to);
    }
    fuelWorld.showStations(fuelOn);
    if (fuelOn && puppet.linked() && lf.fresh) {
      float add = fuel.update(now, lf.fuel, lf.maxFuel, lf.speedKmh, game.position(puppet.vehicle()));
      if (add > 0) puppet.requestFuel(add);
      float y = 0.70f;
      for (auto& line : fuel.hud()) { raceWorld.text(0.5f, y, line, 0.42f); y += 0.035f; }
    }
    o.needleHold = -1;
    // the question waits until you sit in the car (2 Dec: linked from indoors or on foot, the dial can't be seen)
    bool dialAsking = dialPrompt.isOpen() && dialVeh && nat::getVehiclePedIsIn(nat::playerPedId()) == dialVeh;
    if (dialAsking && !settings.isOpen() && !race.menuOpen()) {
      DialPrompt::Result r = dialPrompt.tick();
      o.dashRpmDialEnd = shownDial = dialPrompt.value();
      o.dashNeedleAtEnd = dialPrompt.needle();
      if (r == DialPrompt::kWaiting) o.needleHold = dialPrompt.needle();  // the needle where the last number should be
      if (r == DialPrompt::kSaved) {
        char v[16];
        std::snprintf(v, sizeof v, "%.0f", dialPrompt.value());
        saveSetting("dash_rpm_dial", v);
        if (dialPrompt.needleMoved()) {
          std::snprintf(v, sizeof v, "%.2f", dialPrompt.needle());
          saveSetting("dash_needle_end", v);
        }
      }
    }
    settings.tick(now, !race.menuOpen() && !dialAsking);
    // on the dial lines in F6: GTA's needle held where the dial's last number should be, to set it by eye
    std::string sk = settings.selectedKey();
    if (o.dashRpm && o.dashRpmReal && (sk == "dash_rpm_dial" || sk == "dash_needle_end")) {
      o.needleHold = o.dashNeedleAtEnd;
      raceWorld.text(0.62f, 0.9f, "Rev needle held where the dial's last number should be - not on it? Change \"Needle onto that number\"",
                     0.33f);
    }
    {  // your hits on police cars damage them (a really heavy one wrecks it or sets it on fire)
      int hitCar = 0;
      float hitSpeed = 0;
      if (puppet.takeCarHit(hitCar, hitSpeed)) pursuit.crashed(hitCar, hitSpeed);
    }
    if (puppet.linked()) pursuit.yourCar(lf.carBhp, lf.carKg);  // a quicker AC car: stronger police
    else pursuit.yourCar(0, 0);
    pursuit.tick(now, race.chaseStars());  // first: it keeps the stars if GTA tries to drop them itself
    race.setCar(puppet.linked() ? lf.carName : "");  // best times per AC car
    int wheelList = 0, wheelSlot = -1;
    std::string steerModel, steerResult;
    if (puppet.wheelSlotFound(wheelList, wheelSlot, steerModel, steerResult)) {  // measured: keep it
      char v[24];
      CreateDirectoryA(userDir().c_str(), nullptr);
      WritePrivateProfileStringA("memory", "build", gtaBuild.c_str(), userIni().c_str());
      std::snprintf(v, sizeof v, "0x%X", wheelList);
      WritePrivateProfileStringA("memory", "wheel_list", v, userIni().c_str());
      std::snprintf(v, sizeof v, "%d", wheelSlot);
      WritePrivateProfileStringA("memory", "wheel_slot", v, userIni().c_str());
      o.knownWheelList = wheelList;
      o.knownWheelSlot = wheelSlot;
      if (!steerModel.empty()) WritePrivateProfileStringA("steer", steerModel.c_str(), steerResult.c_str(), userIni().c_str());
    }
    if (!(settings.isOpen() && race.state() == Race::State::Idle)) race.tick(now);
    o.holdCar = race.holding();  // the countdown: your car waits for GO
    o.carDamage = pursuit.active() && pursuit.stars() >= 5;  // 5 stars: they can wreck you (round 18)
    puppet.setModel(carModel);   // F6's car chooser: from the next link
    o.speedFxPaused = settings.isOpen() || race.state() == Race::State::Menu;  // no shake in a menu
    scriptWait(0);
  }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH) {
    g_module = module;
    scriptRegister(module, ScriptMain);
  } else if (reason == DLL_PROCESS_DETACH) {
    scriptUnregister(module);
  }
  return TRUE;
}
