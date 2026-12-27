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

// The user's saved dials (26 Dec 2026), each checked against the dash picture in GTA's files; a car whose picture doesn't
// settle it isn't here and is asked for: BENSON, BIFF, UTILTRUC (a digital dash), BURRITO (one name, two dashes), OMNIS.
static const KnownDial kKnownDials[] = {
    {"FREIGHT2", 2500, 0.83f}, {"MIXER", 2500, 0.84f}, {"MOWER", 2500, 0.84f}, {"MULE", 2500, 0.84f},
    {"TACO", 2500, 0.84f}, {"TRACTOR2", 2500, 0.84f},
    {"PICADOR", 5000, 0.86f},
    {"BLISTA", 7000, 0.84f}, {"BRIOSO", 7000, 0.84f}, {"BUFFALO02", 7000, 0.84f}, {"COGCABRI", 7000, 0.84f},
    {"COGNOSC2", 7000, 0.84f}, {"DILETTAN", 7000, 0.84f}, {"FELON", 7000, 0.84f}, {"FELTZER", 7000, 0.84f},
    {"KANJOSJ", 7000, 0.84f}, {"PENUMBRA", 7000, 0.84f}, {"PREVION", 7000, 0.85f}, {"STRATUM", 7000, 0.84f},
    {"BLISTA2", 8000, 0.80f}, {"BLISTA3", 8000, 0.80f}, {"CLUB", 8000, 0.80f},
    {"BANSHEE", 9000, 0.90f}, {"CARTUCCIA", 9000, 0.90f}, {"EXEMPLAR", 9000, 0.90f}, {"F620", 9000, 0.90f},
    {"MASSACRO", 9000, 0.90f}, {"SENTINEL3", 9000, 0.90f}, {"TAILGATER2", 9000, 0.90f},
    {"CHINO2", 10000, 1.00f}, {"COMET5", 10000, 1.00f}, {"COQUETTE4", 10000, 1.00f}, {"DOMINATO", 10000, 1.00f},
    {"EUROSX32", 10000, 1.00f}, {"GROWLER", 10000, 1.00f}, {"ISSI3", 10000, 1.00f}, {"ITALIGTB2", 10000, 1.00f},
    {"SENTINEL", 10000, 1.00f}, {"SULTAN", 10000, 1.00f}, {"TORERO", 10000, 1.00f}, {"TORNADO", 10000, 1.00f},
    {"TORNADO2", 10000, 1.00f}, {"ZR350", 10000, 1.00f},
    {"BATI", 13000, 1.00f}, {"BF400", 13000, 1.00f},
    // no rev dial at all (electric cars show kW, quads and trains nothing): nothing to ask, the needle keeps moving as usual
    {"VOLTIC", 8000, 0.80f},
    {"RAIDEN", 7000, 0.84f}, {"BLAZER", 7000, 0.84f}, {"SANCHEZ02", 7000, 0.84f}, {"FREIGHT", 7000, 0.84f},
    {"KHANJALI", 7000, 0.84f},
};

const KnownDial* knownDial(const std::string& car) {
  std::string name = car;
  for (char& ch : name) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  for (const KnownDial& k : kKnownDials)
    if (name == k.car) return &k;
  return nullptr;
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
