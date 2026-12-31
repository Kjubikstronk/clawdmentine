// WiFi, the setup hotspot, the web page and the HTTP interface.
#pragma once
#include "screens.h"
#include "state.h"

namespace net {
extern NetInfo info;
extern uint8_t rotation;   // 0..3, quarter turns
extern int8_t tilt, right, down;  // half degrees clockwise and pixels, for a display that sits a little crooked
extern bool fast;          // the display cable at double speed. Off unless the owner switches it on.
extern bool displayDirty;  // rotation, brightness or display speed changed
extern uint8_t brightness;
void begin(State& st);
void loop(uint32_t now);
void updateQuiet(time_t clock);  // use the same second as the picture
bool hot();  // too warm, so he draws fewer pictures until he has cooled down
void frameTook(uint32_t ms);  // to measure the speed: /api/state shows it
// The button turns down an update that the web page asked for. True if there was one.
bool cancelUpdate();
extern void (*redraw)();  // shows the current picture right away, while an update keeps loop() busy
extern bool packed;  // ready to be given away: everything is wiped and he waits for the plug to be pulled
void forgetWifi();  // clears the saved network and restarts
}  // namespace net
