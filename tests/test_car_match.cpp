#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <set>
#include "car_match.hpp"

static CarInfo car(std::string id, std::string name, std::string brand, std::string tags, float bhp = 0, float kg = 0,
                   int year = 0) {
  CarInfo c;
  c.id = id; c.name = name; c.brand = brand; c.tags = tags; c.bhp = bhp; c.kg = kg; c.year = year;
  return c;
}

TEST_CASE("car match: the list - BMW M3 E30 is the Sentinel Classic") {
  CarMatch m = matchCar(car("bmw_m3_e30", "BMW M3 E30", "BMW", "street"), {});
  CHECK(m.model == "sentinel3");
  CHECK(m.why.find("list") != std::string::npos);
}

TEST_CASE("car match: the most specific rule wins; the player's own list first") {
  auto rules = parseMatchList("toyota supra = jester3\ntoyota supra a90 = jester4\n");
  CHECK(matchCar(car("x", "Toyota Supra A90", "Toyota", ""), rules).model == "jester4");
  CHECK(matchCar(car("x", "Toyota Supra MKIV", "Toyota", ""), rules).model == "jester3");
  auto own = parseMatchList("supra = elegy\n");
  CHECK(matchCar(car("x", "Toyota Supra MKIV", "Toyota", ""), own).model == "elegy");
  CHECK(matchCar(car("ks_mazda_rx7_spirit_r", "Mazda RX-7 Spirit R", "Mazda", ""), {}).model == "zr350");  // built in
}

static bool in(const std::string& model, std::initializer_list<const char*> pool) {
  for (auto p : pool) if (model == p) return true;
  return false;
}

TEST_CASE("car match: kinds") {
  CHECK(carKind(car("a", "Some Car", "Nobody", "street,drift,rwd")) == "drift");
  CHECK(carKind(car("a", "Rally Thing", "Nobody", "rally")) == "rally");
  CHECK(carKind(car("a", "Big", "Nobody", "", 300, 2200)) == "truck");
  CHECK(carKind(car("a", "Old", "Nobody", "", 150, 1000, 1970)) == "classic");
  CHECK(carKind(car("a", "Racer", "Nobody", "race,gt3", 500, 1300)) == "race");
  CHECK(carKind(car("a", "Pony", "Ford", "street", 450, 1700)) == "muscle");
  CHECK(carKind(car("a", "Hyper", "Nobody", "street", 650, 1500)) == "super");
  CHECK(carKind(car("a", "Tiny", "Nobody", "street", 120, 900)) == "compact");
  CHECK(carKind(car("a", "Plain", "Nobody", "street", 250, 1400)) == "sports");
  CarMatch m = matchCar(car("my_drift_mod", "Unknown Drift Mod", "Nobody", "drift"), {});
  CHECK(m.why == "kind: drift");
  CHECK(in(m.model, {"futo", "remus", "elegy", "zr350", "euros"}));
}

TEST_CASE("car match: the same AC car always gets the same GTA car") {
  CarInfo a = car("mod_car_one", "Mystery", "Nobody", "street", 250, 1400);
  CHECK(matchCar(a, {}).model == matchCar(a, {}).model);
  std::set<std::string> seen;
  for (int i = 0; i < 20; i++) seen.insert(matchCar(car("mod_" + std::to_string(i), "Mystery", "Nobody", "street", 250, 1400), {}).model);
  CHECK(seen.size() > 1);  // different cars of a kind spread over its pool
}

TEST_CASE("car match: no info at all - a sports car") {
  CarMatch m = matchCar(CarInfo{}, {});
  CHECK(m.why == "kind: sports");
  CHECK_FALSE(m.model.empty());
}

TEST_CASE("car match list: comments, blanks, bad lines skipped") {
  auto r = parseMatchList("# my cars\n\nbmw e36 = sentinel\nno equals sign\n = nomodel\nnowords =\n  Audi  RS6  =  tailgater2  \n");
  REQUIRE(r.size() == 2);
  CHECK(r[0].words == std::vector<std::string>{"bmw", "e36"});
  CHECK(r[0].model == "sentinel");
  CHECK(r[1].words == std::vector<std::string>{"audi", "rs6"});
  CHECK(r[1].model == "tailgater2");
}

TEST_CASE("car match: popular Kunos cars get their GTA lookalike") {
  CHECK(matchCar(car("ks_nissan_gtr", "Nissan GT-R NISMO", "Nissan", "street"), {}).model == "elegy2");
  CHECK(matchCar(car("ks_nissan_skyline_r34", "Nissan Skyline GT-R R34", "Nissan", "street"), {}).model == "elegy");
  CHECK(matchCar(car("datsun_240z", "Datsun 240Z", "Datsun", "street"), {}).model == "z190");
  CHECK(matchCar(car("ks_mazda_mx5_nd", "Mazda MX-5 ND", "Mazda", "street"), {}).model == "rt3000");
}

TEST_CASE("car match: no absurd kinds - a 'Van' in a name, heavy fast cars, odd weights") {
  CHECK(carKind(car("ks_van_diemen_rf94", "Van Diemen RF94", "Van Diemen", "race,open-wheel", 110, 450)) == "race");
  CHECK(carKind(car("tesla_plaid", "Tesla Model S Plaid", "Tesla", "street", 1000, 2160)) == "super");
  CHECK(carKind(car("big_suv", "Big SUV", "Nobody", "street,suv", 300, 2400)) == "truck");
  CHECK(carKind(car("lorry", "Old Lorry", "Nobody", "street", 150, 3500)) == "truck");
  CHECK(carKind(car("a", "Plain", "Nobody", "street", 250, 1.2f)) == "sports");  // a weight AC didn't give properly
}

TEST_CASE("car match: no truck or van lookalikes that would count as heavy in GTA") {
  for (int i = 0; i < 40; i++) {
    std::string m = matchCar(car("suv_" + std::to_string(i), "SUV", "Nobody", "suv", 300, 2400), {}).model;
    CHECK(m != "bison");
  }
}
