#include "pattern.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

std::vector<int> parsePattern(const std::string& text) {
  std::vector<int> out;
  size_t i = 0;
  while (i < text.size()) {
    if (std::isspace(static_cast<unsigned char>(text[i]))) { i++; continue; }
    if (text[i] == '?') {
      out.push_back(-1);
      i++;
      if (i < text.size() && text[i] == '?') i++;  // "??" is one byte too
      continue;
    }
    if (i + 1 >= text.size() || !std::isxdigit(static_cast<unsigned char>(text[i])) ||
        !std::isxdigit(static_cast<unsigned char>(text[i + 1])))
      return {};
    out.push_back(static_cast<int>(std::stoul(text.substr(i, 2), nullptr, 16)));
    i += 2;
    if (i < text.size() && !std::isspace(static_cast<unsigned char>(text[i]))) return {};
  }
  // a pattern must start with a known byte (the search looks for it first)
  if (!out.empty() && out[0] < 0) return {};
  return out;
}

const uint8_t* findPattern(const uint8_t* begin, size_t size, const std::vector<int>& p) {
  if (p.empty() || !begin || size < p.size()) return nullptr;
  const uint8_t first = static_cast<uint8_t>(p[0]);
  const uint8_t* last = begin + (size - p.size());
  for (const uint8_t* at = begin; at <= last; at++) {
    at = static_cast<const uint8_t*>(std::memchr(at, first, static_cast<size_t>(last - at) + 1));
    if (!at) return nullptr;
    size_t k = 1;
    while (k < p.size() && (p[k] < 0 || at[k] == static_cast<uint8_t>(p[k]))) k++;
    if (k == p.size()) return at;
  }
  return nullptr;
}

int32_t readInt32(const uint8_t* at) {
  uint32_t v = static_cast<uint32_t>(at[0]) | static_cast<uint32_t>(at[1]) << 8 | static_cast<uint32_t>(at[2]) << 16 |
               static_cast<uint32_t>(at[3]) << 24;
  int32_t s;
  std::memcpy(&s, &v, sizeof s);
  return s;
}

float defaultNeedleAtDialEnd(float dialEnd) {
  if (dialEnd <= 7000.f) return 0.84f;
  if (dialEnd < 8000.f) return 0.84f - 0.04f * (dialEnd - 7000.f) / 1000.f;
  return std::fmin(1.f, dialEnd / 10000.f);
}

float gtaRevShare(float rpm, float limiter, float scale, bool real, float dialEnd, float needleAtEnd) {
  if (!(rpm > 0)) return 0;
  if (real) {
    float end = dialEnd > 1000.f ? dialEnd : kGtaDialRpm;
    float at = needleAtEnd > 0.1f ? needleAtEnd : defaultNeedleAtDialEnd(end);
    return std::clamp(rpm / end * at * scale, 0.f, 1.2f);
  }
  float limit = limiter > 1000.f ? limiter : 7500.f;
  return std::clamp(rpm / limit * scale, 0.f, 1.f);
}

float revFixStep(float fix, float wanted, float seen, float wrote) {
  if (!(wanted >= 0) || !(seen >= 0)) return fix;
  float err = wanted - seen;
  // GTA keeps its value within its own range: past it, more would only pile up
  if (err > 0 && wrote >= 1.19f) return fix;
  return std::clamp(fix + 0.3f * err, -0.3f, 0.4f);
}

bool plausibleVehicleOffset(int offset) { return offset >= 0x200 && offset <= 0x2000 && offset % 4 == 0; }
