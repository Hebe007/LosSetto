#include "hud_shv.hpp"
#include <algorithm>
#include "natives_min.hpp"

namespace {
// One text piece holds at most 99 characters: longer text goes in as several pieces of a label with room for them
// (never cutting a ~n~ style code in half).
const char* labelFor(const std::string& t) { return t.size() <= 99 ? "STRING" : "CELL_EMAIL_BCON"; }
void addPieces(const std::string& text) {
  if (text.size() <= 99) { nat::addTextComponentSubstringPlayerName(text.c_str()); return; }
  size_t at = 0;
  for (int piece = 0; piece < 10 && at < text.size(); piece++) {
    size_t n = std::min<size_t>(90, text.size() - at);
    if (at + n < text.size()) {
      size_t tildes = 0;
      for (size_t i = at; i < at + n; i++) tildes += text[i] == '~';
      while (n > 1 && tildes % 2) tildes -= text[at + --n] == '~';  // inside a ~...~ code: cut before it
    }
    nat::addTextComponentSubstringPlayerName(text.substr(at, n).c_str());
    at += n;
  }
}
}  // namespace

void hudText(float x, float y, const std::string& text, float scale, int r, int g, int b) {
  if (text.empty()) return;
  int lines = 1;
  for (size_t p = text.find("~n~"); p != std::string::npos; p = text.find("~n~", p + 3)) lines++;
  nat::setTextFont(4);
  nat::setTextScale(0.0f, scale);
  nat::beginTextCommandGetScreenWidthOfDisplayText(labelFor(text));
  addPieces(text);
  float w = std::min(0.98f, nat::endTextCommandGetScreenWidthOfDisplayText(TRUE));
  float lineH = scale * 0.075f, h = lineH * static_cast<float>(lines) + 0.008f, bw = w + 0.016f;
  float cy = y - 0.004f + h / 2;
  nat::drawRect(x, cy, bw, h, 0, 0, 0, 190);
  nat::drawRect(x - bw / 2 + 0.002f, cy, 0.004f, h, r, g, b, 255);
  nat::setTextFont(4);
  nat::setTextScale(0.0f, scale);
  nat::setTextColour(255, 255, 255, 255);
  nat::setTextDropShadow();
  nat::setTextCentre(TRUE);
  nat::beginTextCommandDisplayText(labelFor(text));
  addPieces(text);
  nat::endTextCommandDisplayText(x, y);
}
