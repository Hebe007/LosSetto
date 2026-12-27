// Key names in gta_link.ini -> Windows virtual-key codes: F1..F24, A..Z, 0..9, NUM0..NUM9, UP, DOWN, LEFT, RIGHT,
// ENTER, SPACE, TAB, BACKSPACE, INSERT, DELETE, HOME, END, PAGEUP, PAGEDOWN, or a number. 0 = not a key name.
#pragma once
#include <cctype>
#include <cstdlib>
#include <string>

struct NamedKey { const char* name; int vk; };
inline constexpr NamedKey kNamedKeys[] = {
    {"UP", 0x26}, {"DOWN", 0x28}, {"LEFT", 0x25}, {"RIGHT", 0x27}, {"ENTER", 0x0D}, {"RETURN", 0x0D},
    {"SPACE", 0x20}, {"TAB", 0x09}, {"BACKSPACE", 0x08}, {"INSERT", 0x2D}, {"DELETE", 0x2E}, {"HOME", 0x24},
    {"END", 0x23}, {"PAGEUP", 0x21}, {"PAGEDOWN", 0x22}};

inline int keyCode(std::string n) {
  size_t a = n.find_first_not_of(" \t"), b = n.find_last_not_of(" \t");
  if (a == std::string::npos) return 0;
  n = n.substr(a, b - a + 1);
  for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  if (n.size() == 1 && ((n[0] >= 'A' && n[0] <= 'Z') || (n[0] >= '0' && n[0] <= '9'))) return n[0];
  if (n.size() >= 2 && n[0] == 'F' && std::isdigit(static_cast<unsigned char>(n[1]))) {
    int f = std::atoi(n.c_str() + 1);
    return f >= 1 && f <= 24 ? 0x6F + f : 0;
  }
  if (n.rfind("NUM", 0) == 0 && n.size() == 4 && std::isdigit(static_cast<unsigned char>(n[3]))) return 0x60 + (n[3] - '0');
  for (auto& k : kNamedKeys) if (n == k.name) return k.vk;
  if (std::isdigit(static_cast<unsigned char>(n[0]))) {
    int v = std::atoi(n.c_str());
    return v > 0 && v < 256 ? v : 0;
  }
  return 0;
}

// The name keyCode() reads back as this key; "" for a key without one (Esc, Shift, Ctrl, the mouse ...)
inline std::string keyName(int code) {
  if ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9')) return std::string(1, static_cast<char>(code));
  if (code >= 0x70 && code <= 0x87) return "F" + std::to_string(code - 0x6F);
  if (code >= 0x60 && code <= 0x69) return "NUM" + std::to_string(code - 0x60);
  for (auto& k : kNamedKeys) if (code == k.vk) return k.name;
  return "";
}
