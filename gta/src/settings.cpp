#include "settings.hpp"
#include "keys.hpp"
#include "pattern.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <vector>

std::string SettingsMenu::format(const Entry& e) {
  if (e.text) return *e.text;
  if (e.act) return "Enter";
  if (e.b) return *e.b ? "on" : "off";
  if (!e.f) return "";
  if (e.names && !e.names->empty()) {
    long k = std::lround(*e.f - e.min);
    return (*e.names)[static_cast<size_t>(std::clamp(k, 0L, static_cast<long>(e.names->size()) - 1))];
  }
  return number(e);
}

std::string SettingsMenu::number(const Entry& e) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", e.decimals, *e.f);
  return b;
}

void SettingsMenu::setOpenSections(const std::string& csv) {
  openSections_.clear();
  size_t a = 0;
  while (a <= csv.size()) {
    size_t b = csv.find('|', a);  // titles can have commas in them
    if (b == std::string::npos) b = csv.size();
    if (b > a) openSections_.push_back(csv.substr(a, b - a));
    a = b + 1;
  }
}

bool SettingsMenu::shown(size_t i) const {
  if (heading(i)) return true;
  for (size_t h = i; h-- > 0;)  // the section it's in
    if (heading(h))
      return std::find(openSections_.begin(), openSections_.end(), entries_[h].label) != openSections_.end();
  return true;  // settings before any heading
}

void SettingsMenu::toggleSection(size_t i) {
  const std::string& t = entries_[i].label;
  auto it = std::find(openSections_.begin(), openSections_.end(), t);
  if (it != openSections_.end()) openSections_.erase(it);
  else openSections_.push_back(t);
  std::string csv;  // saved in the menu's order
  for (size_t k = 0; k < entries_.size(); k++)
    if (heading(k) && std::find(openSections_.begin(), openSections_.end(), entries_[k].label) != openSections_.end())
      csv += (csv.empty() ? "" : "|") + entries_[k].label;
  save_("menu_open", csv);
}

void SettingsMenu::move(int d) {
  if (entries_.empty()) return;
  for (size_t tries = 0; tries < entries_.size(); tries++) {
    sel_ = (sel_ + entries_.size() + static_cast<size_t>(d + static_cast<int>(entries_.size()))) % entries_.size();
    if (selectable(sel_)) return;
  }
}

// Enter on a key line: the next key becomes it, once it's let go again (sooner, and it would do its new job at once)
void SettingsMenu::chooseKey(double now) {
  const size_t kNone = static_cast<size_t>(-1);
  Entry& e = entries_[waiting_];
  int held = ui_.heldKey();
  if (!ready_) {
    ready_ = held == 0;
  } else if (held) {
    if (!picked_) picked_ = held;
  } else if (picked_) {
    int code = picked_;
    picked_ = 0;
    std::string name = keyName(code);
    if (name.empty()) { waiting_ = kNone; return; }  // Esc: as it was
    if (std::find(reserved_.begin(), reserved_.end(), code) != reserved_.end()) {
      refused_ = name + " is for the menus";
      waitUntil_ = now + 10;
      return;
    }
    for (size_t i = 0; i < entries_.size(); i++)
      if (i != waiting_ && entries_[i].code && *entries_[i].code == code) {
        refused_ = name + " is taken: " + entries_[i].label;
        waitUntil_ = now + 10;
        return;
      }
    waiting_ = kNone;
    if (code == *e.code) return;
    *e.code = code;
    *e.text = name;
    save_(e.key, name);
    if (e.act) e.act();
    return;
  }
  if (now > waitUntil_) waiting_ = kNone;
}

void SettingsMenu::tick(double now, bool allowed) {
  if (open_ && typing_ < entries_.size()) {  // GTA's keyboard is up: every key is its (F6 too) until it's done
    ui_.blockPhone();
    std::string typed;
    int r = ui_.textResult(typed);
    if (r == 0) {
      ui_.text(0.5f, 0.22f, "GTA model name, e.g. elegy2 (Enter when done, Esc keeps it)", 0.45f);
      return;
    }
    Entry& t = entries_[typing_];
    typing_ = static_cast<size_t>(-1);
    std::string name;
    for (char c : typed) if (c != ' ') name += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    bool ok = r == 1 && !name.empty() && name.size() <= 32 &&
              std::all_of(name.begin(), name.end(), [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; });
    if (ok && name != *t.text) { *t.text = name; save_(t.key, name); }
    return;  // the Enter that closed the keyboard isn't the menu's
  }
  if (open_ && waitingForKey()) {  // every key is a choice now, the menu's own too
    ui_.blockPhone();
    ui_.blockControls();
    chooseKey(now);
    draw();
    return;
  }
  if (ui_.keyPressed(RaceWorld::kSettings) && (allowed || open_)) {
    open_ = !open_;
    if (open_ && !selectable(sel_)) move(1);
  }
  if (!open_ || entries_.empty()) return;
  ui_.blockPhone();
  size_t was = sel_;
  if (ui_.keyPressed(RaceWorld::kUp)) move(-1);
  if (ui_.keyPressed(RaceWorld::kDown)) move(1);
  if (sel_ != was) armed_ = static_cast<size_t>(-1);
  int d = (ui_.keyPressed(RaceWorld::kRight) ? 1 : 0) - (ui_.keyPressed(RaceWorld::kLeft) ? 1 : 0);
  bool enter = ui_.keyPressed(RaceWorld::kEnter);
  Entry& e = entries_[sel_];
  if (heading(sel_)) {  // a section: Enter or Left/Right opens or closes it
    if (d || enter) toggleSection(sel_);
  } else if (e.code) {  // a key: Enter, then the new one
    if (enter) {
      waiting_ = sel_;
      picked_ = 0;
      ready_ = false;
      refused_.clear();
      waitUntil_ = now + 10;
    }
  } else if (e.text) {  // a name: Left/Right through the choices, Enter types one
    if (d && e.choices && !e.choices->empty()) {
      const auto& c = *e.choices;
      auto it = std::find(c.begin(), c.end(), *e.text);
      size_t n = c.size(), k;
      if (it == c.end()) k = d > 0 ? 0 : n - 1;  // not in the list: from its start or end
      else k = (static_cast<size_t>(it - c.begin()) + n + static_cast<size_t>(d + static_cast<int>(n))) % n;
      *e.text = c[k];
      save_(e.key, *e.text);
    } else if (enter && ui_.askText(*e.text, 32)) {
      typing_ = sel_;
    }
  } else if (e.act && (d || enter)) {
    if (armed_ == sel_) { e.act(); armed_ = static_cast<size_t>(-1); }
    else armed_ = sel_;
  } else if (d && e.b) {
    *e.b = !*e.b;
    save_(e.key, *e.b ? "1" : "0");
  } else if (d && e.f) {
    float v = std::clamp(*e.f + d * e.step, e.min, e.max);
    float p = std::pow(10.f, static_cast<float>(e.decimals));
    *e.f = std::round(v * p) / p;  // no 0.30000001
    save_(e.key, number(e));  // a choice by name too: saved as its number
  }

  draw();
}

// A panel on the left like a trainer menu: a title bar, each section a coloured bar, the rows below it with the
// setting on the left and its value on the right, the chosen row highlighted.
void SettingsMenu::draw() {
  using A = RaceWorld::Align;
  static const int kSection[][3] = {{235, 130, 20}, {50, 130, 235}, {45, 170, 85}, {160, 80, 210}, {0, 160, 160},
                                    {210, 55, 55},  {220, 75, 150}, {200, 165, 25}, {70, 180, 220}};
  const float x0 = 0.03f, w = 0.30f, cx = x0 + w / 2, rowH = 0.031f;
  const size_t kLines = 18;
  // which section each row is in (for its colour), counted from the top; and the rows shown (closed sections hide
  // their settings)
  std::vector<int> section(entries_.size(), 0);
  std::vector<size_t> rows;
  int s = -1;
  for (size_t i = 0; i < entries_.size(); i++) {
    if (heading(i)) s++;
    section[i] = std::max(s, 0);
    if (shown(i)) rows.push_back(i);
  }
  size_t pos = static_cast<size_t>(std::find(rows.begin(), rows.end(), sel_) - rows.begin());
  size_t first = pos > kLines / 2 ? std::min(pos - kLines / 2, rows.size() > kLines ? rows.size() - kLines : 0) : 0;

  float y = 0.07f;
  ui_.box(cx, y + 0.025f, w, 0.05f, 15, 95, 170, 240);  // title
  ui_.textStyled(cx, y + 0.006f, "GTA AC LINK - SETTINGS", 0.55f, A::kAlignCentre, 255, 255, 255);
  y += 0.05f;
  ui_.box(cx, y + 0.014f, w, 0.028f, 0, 0, 0, 220);
  if (waitingForKey()) {
    ui_.textStyled(x0 + 0.008f, y + 0.002f, refused_.empty() ? "The new key:" : refused_, 0.32f, A::kAlignLeft, 255, 215, 70);
  } else {
    bool key = sel_ < entries_.size() && entries_[sel_].code;
    ui_.textStyled(x0 + 0.008f, y + 0.002f, "Settings apply at once", 0.32f, A::kAlignLeft, 200, 200, 200);
    ui_.textStyled(x0 + w - 0.008f, y + 0.002f, key ? "Enter: another key" : "Enter: open/close", 0.32f, A::kAlignRight, 200,
                   200, 200);
  }
  y += 0.028f;
  for (size_t r = first; r < rows.size() && r < first + kLines; r++, y += rowH) {
    size_t i = rows[r];
    const Entry& e = entries_[i];
    const int* c = kSection[section[i] % (sizeof kSection / sizeof kSection[0])];
    bool chosen = i == sel_;
    if (heading(i)) {  // a section: its colour bar, + closed / - open, white edge when chosen
      bool isOpen = std::find(openSections_.begin(), openSections_.end(), e.label) != openSections_.end();
      ui_.box(cx, y + rowH / 2, w, rowH, c[0], c[1], c[2], chosen ? 255 : 210);
      if (chosen) ui_.box(x0 + 0.002f, y + rowH / 2, 0.004f, rowH, 255, 255, 255, 255);
      ui_.textStyled(x0 + 0.010f, y + 0.003f, e.label, 0.37f, A::kAlignLeft, 255, 255, 255);
      ui_.textStyled(x0 + w - 0.008f, y + 0.003f, isOpen ? "-" : "+", 0.4f, A::kAlignRight, 255, 255, 255);
      continue;
    }
    ui_.box(cx, y + rowH / 2, w, rowH, chosen ? 235 : 0, chosen ? 235 : 0, chosen ? 235 : 0, chosen ? 235 : 175);
    ui_.box(x0 + 0.002f, y + rowH / 2, 0.004f, rowH, c[0], c[1], c[2], 255);  // the section's colour at the edge
    int t = chosen ? 20 : 255;
    ui_.textStyled(x0 + 0.012f, y + 0.004f, e.label, 0.34f, A::kAlignLeft, t, t, t);
    std::string v = e.code ? (waiting_ == i ? "press a key..." : format(e))
                    : e.act ? (armed_ == i ? "Enter again to do it" : "Enter")
                    : chosen ? "< " + format(e) + " >" : format(e);
    int r2 = t, g = t, b = t;
    if (e.b && !chosen) { r2 = *e.b ? 90 : 230; g = *e.b ? 220 : 90; b = *e.b ? 110 : 90; }  // on green, off red
    ui_.textStyled(x0 + w - 0.008f, y + 0.004f, v, 0.34f, A::kAlignRight, r2, g, b);
  }
  ui_.box(cx, y + 0.016f, w, 0.032f, 0, 0, 0, 220);
  ui_.textStyled(cx, y + 0.004f, waitingForKey() ? "Press the new key   Esc keeps " + *entries_[waiting_].text
                                                 : "Up/Down choose   Left/Right change   " + openKey_ + " close",
                 0.3f, A::kAlignCentre, 220, 220, 220);
  if (!file_.empty()) ui_.textStyled(cx, y + 0.034f, "saved to " + file_, 0.26f, A::kAlignCentre, 180, 180, 180);
}

void DialPrompt::ask(const std::string& car, float start, float needle) {
  car_ = car;
  value_ = start;
  moved_ = needle > 0.1f;
  needle_ = moved_ ? needle : defaultNeedleAtDialEnd(start);
  open_ = true;
}

DialPrompt::Result DialPrompt::tick() {
  if (!open_) return kLater;
  ui_.blockPhone();
  if (ui_.keyPressed(RaceWorld::kSettings)) { open_ = false; return kLater; }
  int d = (ui_.keyPressed(RaceWorld::kRight) ? 1 : 0) - (ui_.keyPressed(RaceWorld::kLeft) ? 1 : 0);
  if (d) {  // another number: the needle goes to where that one is on most dials
    value_ = std::clamp(value_ + d * 500.f, kMinDial, kMaxDial);
    needle_ = defaultNeedleAtDialEnd(value_);
    moved_ = false;
  }
  int n = (ui_.keyPressed(RaceWorld::kUp) ? 1 : 0) - (ui_.keyPressed(RaceWorld::kDown) ? 1 : 0);
  if (n) {
    needle_ = std::clamp(needle_ + n * 0.01f, kMinNeedle, kMaxNeedle);
    moved_ = true;
  }
  if (ui_.keyPressed(RaceWorld::kEnter)) { open_ = false; return kSaved; }
  // a panel like the settings menu, in the dashboard section's colour
  using A = RaceWorld::Align;
  const float cx = 0.5f, w = 0.36f, top = 0.30f;
  ui_.box(cx, top + 0.017f, w, 0.034f, 160, 80, 210, 240);
  ui_.textStyled(cx, top + 0.004f, "NEW CAR: " + car_, 0.42f, A::kAlignCentre, 255, 255, 255);
  ui_.box(cx, top + 0.034f + 0.08f, w, 0.16f, 0, 0, 0, 200);
  ui_.textStyled(cx, top + 0.042f, "What's the last number on its rev dial?", 0.36f, A::kAlignCentre, 230, 230, 230);
  char b[32];
  std::snprintf(b, sizeof b, "<  %.0f rpm  >", value_);
  ui_.textStyled(cx, top + 0.072f, b, 0.6f, A::kAlignCentre, 255, 215, 70);
  ui_.textStyled(cx, top + 0.122f, "The needle now points where that number should be - not on it? Up/Down move it",
                 0.28f, A::kAlignCentre, 230, 230, 230);
  ui_.textStyled(cx, top + 0.152f, "Left/Right number   Up/Down needle   Enter save   " + openKey + " later", 0.3f,
                 A::kAlignCentre, 190, 190, 190);
  return kWaiting;
}
