#include "car_match.hpp"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <sstream>

namespace {
// Popular AC cars (Kunos and common mods) and the GTA car made after them. Only clear lookalikes: anything else
// goes by kind. Models GTA can't spawn fall back to the configured car (the puppet says so).
const char* kBuiltIn = R"(
bmw m3 e30 = sentinel3
bmw m3 = sentinel
bmw m2 = cypher
bmw m4 = cypher
bmw 3.0 csl = zion3
bmw 2002 = zion3
toyota supra = jester3
toyota supra a90 = jester4
toyota gr supra = jester4
toyota ae86 = futo
toyota celica = calico
nissan skyline = elegy
nissan gt-r = elegy2
nissan gtr = elegy2
nissan gt-r r35 = elegy2
nissan gtr r35 = elegy2
nissan silvia = remus
nissan 180sx = remus
nissan 240sx = remus
nissan 350z = euros
nissan 370z = euros
datsun 240z = z190
mazda mx-5 = rt3000
mazda mx5 = rt3000
mazda miata = rt3000
mazda rx-7 = zr350
mazda rx7 = zr350
mitsubishi lancer = kuruma
mitsubishi evo = kuruma
subaru impreza = sultan2
subaru wrx = sultan
honda s2000 = rt3000
honda civic = kanjo
porsche 911 = comet2
porsche 911 gt3 = comet6
porsche 930 = comet3
porsche 918 = pfister811
porsche cayman = growler
porsche 718 = growler
porsche taycan = neon
audi r8 = ninef
audi quattro = omnis
lancia stratos = omnis
ferrari f40 = turismo2
ferrari 458 = italigtb
ferrari 488 = italigtb
ferrari 812 = italigto
ferrari 250 = stingergt
lamborghini countach = torero
lamborghini miura = monroe
lamborghini diablo = infernus2
lamborghini huracan = tempesta
lamborghini aventador = zentorno
mclaren f1 = gp1
mclaren p1 = t20
mercedes amg gt = schlagen
mercedes-amg gt = schlagen
ford mustang = dominator3
ford escort = retinue
ford gt = bullet
ford rs200 = gb200
chevrolet corvette = coquette
chevrolet corvette c8 = coquette4
chevrolet corvette c2 = coquette3
chevrolet camaro = vigero2
dodge challenger = gauntlet4
dodge charger = buffalo2
dodge viper = banshee
shelby cobra = mamba
ac cobra = mamba
ariel atom = ruston
)";

struct Pool { const char* kind; std::vector<const char*> models; };
const std::vector<Pool>& pools() {
  static const std::vector<Pool> p = {
      {"drift", {"futo", "remus", "elegy", "zr350", "euros"}},
      {"rally", {"omnis", "sultan2", "kuruma", "gb200", "calico"}},
      {"truck", {"sandking", "kamacho", "granger", "baller"}},
      {"classic", {"sentinel3", "futo", "coquette3", "retinue", "z190", "mamba", "stingergt", "zion3"}},
      {"race", {"italigtb", "comet6", "schlagen", "ninef", "jester4"}},
      {"muscle", {"dominator3", "gauntlet4", "banshee", "buffalo2", "vigero2"}},
      {"super", {"zentorno", "t20", "tempesta", "ninef", "pfister811"}},
      {"compact", {"blista", "kanjo", "brioso", "issi2"}},
      {"sports", {"jester3", "elegy2", "comet2", "sultan", "feltzer2", "carbonizzare", "rt3000"}},
  };
  return p;
}

std::string lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// words: letters, digits, '-' and '.' ("rx-7", "3.0"); '_' and everything else separate them
std::vector<std::string> words(const std::string& s) {
  std::vector<std::string> out;
  std::string w;
  for (char c : lower(s)) {
    if (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '.') w += c;
    else if (!w.empty()) { out.push_back(w); w.clear(); }
  }
  if (!w.empty()) out.push_back(w);
  return out;
}

bool has(const std::vector<std::string>& tokens, const std::string& w) {
  return std::find(tokens.begin(), tokens.end(), w) != tokens.end();
}

// the matching rule with the most words (the first of those on a tie), or nullptr
const MatchRule* best(const std::vector<MatchRule>& rules, const std::vector<std::string>& tokens) {
  const MatchRule* b = nullptr;
  for (const auto& r : rules) {
    if (r.words.empty() || (b && r.words.size() <= b->words.size())) continue;
    bool all = true;
    for (const auto& w : r.words) all = all && has(tokens, w);
    if (all) b = &r;
  }
  return b;
}

uint32_t fnv(const std::string& s) {
  uint32_t h = 2166136261u;
  for (unsigned char c : s) { h ^= c; h *= 16777619u; }
  return h;
}

std::string join(const std::vector<std::string>& v) {
  std::string s;
  for (const auto& w : v) s += (s.empty() ? "" : " ") + w;
  return s;
}
}  // namespace

std::vector<MatchRule> parseMatchList(const std::string& text) {
  std::vector<MatchRule> out;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    line = line.substr(0, line.find('#'));
    auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    MatchRule r{words(line.substr(0, eq)), ""};
    auto m = words(line.substr(eq + 1));
    if (r.words.empty() || m.size() != 1) continue;
    r.model = m[0];
    out.push_back(r);
  }
  return out;
}

const std::vector<MatchRule>& builtInMatchList() {
  static const std::vector<MatchRule> list = parseMatchList(kBuiltIn);
  return list;
}

std::string carKind(const CarInfo& car) {
  auto tags = words(car.tags);
  auto name = words(car.name + " " + car.id);
  auto tagged = [&](std::initializer_list<const char*> ws) {
    for (auto w : ws) if (has(tags, w) || has(name, w)) return true;
    return false;
  };
  std::string brand = lower(car.brand);
  float kg = car.kg >= 300 ? car.kg : 0;  // less: not a weight AC gave properly
  auto taggedOnly = [&](std::initializer_list<const char*> ws) {
    for (auto w : ws) if (has(tags, w)) return true;
    return false;
  };
  if (tagged({"drift"})) return "drift";
  if (tagged({"rally"})) return "rally";
  if (has(tags, "race") || tagged({"gt3", "gt2", "lmp"})) return "race";
  // a truck: tagged so (not just "van" in a name: Van Diemen), or heavy and slow (not a heavy fast car)
  if (taggedOnly({"truck", "suv", "pickup", "van"}) || (kg >= 2000 && (car.bhp <= 0 || car.bhp / kg < 0.15f)))
    return "truck";
  if (tagged({"vintage", "classic"}) || (car.year > 0 && car.year < 1985)) return "classic";
  bool usBrand = brand == "ford" || brand == "chevrolet" || brand == "dodge" || brand == "plymouth" ||
                 brand == "pontiac" || brand == "shelby";
  if (tagged({"muscle"}) || (usBrand && car.bhp >= 300)) return "muscle";
  if (car.bhp >= 550 || (kg > 0 && car.bhp / kg >= 0.4f)) return "super";
  if (kg > 0 && kg < 1050 && car.bhp > 0 && car.bhp < 180) return "compact";
  return "sports";
}

CarMatch matchCar(const CarInfo& car, const std::vector<MatchRule>& own) {
  auto tokens = words(car.brand + " " + car.name + " " + car.id);
  const MatchRule* r = best(own, tokens);
  if (!r) r = best(builtInMatchList(), tokens);
  if (r) return {r->model, "list: " + join(r->words)};
  std::string kind = carKind(car);
  for (const auto& p : pools())
    if (kind == p.kind) return {p.models[fnv(lower(car.id)) % p.models.size()], "kind: " + kind};
  return {"sultan", "kind: sports"};
}
