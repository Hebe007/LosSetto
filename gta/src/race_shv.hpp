// RaceWorld on ScriptHookV natives: keys, wanted level, AI opponents, finish blip and marker.
#pragma once
#include <functional>
#include <map>
#include <vector>
#include "race.hpp"

class ShvRaceWorld : public RaceWorld {
 public:
  // Windows key codes for kPolice, kRace, kUp, kDown, kLeft, kRight, kEnter (key_police, key_race, key_menu_*)
  int keys[8] = {0x79, 0x7A, 0x26, 0x28, 0x25, 0x27, 0x0D, 0x75};  // ..., kSettings F6
  std::string resultsFile;  // race results are appended here (next to the .asi)
  void saveResults(const std::string& text) override;
  std::function<bool()> settled;  // set by main: the link isn't busy moving the AC car
  std::function<bool(Vec3, float)> placeCar;  // set by main: both cars onto a spot (linked), else false
  bool teleportPlayer(Vec3 pos, float headingDeg) override;
  bool playerSettled() override { return !settled || settled(); }
  bool playerDeadOrArrested() override;
  bool playerUpsideDown() override;
  bool onRoad(Vec3 pos) override;
  bool spaceFree(Vec3 pos, float radius) override;
  void obstaclesNear(Vec3 at, float radius, std::vector<Obstacle>& out) override;
  void routeLine(const std::vector<Vec3>& pts) override;
  bool roadInfo(Vec3 near, Vec3& centre, int& lanes) override;
  void setRacerSpeed(int car, float ms) override;
  bool racerVisible(int car) override;
  Vec3 racerForward(int car) override;
  void pushRacer(int car, float ms) override;
  std::string loadPace() override;
  void savePace(const std::string& text) override;
  std::string paceFile;  // Documents\GtaAcLink\race_pace.txt
  std::string loadDriftBest() override;
  void drawZoneMark(Vec3 at, bool gate, float size) override;
  void saveDriftBest(const std::string& text) override;
  std::string driftBestFile;  // Documents\GtaAcLink\drift_best.txt
  void box(float cx, float cy, float w, float h, int r, int g, int b, int a) override;
  int spawnCop(Vec3 pos, float headingDeg) override;
  void chasePlayer(int car) override;
  void setCopSpeed(int car, float ms) override;
  void gtaPolice(bool cars, bool helisAndRoadblocks) override;
  float playerSpeed() override;
  void policeSeeYou() override;
  bool copSeesYou(int car) override;
  void searchArea(Vec3 centre, float radius, bool show) override;
  void damageRacer(int car, float level) override;
  int spawnRoadblock(Vec3 at, float headingDeg, bool spikes) override;
  void removeRoadblock(int id) override;
  void spikePlayer() override;
  bool pointOnScreen(Vec3 p) override;
  void textStyled(float x, float y, const std::string& s, float scale, Align a, int r, int g, int b) override;
  bool keysPaused = false;  // a new key is being chosen: no key does its own thing
  int heldKey() override;
  void blockControls() override;
  bool keyPressed(Key k) override;
  bool keyTapped(Key k) override;
  void blockPhone() override;
  int wanted() override;
  void setWanted(int stars) override;
  bool waypoint(Vec3& out) override;
  Vec3 playerPos() override;
  float playerHeadingDeg() override;
  bool groundZ(Vec3 above, float& z) override;
  int spawnRacer(const std::string& model, Vec3 pos, float headingDeg) override;
  void driveRacer(int car, Vec3 dest, float maxSpeed, int drivingStyle) override;
  void setRacerPower(int car, float mult) override;
  void setRacerSkill(int car, float ability, float aggressiveness) override;
  std::string loadRecords() override;
  void saveRecords(const std::string& text) override;
  std::string recordsFile;  // gta_race_records.txt next to the .asi
  void moveRacer(int car, Vec3 pos, float headingDeg) override;
  float racerSpeed(int car) override;
  float approxHeight(float x, float y) override;
  bool roadNode(Vec3 near, Vec3& out, float& headingDeg) override;
  bool gpsRoute(Vec3 dest, float step, std::vector<Vec3>& out) override;
  std::vector<Route> loadRoutes() override;
  void saveRoutes(const std::vector<Route>& routes) override;
  std::string routesFile;  // gta_race_routes.txt next to the .asi
  bool racerOk(int car) override;
  Vec3 racerPos(int car) override;
  void releaseRacer(int car, bool remove) override;
  void target(Vec3 pos, bool show) override;
  void drawCheckpoint(Vec3 pos, bool finish) override;
  void text(float x, float y, const std::string& s, float scale) override;
  bool askText(const std::string& start, int maxLength) override;
  int textResult(std::string& out) override;

 private:
  bool wasDown_[8] = {};
  unsigned long long heldSince_[8] = {}, lastRepeat_[8] = {};  // arrow keys repeat while held
  std::map<int, int> blips_;  // racer car -> its blip
  int copsMade_ = 0;
  int finishBlip_ = 0;
  bool ownRoute_ = false;  // a route's own line is on the map: the blip gets no GPS line of its own
  std::vector<std::pair<Vec3, int>> routeDots_;  // ... drawn as small dots along it (spot, blip)
  int searchBlip_ = 0;  // the police search circle
  struct Block { std::vector<int> cars, peds; int spikes = 0; };
  std::map<int, Block> blocks_;  // roadblocks standing
  int nextBlock_ = 1;
  unsigned long long keyboardSince_ = 0;  // when GTA's keyboard was opened (it may take a frame to show)
  // traffic for the races: GTA's vehicles near you (every 0.1 s) and the objects standing in its roads (every 0.5 s)
  // (objects a few hundred a frame: thousands at once would stutter)
  std::vector<Obstacle> trafficCars_, roadThings_, nextThings_;
  std::vector<int> thingIds_;  // GTA's objects being looked through ...
  size_t thingAt_ = 0;         // ... up to here
  unsigned long long carsAt_ = 0, thingsAt_ = 0, chunkAt_ = 0;
  struct Size { float width, length, height; };  // a model's box (metres): across, along, up
  std::map<unsigned, Size> modelSize_;
  Size modelSize(unsigned model);
  // per object: where it stood and whether that's in a road (asked once; again if it moved: GTA reuses handles)
  std::map<int, std::pair<Vec3, bool>> onRoad_;

};
