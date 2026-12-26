// Text on a dark box with a coloured strip at its left, like a menu row. Round 20 put every line on screen through
// it; round 21 (the user: "looks horrible on telemetry and F7") keeps it for the small speed/gear line only.
#pragma once
#include <string>

// x: the text's centre, y: its top (as GTA's text); strip colour r, g, b (races red, the link F6's blue)
void hudText(float x, float y, const std::string& text, float scale, int r, int g, int b);
