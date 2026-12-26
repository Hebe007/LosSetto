// The few GTA natives we use, called by hash through the SDK's invoke<>. Hashes and parameters are from
// alloc8or/gta5-nativedb-data (natives.json); calling by hash keeps us independent of which names the
// SDK's natives.h uses.
#pragma once
#include <windows.h>
#include "main.h"
#include "types.h"
#include "nativeCaller.h"

namespace nat {
inline Ped playerPedId() { return invoke<Ped>(0xD80958FC74E988A6); }
inline Player playerId() { return invoke<Player>(0x4F8644AF03D0E0D6); }
inline BOOL isPlayerBeingArrested(Player p) { return invoke<BOOL>(0x388A47C51ABDAC8E, p, TRUE); }
inline BOOL isEntityDead(Entity e) { return invoke<BOOL>(0x5F9532F3B5CC2551, e, FALSE); }
inline BOOL doesEntityExist(Entity e) { return invoke<BOOL>(0x7239B21A38F536BA, e); }
inline Vector3 getEntityCoords(Entity e) { return invoke<Vector3>(0x3FEF770D40960D5A, e, TRUE); }
inline void setEntityCoordsNoOffset(Entity e, float x, float y, float z) {
  invoke<Void>(0x239A3351AC1DA385, e, x, y, z, FALSE, FALSE, FALSE);
}
inline void setEntityQuaternion(Entity e, float x, float y, float z, float w) { invoke<Void>(0x77B21BE7AC540F07, e, x, y, z, w); }
inline void setEntityVelocity(Entity e, float x, float y, float z) { invoke<Void>(0x1C99BB7B6E96D16F, e, x, y, z); }
inline void setEntityAngularVelocity(Entity e, float x, float y, float z) { invoke<Void>(0x8339643499D1222E, e, x, y, z); }
inline void setEntityAsMissionEntity(Entity e) { invoke<Void>(0xAD738C3085FE7E11, e, TRUE, TRUE); }
inline BOOL isPedInAnyVehicle(Ped p) { return invoke<BOOL>(0x997ABD671D25CA0B, p, FALSE); }
// the car the ped sits in, else 0: GET_VEHICLE_PED_IS_IN alone can still give the last car after getting out
// (SHVDN's Ped.CurrentVehicle checks IS_PED_IN_ANY_VEHICLE first too)
inline Vehicle getVehiclePedIsIn(Ped p) {
  return isPedInAnyVehicle(p) ? invoke<Vehicle>(0x9A9112A0FE9A4713, p, FALSE) : 0;
}
inline void setPedIntoVehicle(Ped p, Vehicle v) { invoke<Void>(0xF75B0D629E1C063D, p, v, -1); }
inline Vehicle createVehicle(Hash model, float x, float y, float z, float heading) {
  return invoke<Vehicle>(0xAF35D0D2583051B0, model, x, y, z, heading, FALSE, FALSE, FALSE);
}
inline void deleteVehicle(Vehicle* v) { invoke<Void>(0xEA386986E786A54F, v); }
inline void setVehicleEngineOn(Vehicle v, BOOL on) { invoke<Void>(0x2497C4717C8B881E, v, on, TRUE, TRUE); }
inline void requestModel(Hash h) { invoke<Void>(0x963D27A58DF860AC, h); }
inline BOOL hasModelLoaded(Hash h) { return invoke<BOOL>(0x98A4EB5D89A0C952, h); }
inline void setModelAsNoLongerNeeded(Hash h) { invoke<Void>(0xE532F5D78798DAAB, h); }
inline BOOL isModelInCdimage(Hash h) { return invoke<BOOL>(0x35B9E0803292B641, h); }
inline BOOL isModelAVehicle(Hash h) { return invoke<BOOL>(0x19AAC8F07BFEC53E, h); }
inline Hash getHashKey(const char* s) { return invoke<Hash>(0xD24D37CC275948CC, s); }
inline BOOL getGroundZFor3dCoord(float x, float y, float z, float* out) {
  return invoke<BOOL>(0xC906A7DAB05C8D2B, x, y, z, out, FALSE, FALSE);
}
inline void disableControlAction(int group, int control) { invoke<Void>(0xFE99B66D079CF6BC, group, control, TRUE); }
inline void setTextFont(int f) { invoke<Void>(0x66E0276CC5F6B9DA, f); }
inline void setTextScale(float a, float b) { invoke<Void>(0x07C837F9A01C34C9, a, b); }
inline void setTextColour(int r, int g, int b, int a) { invoke<Void>(0xBE6B23FFA53FB442, r, g, b, a); }
inline void setTextOutline() { invoke<Void>(0x2513DFB0FB8400FE); }
inline void setTextCentre(BOOL c) { invoke<Void>(0xC02F4DBFB51D988B, c); }
inline void beginTextCommandDisplayText(const char* t) { invoke<Void>(0x25FBB336DF1804CB, t); }
inline void addTextComponentSubstringPlayerName(const char* t) { invoke<Void>(0x6C188BE134E074AA, t); }
inline void endTextCommandDisplayText(float x, float y) { invoke<Void>(0xCD015E5BB0D96A57, x, y, 0); }
inline void beginTextCommandGetScreenWidthOfDisplayText(const char* t) { invoke<Void>(0x54CE8AC98E120CAB, t); }
inline float endTextCommandGetScreenWidthOfDisplayText(BOOL font) { return invoke<float>(0x85F061DA64ED2F67, font); }
inline float getEntityHeightAboveGround(Entity e) { return invoke<float>(0x1DD55701034110E5, e); }
inline BOOL setVehicleOnGroundProperly(Vehicle v) { return invoke<BOOL>(0x49733E92263139D1, v, 5.0f); }
inline void freezeEntityPosition(Entity e, BOOL on) { invoke<Void>(0x428CA6DBD1094446, e, on); }
inline BOOL hasEntityCollidedWithAnything(Entity e) { return invoke<BOOL>(0x8BAD02F0368D9E14, e); }
inline Entity getLastEntityHitByEntity(Entity e) { return invoke<Entity>(0xA75EE4F689B85391, e); }
inline Vector3 getEntityVelocity(Entity e) { return invoke<Vector3>(0x4805D2B1D8CF94A9, e); }
inline Vector3 getEntityRotationVelocity(Entity e) { return invoke<Vector3>(0x213B91045D09B983, e); }
inline BOOL isEntityAVehicle(Entity e) { return invoke<BOOL>(0x6AC7003FA6E5575E, e); }
inline BOOL isEntityAPed(Entity e) { return invoke<BOOL>(0x524AC5ECEA15343E, e); }
inline BOOL isEntityAnObject(Entity e) { return invoke<BOOL>(0x8D68C8FD0FACA94E, e); }
inline BOOL isEntityStatic(Entity e) { return invoke<BOOL>(0x1218E6886D3D8327, e); }
inline BOOL hasObjectBeenBroken(Object o) { return invoke<BOOL>(0x8ABFB70C49CC43E2, o, 0); }
inline BOOL isEntityTouchingEntity(Entity a, Entity b) { return invoke<BOOL>(0x17FFC1B2BA35A494, a, b); }
inline Vehicle getClosestVehicle(float x, float y, float z, float r, Hash model, int flags) {
  return invoke<Vehicle>(0xF73EB622C4F1689B, x, y, z, r, model, flags);
}
inline int getVehicleClass(Vehicle v) { return invoke<int>(0x29439776AAA00A62, v); }
inline void setEntityInvincible(Entity e, BOOL on) { invoke<Void>(0x3882114BDE571AD4, e, on, TRUE); }
inline void setEntityCanBeDamaged(Entity e, BOOL on) { invoke<Void>(0x1760FFA8AB074D66, e, on); }
inline void setEntityProofsAll(Entity e, BOOL on = TRUE) { invoke<Void>(0xFAEE099C6F890BB8, e, on, on, on, on, on, on, on, on); }
// SET_ENTITY_PROOFS one by one: bullets, fire, explosions, collisions, melee, steam, (p7), drowning
inline void setEntityProofs(Entity e, BOOL bullet, BOOL fire, BOOL explosion, BOOL collision, BOOL melee, BOOL steam,
                            BOOL p7, BOOL drown) {
  invoke<Void>(0xFAEE099C6F890BB8, e, bullet, fire, explosion, collision, melee, steam, p7, drown);
}
inline void setVehicleCanBeVisiblyDamaged(Vehicle v, BOOL on) { invoke<Void>(0x4C7028F78FFD3681, v, on); }
inline void setVehicleCanBreak(Vehicle v, BOOL on) { invoke<Void>(0x59BF8C3D52C92F66, v, on); }
inline void setVehicleTyresCanBurst(Vehicle v, BOOL on) { invoke<Void>(0xEB9DC3C7D8596C46, v, on); }
inline BOOL isVehicleTyreBurst(Vehicle v, int wheel, BOOL completely) { return invoke<BOOL>(0xBA291848A0815CA9, v, wheel, completely); }
inline void setVehicleTyreFixed(Vehicle v, int wheel) { invoke<Void>(0x6E13FC662B882D1D, v, wheel); }
inline void setVehicleWheelsCanBreak(Vehicle v, BOOL on) { invoke<Void>(0x29B18B4FD460CA8F, v, on); }
inline void setVehicleStrong(Vehicle v, BOOL on) { invoke<Void>(0x3E8C8727991A8A0B, v, on); }
inline void setDisableVehiclePetrolTankDamage(Vehicle v, BOOL on) { invoke<Void>(0x37C8252A7C92D017, v, on); }
inline void setVehicleEngineCanDegrade(Vehicle v, BOOL on) { invoke<Void>(0x983765856F2564F9, v, on); }
inline void setVehicleFixed(Vehicle v) { invoke<Void>(0x115722B1B9C14C1C, v); }
inline Hash getEntityModel(Entity e) { return invoke<Hash>(0x9F47B058362C84B5, e); }
inline const char* getDisplayNameFromVehicleModel(Hash m) { return invoke<const char*>(0xB215AAC32D25D019, m); }
inline void setTextJustification(int j) { invoke<Void>(0x4E096588B13FFECA, j); }  // 0 centre, 1 left, 2 right
inline void setTextWrap(float start, float end) { invoke<Void>(0x63145D9C883A1A70, start, end); }
inline void setTextDropShadow() { invoke<Void>(0x1CA3E9EAC9D93E5E); }
inline Ped createPedInsideVehicle(Vehicle v, int type, Hash model, int seat) {
  return invoke<Ped>(0x7DD959874C1FD534, v, type, model, seat, FALSE, FALSE);
}
inline void setPedAsCop(Ped p, BOOL on) { invoke<Void>(0xBB03C38DD3FB7FFD, p, on); }
inline void setVehicleSiren(Vehicle v, BOOL on) { invoke<Void>(0xF4924635A19EB37D, v, on); }
inline void taskVehicleChase(Ped driver, Entity target) { invoke<Void>(0x3C08A8E30363B353, driver, target); }
inline void setTaskVehicleChaseIdealPursuitDistance(Ped p, float d) { invoke<Void>(0x639B642FACBE4EDD, p, d); }
inline void setDriveTaskCruiseSpeed(Ped driver, float s) { invoke<Void>(0x5C9B84BD7D31D908, driver, s); }
inline void enableDispatchService(int service, BOOL on) { invoke<Void>(0xDC0F817884CDD856, service, on); }
inline void setCreateRandomCops(BOOL on) { invoke<Void>(0x102E68B2024D536D, on); }
inline void modifyVehicleTopSpeed(Vehicle v, float percent) { invoke<Void>(0x93A3996368C94158, v, percent); }
inline void reportPoliceSpottedPlayer(Player p) { invoke<Void>(0xDC64D2C53493ED12, p); }
// GTA's on-screen keyboard (6 = PC); update: -1 not shown, 0 typing, 1 done, 2 cancelled
inline void displayOnscreenKeyboard(const char* title, const char* start, int maxLength) {
  invoke<Void>(0x00DC833F2568DBF6, 6, title, "", start, "", "", "", maxLength);
}
inline BOOL isEntityOnScreen(Entity e) { return invoke<BOOL>(0xE659E47AF827484B, e); }
inline void activatePhysics(Entity e) { invoke<Void>(0x710311ADF0E20730, e); }
inline BOOL isPointOnRoad(float x, float y, float z) { return invoke<BOOL>(0x125BF4ABFC536B09, x, y, z, 0); }
inline BOOL isEntityAttached(Entity e) { return invoke<BOOL>(0xB346476EF1A64897, e); }
// up to arr[0] vehicles the ped knows of nearby, at arr[2], arr[4], ... (each in a 64-bit slot); returns how many
inline int getPedNearbyVehicles(Ped p, int* arr) { return invoke<int>(0xCFF869CBFA210D82, p, arr); }
inline float getVehicleEstimatedMaxSpeed(Vehicle v) { return invoke<float>(0x53AF99BAA671CA47, v); }  // m/s
inline int updateOnscreenKeyboard() { return invoke<int>(0x0CF2B696BBF945AE); }
inline const char* getOnscreenKeyboardResult() { return invoke<const char*>(0x8362B09B91893647); }
inline void getModelDimensions(Hash h, Vector3* mn, Vector3* mx) { invoke<Void>(0x03E8D3D5F549087A, h, mn, mx); }
inline void setVehicleSteerBias(Vehicle v, float b) { invoke<Void>(0x42A8EC77D5150CBE, v, b); }
inline void setControlValueNextFrame(int group, int control, float v) { invoke<BOOL>(0xE8A25867FBA3B05E, group, control, v); }
inline void forceUseAudioGameObject(Vehicle v, const char* audio) { invoke<Void>(0x4F0C413926060B38, v, audio); }
inline void getEntityQuaternion(Entity e, float* x, float* y, float* z, float* w) {
  invoke<Void>(0x7B3703D2D32DFA18, e, x, y, z, w);
}
inline float getEntitySpeed(Entity e) { return invoke<float>(0xD5037BA82E12416F, e); }
inline BOOL getIsVehicleEngineRunning(Vehicle v) { return invoke<BOOL>(0xAE31E7DF9B5B132E, v); }
inline void setVehicleForwardSpeed(Vehicle v, float s) { invoke<Void>(0xAB54A438726D25D5, v, s); }
inline Vector3 getEntityForwardVector(Entity e) { return invoke<Vector3>(0x0A794A5A57F8DF91, e); }
// races and police (race_shv.cpp)
inline int getPlayerWantedLevel(Player p) { return invoke<int>(0xE28E54788CE8F12D, p); }
inline void setPlayerWantedLevel(Player p, int level) { invoke<Void>(0x39FF19C64EF7DA5B, p, level, FALSE); }
inline void setPlayerWantedLevelNow(Player p) { invoke<Void>(0xE0A7D1E497FFCD6F, p, FALSE); }
inline void clearPlayerWantedLevel(Player p) { invoke<Void>(0xB302540597885499, p); }
inline BOOL isWaypointActive() { return invoke<BOOL>(0x1DD1F58F493F1DA5); }
inline Blip getFirstBlipInfoId(int sprite) { return invoke<Blip>(0x1BEDE233E6CD2A1F, sprite); }
inline Vector3 getBlipInfoIdCoord(Blip b) { return invoke<Vector3>(0xFA7C7F0AADF25D09, b); }
inline float getEntityHeading(Entity e) { return invoke<float>(0xE83D4F9BA2A38914, e); }
inline Ped createRandomPedAsDriver(Vehicle v) { return invoke<Ped>(0x9B62392B474F44A0, v, TRUE); }
inline Ped getPedInVehicleSeat(Vehicle v, int seat) { return invoke<Ped>(0xBB40DD2270B65366, v, seat, FALSE); }
inline void taskVehicleDriveToCoordLongrange(Ped p, Vehicle v, float x, float y, float z, float speed, int style,
                                             float stopRange) {
  invoke<Void>(0x158BB33F920D360C, p, v, x, y, z, speed, style, stopRange);
}
inline void taskVehicleDriveWander(Ped p, Vehicle v, float speed, int style) { invoke<Void>(0x480142959D337D00, p, v, speed, style); }
inline void setDriverAbility(Ped p, float a) { invoke<Void>(0xB195FFA8042FC5C3, p, a); }
inline void setDriverAggressiveness(Ped p, float a) { invoke<Void>(0xA731F608CA104E3C, p, a); }
inline void setDriverRacingModifier(Ped p, float a) { invoke<Void>(0xDED5AF5A0EA4B297, p, a); }
inline void setBlockingOfNonTemporaryEvents(Ped p, BOOL on) { invoke<Void>(0x9F8AA94D6D97DBF4, p, on); }
inline void setPedKeepTask(Ped p, BOOL on) { invoke<Void>(0x971D38760FBC02EF, p, on); }
inline void deletePed(Ped* p) { invoke<Void>(0x9614299DCB53E54B, p); }
inline void setPedAsNoLongerNeeded(Ped* p) { invoke<Void>(0x2595DD4236549CE3, p); }
inline void setVehicleAsNoLongerNeeded(Vehicle* v) { invoke<Void>(0x629BFA74418D6239, v); }
inline Blip addBlipForCoord(float x, float y, float z) { return invoke<Blip>(0x5A039BB0BCA604B6, x, y, z); }
inline Blip addBlipForEntity(Entity e) { return invoke<Blip>(0x5CDE92C702A8FCE7, e); }
inline void setBlipRoute(Blip b, BOOL on) { invoke<Void>(0x4F7D8A9BFB0B43E9, b, on); }
// GTA's custom GPS route (as its own races draw them): a line on the map and minimap through the points added
inline void startGpsCustomRoute(int hudColour, BOOL displayOnFoot, BOOL followPlayer) {
  invoke<Void>(0xDB34E8D56FC13B08, hudColour, displayOnFoot, followPlayer);
}
inline void addPointToGpsCustomRoute(float x, float y, float z) { invoke<Void>(0x311438A071DD9B1A, x, y, z); }
inline void setGpsCustomRouteRender(BOOL on, int radarThickness, int mapThickness) {
  invoke<Void>(0x900086F371220B6F, on, radarThickness, mapThickness);
}
inline void clearGpsCustomRoute() { invoke<Void>(0xE6DE0561D9232A64); }
// GTA's multi-point GPS route: the GPS line along the roads through the points added, in order
inline void startGpsMultiRoute(int hudColour, BOOL routeFromPlayer, BOOL displayOnFoot) {
  invoke<Void>(0x3D3D15AF7BCAAF83, hudColour, routeFromPlayer, displayOnFoot);
}
inline void addPointToGpsMultiRoute(float x, float y, float z) { invoke<Void>(0xA905192A6781C41B, x, y, z); }
inline void setGpsMultiRouteRender(BOOL on) { invoke<Void>(0x3DDA37128DD1ACA8, on); }
inline void clearGpsMultiRoute() { invoke<Void>(0x67EEDEA1B9BAFD94); }
inline void setEntityLocallyInvisible(Entity e) { invoke<Void>(0xE135A9FF3F5D05D8, e); }  // this frame, for you only
inline void setEntityVisible(Entity e, BOOL on) { invoke<Void>(0xEA1C610A04DB6BBB, e, on, FALSE); }
inline void setBlipColour(Blip b, int c) { invoke<Void>(0x03D7FB09E75D6B7E, b, c); }
inline void removeBlip(Blip* b) { invoke<Void>(0x86A652570E5F25DD, b); }
inline Blip addBlipForRadius(float x, float y, float z, float r) { return invoke<Blip>(0x46818D79B1F7499A, x, y, z, r); }
inline void setBlipAlpha(Blip b, int a) { invoke<Void>(0x45FF974EEE1C8734, b, a); }
// trace flags 17: buildings and objects (other cars don't hide you)
inline BOOL hasEntityClearLosToEntity(Entity a, Entity b, int flags) {
  return invoke<BOOL>(0xFCDFF7B72D23A1AC, a, b, flags);
}
inline void drawMarker(int type, float x, float y, float z, float sx, float sy, float sz, int r, int g, int b, int a) {
  invoke<Void>(0x28477EC23D892089, type, x, y, z, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, sx, sy, sz, r, g, b, a, FALSE, FALSE, 2,
               FALSE, static_cast<const char*>(nullptr), static_cast<const char*>(nullptr), FALSE);
}
inline int getGpsBlipRouteLength() { return invoke<int>(0xBBB45C3CF5C8AA85); }
inline BOOL getGpsBlipRouteFound() { return invoke<BOOL>(0x869DAACBBE9FA006); }
inline BOOL getPosAlongGpsTypeRoute(Vector3* out, BOOL p1, float dist, int type) {
  return invoke<BOOL>(0xF3162836C28F9DA5, out, p1, dist, type);
}
inline void setVehicleBrakeLights(Vehicle v, BOOL on) { invoke<Void>(0x92B35082E0B42F66, v, on); }
inline void setVehicleDensityThisFrame(float m) { invoke<Void>(0x245A6883D966D537, m); }
inline void setRandomVehicleDensityThisFrame(float m) { invoke<Void>(0xB3B3359379FE77D3, m); }
inline void setParkedVehicleDensityThisFrame(float m) { invoke<Void>(0xEAE6DCC7EEE3DB1D, m); }
inline void setPedDensityThisFrame(float m) { invoke<Void>(0x95E3D6257B166CF2, m); }
inline void setScenarioPedDensityThisFrame(float m) { invoke<Void>(0x7A556143A1C03898, m, m); }
inline float getApproxHeightForPoint(float x, float y) { return invoke<float>(0x29C24BFBED8AB8FB, x, y); }
inline BOOL getClosestVehicleNodeWithHeading(float x, float y, float z, Vector3* out, float* heading) {
  return invoke<BOOL>(0xFF071FB798B803B0, x, y, z, out, heading, 1, 3.0f, 0);
}
inline void setVehicleCheatPowerIncrease(Vehicle v, float m) { invoke<Void>(0xB59E4BD37AE292DB, v, m); }
inline void setEntityCoords(Entity e, float x, float y, float z) { invoke<Void>(0x06843DA7060A026B, e, x, y, z, FALSE, FALSE, FALSE, TRUE); }
inline void setEntityHeading(Entity e, float h) { invoke<Void>(0x8E2530AA8ADA980E, e, h); }
inline void setGameplayCamMotionBlurScalingThisUpdate(float s) { invoke<Void>(0x487A82C650EB7799, s); }
inline void setGameplayCamMaxMotionBlurStrengthThisUpdate(float s) { invoke<Void>(0x0225778816FDC28C, s); }
inline void shakeGameplayCam(const char* name, float amplitude) { invoke<Void>(0xFD55E49555E017CF, name, amplitude); }
inline void setGameplayCamShakeAmplitude(float a) { invoke<Void>(0xA87E00932DB4D85D, a); }
inline BOOL isGameplayCamShaking() { return invoke<BOOL>(0x016C090630DF1F89); }
inline void stopGameplayCamShaking(BOOL now) { invoke<Void>(0x0EF93E9F3D08C178, now); }
// the first-person in-car and bonnet views are cinematic cameras with their own shake
inline BOOL isCinematicCamRendering() { return invoke<BOOL>(0xB15162CB5826E9E8); }
inline void shakeCinematicCam(const char* name, float amount) { invoke<Void>(0xDCE214D9ED58F3CF, name, amount); }
inline BOOL isCinematicCamShaking() { return invoke<BOOL>(0xBBC08F6B4CB8FF0A); }
inline void setCinematicCamShakeAmplitude(float a) { invoke<Void>(0xC724C701C30B2FE7, a); }
inline void stopCinematicCamShaking(BOOL now) { invoke<Void>(0x2238E588E588A6D7, now); }
// screen effects (ANIMPOSTFX): "RaceTurbo" is the speed-boost look of GTA's own races
inline void animpostfxPlay(const char* name, int ms, BOOL loop) { invoke<Void>(0x2206BF9A37B7F724, name, ms, loop); }
inline void animpostfxStop(const char* name) { invoke<Void>(0x068E835A1D0DC0E3, name); }
// the first-person speed view: our camera, fixed in the car where GTA's own first-person camera sits, a bit wider
inline int createCam(const char* name) { return invoke<int>(0xC3981DCE61D9E13F, name, TRUE); }
inline void destroyCam(int cam) { invoke<Void>(0x865908C81A2C22E9, cam, FALSE); }
inline BOOL doesCamExist(int cam) { return invoke<BOOL>(0xA7A932170592B50E, cam); }
inline void renderScriptCams(BOOL on) { invoke<Void>(0x07E5B515DB0636FC, on, FALSE, 0, TRUE, FALSE, 0); }
inline void setCamFov(int cam, float fov) { invoke<Void>(0xB13C14F66A00D047, cam, fov); }
inline void setCamNearClip(int cam, float m) { invoke<Void>(0xC7848EFCCC545182, cam, m); }
inline void hardAttachCamToEntity(int cam, Entity e, float rx, float ry, float rz, float x, float y, float z) {
  invoke<Void>(0x202A5ED9CE01D6E7, cam, e, rx, ry, rz, x, y, z, TRUE);
}
inline void setCamMotionBlurStrength(int cam, float s) { invoke<Void>(0x6F0F77FBA9A8F2E6, cam, s); }
inline void shakeCam(int cam, const char* name, float a) { invoke<Void>(0x6A25241C340D3822, cam, name, a); }
inline BOOL isCamShaking(int cam) { return invoke<BOOL>(0x6B24BFE83A2BE47B, cam); }
inline void setCamShakeAmplitude(int cam, float a) { invoke<Void>(0xD93DB43B82BC0D00, cam, a); }
inline void stopCamShaking(int cam, BOOL now) { invoke<Void>(0xBDECF64367884AC3, cam, now); }
inline Vector3 getFinalRenderedCamCoord() { return invoke<Vector3>(0xA200EB1EE790F448); }
inline Vector3 getFinalRenderedCamRot() { return invoke<Vector3>(0x5B4E4C817FCC2DFB, 2); }
inline float getFinalRenderedCamFov() { return invoke<float>(0x80EC114669DAEFF4); }
inline int getCamActiveViewModeContext() { return invoke<int>(0x19CAFA3C87F7C2FF); }
inline int getCamViewModeForContext(int context) { return invoke<int>(0xEE778F8C7E1142E2, context); }  // 4 = 1st p.
inline Vector3 getOffsetFromEntityGivenWorldCoords(Entity e, float x, float y, float z) {
  return invoke<Vector3>(0x2274BC1C4885E333, e, x, y, z);
}
constexpr int kTaskEnterVehicle = 160;  // CTaskEnterVehicle: from walking up to the door until it's closed again
inline BOOL getIsTaskActive(Ped p, int task) { return invoke<BOOL>(0xB0760331C7AA4155, p, task); }
inline float getEntityPitch(Entity e) { return invoke<float>(0xD45DC2893621E1FE, e); }
inline float getControlNormal(int pad, int control) { return invoke<float>(0xEC3C9B8D5327B563, pad, control); }
inline BOOL getNthClosestVehicleNodeWithHeading(float x, float y, float z, int n, Vector3* out, float* heading, int* lanes) {
  return invoke<BOOL>(0x80CA6A8B6C094CC4, x, y, z, n, out, heading, lanes, 1, 3.f, 0.f);
}
inline float getEntityRoll(Entity e) { return invoke<float>(0x831E0242595560DF, e); }
inline BOOL isEntityUpsidedown(Entity e) { return invoke<BOOL>(0x1DBD58820FA61D71, e); }
inline int getInteriorFromEntity(Entity e) { return invoke<int>(0x2107BA504071A6BB, e); }  // 0 = outside
inline BOOL isAnyVehicleNearPoint(float x, float y, float z, float r) { return invoke<BOOL>(0x61E1DD6125A3EEE6, x, y, z, r); }
inline BOOL isControlPressed(int pad, int control) { return invoke<BOOL>(0xF3A21BCD95725A4A, pad, control); }
inline BOOL isSphereVisible(float x, float y, float z, float r) { return invoke<BOOL>(0xE33D59DA70B58FDF, x, y, z, r); }
inline void setVehicleEngineHealth(Vehicle v, float h) { invoke<Void>(0x45F6D8EEF34ABEF1, v, h); }
inline float getVehicleEngineHealth(Vehicle v) { return invoke<float>(0xC45D23BAF168AAB8, v); }  // 1000 = like new
inline float getVehiclePetrolTankHealth(Vehicle v) { return invoke<float>(0x7D5DABE888D2D074, v); }
inline void setVehiclePetrolTankHealth(Vehicle v, float h) { invoke<Void>(0x70DB57649FA8D0D8, v, h); }
inline void setVehicleUndriveable(Vehicle v, BOOL on) { invoke<Void>(0x8ABA6AF54B942B95, v, on); }
inline void setVehicleTyreBurst(Vehicle v, int wheel, BOOL onRim, float p) { invoke<Void>(0xEC6A202EE4960385, v, wheel, onRim, p); }
inline Object createObject(Hash model, float x, float y, float z) {
  return invoke<Object>(0x509D5878EB39E842, model, x, y, z, FALSE, FALSE, FALSE);
}
inline BOOL placeObjectOnGroundProperly(Object o) { return invoke<BOOL>(0x58A850EAEE20FAA3, o); }
inline void deleteObject(Object* o) { invoke<Void>(0x539E0AE3E6634B9F, o); }
// fuel (fuel_shv.cpp)
inline Object getClosestObjectOfType(float x, float y, float z, float r, Hash model) {
  return invoke<Object>(0xE143FA2249364369, x, y, z, r, model, FALSE, FALSE, FALSE);
}
inline Blip getNextBlipInfoId(int sprite) { return invoke<Blip>(0x14F96AA50D6FBEA7, sprite); }
inline BOOL doesBlipExist(Blip b) { return invoke<BOOL>(0xA6DB27D19ECBB7DA, b); }
inline void setBlipFlashes(Blip b, BOOL on) { invoke<Void>(0xB14552383D39CE3E, b, on); }
inline void setBlipSprite(Blip b, int s) { invoke<Void>(0xDF735600A4696DAF, b, s); }
inline void setBlipAsShortRange(Blip b, BOOL on) { invoke<Void>(0xBE8BE4FE60E27B72, b, on); }
inline void setBlipScale(Blip b, float s) { invoke<Void>(0xD38744167B2FA257, b, s); }
// 8: on the map and the minimap, not selectable on the map
inline void setBlipDisplay(Blip b, int d) { invoke<Void>(0x9029B2F3DA924928, b, d); }
inline void setBlipPriority(Blip b, int p) { invoke<Void>(0xAE9FC9EF6A9FAC79, b, p); }
inline void setBlipName(Blip b, const char* name) {
  invoke<Void>(0xF9113A30DE5C6670, "STRING");
  invoke<Void>(0x6C188BE134E074AA, name);  // ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME
  invoke<Void>(0xBC38B49BCB83BC9B, b);
}
inline BOOL isPedModel(Ped p, Hash h) { return invoke<BOOL>(0xC9D55B1A358A5BF7, p, h); }
inline BOOL statGetInt(Hash stat, int* out) { return invoke<BOOL>(0x767FBC2AC802EF3D, stat, out, -1); }
inline BOOL statSetInt(Hash stat, int v) { return invoke<BOOL>(0xB3271D7AB655B441, stat, v, TRUE); }
inline void drawRect(float x, float y, float w, float h, int r, int g, int b, int a) {
  invoke<Void>(0x3A618A217E5154F0, x, y, w, h, r, g, b, a, FALSE);
}
}  // namespace nat
