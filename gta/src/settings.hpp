// In-game settings menu (F6): change settings while driving; each change applies at once and is saved
// (Documents\GtaAcLink\settings.ini, which overrides gta_link.ini). Uses the race UI for keys and text.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "race.hpp"

class SettingsMenu {
 public:
  struct Entry {
    std::string label, key;  // key: the gta_link.ini name it is saved under
    float* f = nullptr;      // a number ...
    bool* b = nullptr;       // ... or on/off
    float min = 0, max = 1, step = 0.1f;
    int decimals = 2;
    std::function<void()> act;  // ... or something to do (Enter or Left/Right twice in a row: it can't be undone)
    std::string* text = nullptr;                     // ... or a name: Left/Right step through choices,
    const std::vector<std::string>* choices = nullptr;  // Enter types one with GTA's keyboard
    const std::vector<std::string>* names = nullptr;  // a number (min, min + 1, ...) shown by these names
    int* code = nullptr;  // ... or a key: its Windows code (text: its name). Enter, then the new key; act: it changed
  };
  using Save = std::function<void(const std::string& key, const std::string& value)>;
  SettingsMenu(RaceWorld& ui, Save save, std::string openKey = "F6", std::string file = "")
      : ui_(ui), save_(std::move(save)), openKey_(std::move(openKey)), file_(std::move(file)) {}
  void add(const Entry& e) { entries_.push_back(e); }
  void heading(const std::string& title) { Entry e; e.label = title; entries_.push_back(e); }
  // allowed: false while another menu (the race menu) is open
  void tick(double now, bool allowed);
  bool isOpen() const { return open_; }
  bool waitingForKey() const { return waiting_ < entries_.size(); }  // a new key is being chosen
  void reserveKey(int code) { reserved_.push_back(code); }           // the menus' own keys: can't be chosen
  void setOpenKey(const std::string& name) { openKey_ = name; }
  // the sections shown open (titles separated by '|', as saved under "menu_open"); all others start closed
  void setOpenSections(const std::string& csv);
  // the chosen line's key while the menu is open ("" if closed): the dial settings hold GTA's needle for comparing
  std::string selectedKey() const { return open_ && sel_ < entries_.size() ? entries_[sel_].key : ""; }
  static std::string format(const Entry& e);  // as shown
  static std::string number(const Entry& e);  // a number as saved

 private:
  bool heading(size_t i) const { return !entries_[i].f && !entries_[i].b && !entries_[i].act && !entries_[i].text; }
  bool shown(size_t i) const;  // headings always; a setting while its section is open
  bool selectable(size_t i) const { return shown(i); }
  void toggleSection(size_t i);
  void move(int d);
  void chooseKey(double now);
  void draw();
  RaceWorld& ui_;
  Save save_;
  std::string openKey_, file_;
  std::vector<Entry> entries_;
  std::vector<std::string> openSections_;  // titles of the open sections
  size_t typing_ = static_cast<size_t>(-1);  // the line GTA's keyboard is typing for
  // choosing a key: the line it's for, the key pressed (0: none yet), if the Enter that began it is let go, when it
  // gives up, and why the last key was refused
  size_t waiting_ = static_cast<size_t>(-1);
  int picked_ = 0;
  bool ready_ = false;
  double waitUntil_ = 0;
  std::string refused_;
  std::vector<int> reserved_;
  bool open_ = false;
  size_t sel_ = 0;
  size_t armed_ = static_cast<size_t>(-1);  // an action asked for once: the next press does it
};

// Asks once for a new car's rev dial (the last number on its rev counter), so over time every car is known. While it
// shows, GTA's needle is held where that number should be (needle(): the needle's value there, from the dial unless
// moved). Left/Right change the number, Up/Down move the needle if it isn't on it, Enter saves, F6 asks again next time.
constexpr float kMinDial = 1000, kMaxDial = 15000;    // rev dial ends (a lorry's 2500 .. a bike's 15000)
constexpr float kMinNeedle = 0.3f, kMaxNeedle = 1.2f;  // GTA's needle value at a dial's last number
class DialPrompt {
 public:
  explicit DialPrompt(RaceWorld& ui) : ui_(ui) {}
  std::string openKey = "F6";  // the settings key's name
  // start: the dial end to begin with; needle: the needle's value at it (<= 0: worked out from the dial)
  void ask(const std::string& car, float start, float needle = -1);
  void close() { open_ = false; }
  bool isOpen() const { return open_; }
  float value() const { return value_; }
  float needle() const { return needle_; }
  bool needleMoved() const { return moved_; }  // Up/Down used: needle() is this car's own, worth saving
  const std::string& car() const { return car_; }
  enum Result { kWaiting, kSaved, kLater };
  Result tick();  // every frame while open

 private:
  RaceWorld& ui_;
  std::string car_;
  float value_ = 7000, needle_ = 0.84f;
  bool moved_ = false;
  bool open_ = false;
};
