// Pure maths shared by the GTA .asi and the tests. No Windows or game headers here.
#pragma once
#include <optional>

struct Vec3 { float x, y, z; };
struct Quat { float x, y, z, w; };

// AC is Y-up, GTA is Z-up, both metres: AC = (gta.x, gta.z, -gta.y).
Vec3 acToGta(Vec3 ac);
Vec3 gtaToAc(Vec3 gta);

// GTA quaternion whose local +Y is the car's forward and +Z its up, from AC world-space basis vectors.
Quat acBasisToGtaQuat(Vec3 acForward, Vec3 acUp);

struct Pose { Vec3 pos; Quat rot; Vec3 vel; Vec3 angVel; };  // GTA space, angVel in rad/s world
constexpr float kMaxPredictSeconds = 0.05f;
Pose predict(const Pose& p, float ageSeconds);

struct Impulse { Vec3 point; Vec3 impulse; };  // AC space, N*s
constexpr float kHitMinDv = 0.5f;            // m/s
constexpr float kHitMaxDv = 30.0f;           // m/s
constexpr float kHitResetQuietSeconds = 0.5f;
constexpr float kGravity = 9.81f;
std::optional<Impulse> hitImpulse(Vec3 vCommandedGta, Vec3 vAfterGta, float dt, float massKg,
                                  Vec3 contactPointGta, float secondsSinceReset);

// A GTA car or pedestrian hitting ours, worked out as a collision of two bodies. (GTA's own push on our car can't be
// used as it is: we press our car back into the other one every frame, and GTA pushes it out again every frame.)
// GTA's push gives the direction; the masses and how fast the two closed in give the size, once per contact.
// vBefore/vAfter: our velocity before/after GTA's physics step; vOther: the other's velocity after it;
// away: from the other's centre to ours (used when GTA's push is too small to tell a direction).
// restitution: 0 = the cars stay together, 1 = a perfect bounce. Returns our change of velocity, horizontal, GTA space.
constexpr float kHitRestitution = 0.2f;  // how much of the closing speed comes back (0.35 until 2 Dec: a parked car
                                         // shoved you back; real crashes at these speeds are closer to 0.1-0.2)
// r1, r2: from each car's centre to where they touched (horizontal). An off-centre hit also turns the cars, so less of
// it goes into pushing them (a glancing corner hit is far gentler than one through both centres); 0 = through them.
// friction: cars scraping along each other also drag each other along the contact (at most friction x the push
// apart); 0 = only the push apart.
// body: bodyNormal of the two cars (zero if unknown). GTA's push sometimes points where the bodies can't push: two
// wheels clipping as cars pass shove them along the road, and the pass would count as a head-on crash. If the cars are
// sliding past each other, the bodies' direction is used (*snag set to true if GTA's was more than 45 degrees off).
// square: squareNormal of the two cars (zero if it's no such crash). GTA's push of the first frame can point almost
// sideways while you drive straight into a car; then only that little sideways part counted, and you plowed through
// (25 Dec: 109 -> 103 km/h into a standing car). If GTA's direction takes less than kSquareShare of the speed the cars
// met with along square, square is used (*turned set to true).
constexpr float kSquareShare = 0.8f;
constexpr float kOncomingFriction = 0.8f;  // cars going opposite ways that touch: corners snag (not a 0.3 scrape)
constexpr float kScrapeDrag = 0.05f;  // a scrape takes at least this x friction x how fast they slide past each other ...
constexpr float kScrapeMost = 0.9f;   // m/s: ... and that at most (3 km/h a touch: noticeable, no crash)
constexpr float kBesideShare = 0.7f;  // two cars this much of the way to just touching along an axis are beside each other on it
constexpr float kFrontArm = 1.2f;  // m: a touch this far ahead of your middle (along your way) is your front: corners catch
constexpr float kYawInertiaPerKg = 1.9f;  // a car's yaw inertia / mass: (length^2 + width^2) / 12, ~4.5 x 1.9 m
// otherIsBefore: vOther is the other's velocity from before the crash (not worked out from GTA's push)
Vec3 collisionDv(Vec3 vBefore, Vec3 vAfter, Vec3 vOther, float myMass, float otherMass, Vec3 away,
                 float restitution = kHitRestitution, Vec3 r1 = {0, 0, 0}, Vec3 r2 = {0, 0, 0}, float friction = 0,
                 Vec3 body = {0, 0, 0}, bool* snag = nullptr, bool otherIsBefore = false,
                 Vec3 square = {0, 0, 0}, bool* turned = nullptr);

// The other car's side of the same crash (momentum: m1 dv1 = -m2 dv2). GTA's own physics step already gave it a
// little (push x share, as in collisionDv); returns the rest of its change of velocity (GTA space, horizontal) and its
// change of yaw rate (rad/s, from where it was hit: contact vs its centre), both x strength.
// ourDv: our change of velocity from collisionDv; push: vAfter - vBefore of our car; m2eff: its weight as collisionDv
// used it (with its tyres' resistance), m2: its real weight.
struct OtherPush { Vec3 dv; float spin; };
OtherPush otherResponse(Vec3 ourDv, Vec3 push, float m1, float m2eff, float m2, Vec3 contact, Vec3 otherCentre,
                        float strength);

// Where on our car a hit landed: the point on our car's box (centre, rotation, half sizes along its own x/y/z)
// in the direction of the other car's centre. GTA space.
Vec3 contactOnBox(Vec3 centre, Quat rot, Vec3 half, Vec3 otherCentre);
// Where two cars touch, seen from above: the middle of the area their boxes share (the edge of our box towards the other
// car, as contactOnBox, when they share none). The line between the middles is wrong at a corner: with the other car's
// corner in your door it points behind your middle, and the hit swung your nose into the car (26 Dec).
Vec3 touchPoint(Vec3 c1, Quat q1, Vec3 half1, Vec3 c2, Quat q2, Vec3 half2);
// The point a hit acts on: touchPoint, so a car driving into your tail turns you round and your swinging tail bounces
// back (26 Dec: "them hitting me feels a lot less nice"). Only when you drive into something nose-first (square:
// squareNormal of the two, off your nose) it's contactOnBox as before: those crashes feel right.
Vec3 hitPoint(Vec3 c1, Quat q1, Vec3 half1, Vec3 c2, Quat q2, Vec3 half2, Vec3 square);
// How much two cars drag along each other (mu = the F6 setting). GTA's push already has its own drag in it; counted twice,
// it swung your nose into the car as you came past its corner ("it catches on the corner and keeps dragging me in
// further", 26 Dec). So none is added once the cars' middles move apart (rel = our velocity minus theirs). Coming
// alongside, and in a real crash (square), it's mu: the light pull there is right.
float scrapeFriction(float mu, Vec3 c1, Vec3 c2, Vec3 rel, Vec3 square);

// Which way two cars' bodies push each other apart, seen from above: across the side of either car's box along which
// they overlap least (separating axis test). From the other car towards ours, horizontal, unit; zero if unknown.
Vec3 bodyNormal(Vec3 c1, Quat q1, Vec3 half1, Vec3 c2, Quat q2, Vec3 half2);
// GTA's push on us in a hit (vAfter - vCommanded), with any part of it that points into the other car taken out (as
// hard as it was). At corners GTA's push can point inwards, and then the hit pulled you into the other car (25 Dec:
// "exactly on the edge of either the nose or the tail ... it can propel you inwards to the car").
Vec3 outwardPush(Vec3 push, Vec3 c1, Quat q1, Vec3 half1, Vec3 c2, Quat q2, Vec3 half2);
// bodyNormal, but only for two cars side by side and pointing the same or opposite ways (within 25 degrees): passing
// each other, where clipped wheels make GTA shove along the road. Zero otherwise (T-bones, diagonal hits, rear-ends).
Vec3 passingNormal(Vec3 c1, Quat q1, Vec3 half1, Vec3 c2, Quat q2, Vec3 half2);

// Driving into a car (or being driven into): the side of either car's box the two just met on, going by how they moved
// (rel = our velocity minus theirs): the one they only just began to overlap across. From the other car towards ours,
// horizontal, unit. Zero when it's no square crash: passing or scraping (they overlap less than kSquareBeside sideways,
// as wide as the mirrors), long since into each other, pushing along slowly, or moving apart.
constexpr float kSquareBeside = 0.35f;  // m
constexpr float kSquareFrom = 3.f;      // m/s
Vec3 squareNormal(Vec3 c1, Quat q1, Vec3 half1, Vec3 c2, Quat q2, Vec3 half2, Vec3 rel);

constexpr float kOffSurfaceMeters = 5.0f;
bool isOffSurface(float acCarHeightGta, float gtaGroundZ);

// World-space angular velocity (rad/s) that turns `from` into `to` over dt seconds (shortest way).
Vec3 angularVelocity(Quat from, Quat to, float dt);
// GTA heading in degrees (0 = north/+Y, counter-clockwise, 0..360) of a GTA-space forward vector.
float gtaHeadingDeg(Vec3 forwardGta);
// True when forward/up are usable: both roughly unit length and not parallel.
bool validBasis(Vec3 forward, Vec3 up);

// Rotate a vector by a unit quaternion.
Vec3 rotate(Quat q, Vec3 v);

// Velocity that makes a physically simulated car follow a moving target: target velocity plus a correction
// proportional to the position error. snap = too far behind, teleport instead.
struct Follow { bool snap; Vec3 vel; };
Follow followVelocity(Vec3 target, Vec3 current, Vec3 targetVel, float gainPerSec, float snapMeters);
// While GTA's car rubs along another one, GTA holds it back and it falls behind AC's; the moment it came free,
// followVelocity shot it forward to make that up (26 Dec: "scraping past cars can actually still give you a speed
// boost"; AC's car gained nothing). follow = followVelocity's velocity, acVel = AC's own, taken = what GTA's physics
// took off the velocity we last gave it. Along the way you go it's at most kCatchUp + kCatchUpShare x your speed
// faster than AC's car, on top of what the other car is holding back right now (pressing into one stays as it was).
// calm: set false once it has caught up. Sideways, up/down and slowing down aren't touched.
constexpr float kCatchUp = 0.5f;  // m/s
constexpr float kCatchUpShare = 0.04f;
// scrape: it was only a scrape along a car going your way (scrapeSameWay). That costs you 2-3 km/h, so catching up 5
// km/h faster than AC put you past it faster than you came (26 Dec: "a small boost"): kScrapeCatchUp instead.
constexpr float kScrapeCatchUp = 0.3f;  // m/s
Vec3 calmCatchUp(Vec3 follow, Vec3 acVel, Vec3 taken, bool& calm, bool scrape = false);
// Side along side with a car that goes your way too (at least a third as fast): the bodies push across your way (body:
// passingNormal). Not: oncoming or parked cars, driving into one's rear or corner, or being rammed from behind.
bool scrapeSameWay(Vec3 v, Vec3 vOther, Vec3 body);
// GTA steer bias (-1 full right .. +1 full left) as a player-input value for SET_CONTROL_VALUE_NEXT_FRAME
// on the steering axis (0 = full left, 0.5 = centre, 1 = full right).
float steerInputValue(float bias);
