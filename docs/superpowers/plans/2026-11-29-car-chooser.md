# Car Chooser Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** F6's first line chooses the GTA car F8 links.

**Architecture:** SettingsMenu gets a text entry with a list of choices (Left/Right) and typing (Enter, through
RaceWorld::askText / textResult); main.cpp keeps the model string and hands it to the Puppet each frame.

**Tech Stack:** C++20, doctest.

**Spec:** `docs/superpowers/specs/2026-11-29-car-chooser-design.md`

## Global Constraints
- First line of F6, before the first heading; label "Your GTA car (F8; Enter: type a name)"; key `model`.
- Choices: carGroups() tuners, sports, muscle, super in that order, duplicates removed.
- Typed names: trimmed, lowercase, letters/digits/underscore only, 1..32 characters; anything else keeps the old one.
- Takes effect on the next link (Puppet::setModel).

## Review Focus
- The current model isn't in the list (typed earlier, or from gta_link.ini): Left/Right start from the list's ends.
- The keyboard can't open (askText false): nothing changes, the menu keeps working.
- Typing while the menu would also react to arrow keys/Enter: the menu ignores keys until typing ends.

---

### Task 1: The chooser
**Files:** Modify `gta/src/settings.hpp/.cpp`, `gta/src/puppet.hpp`, `gta/src/main.cpp`, `gta/src/race.hpp`
(export a `carChoices()` helper next to carGroups); Test `tests/test_race.cpp`, `tests/test_puppet.cpp`

**Interfaces:** `SettingsMenu::Entry` gains `std::string* text = nullptr; const std::vector<std::string>* choices
= nullptr;`; `std::vector<std::string> carChoices();`; `void Puppet::setModel(const std::string&)`.

- [ ] **Step 1: Failing tests:** `"settings menu: a choice line - Left/Right step through the list, Enter types a
  name"` (first line before any heading; Right from "zr350" (in list) -> the next; saved["model"]; Enter ->
  askText; typed "Elegy2 " -> "elegy2" saved; typed "bad name!" -> unchanged; askText false -> unchanged);
  `"car choices: the race groups' cars once each"`; `"the GTA car chosen in F6 is used from the next link"`.
- [ ] **Step 2:** FAIL. **Step 3:** Implement. **Step 4:** PASS, ctest, winchk main.cpp. **Step 5:** docs
  (install.md F6 section, changelog, status, roadmap update log + count); commit, push.
