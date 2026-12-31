// The animated face. Every expression is a set of numbers that springs move
// towards, so any mood can flow into any other.
#pragma once
#include <stdint.h>
#include "state.h"

enum Mood : uint8_t {
  M_NEUTRAL, M_THINKING, M_FOCUSED, M_ALERT, M_HAPPY, M_DIZZY, M_SLEEPY,
  M_LOVE, M_WINK, M_ANGRY, M_SURPRISED, M_SQUISH, M_SAD, M_SMUG, M_DROWSY, M_COUNT
};
const char* moodName(Mood m);
int moodFromName(const char* name);  // -1 if unknown

namespace face {
void setMood(Mood m, uint32_t now);
Mood mood();
uint32_t moodAge(uint32_t now);  // milliseconds since the mood began, for props that share its beat
// What Claude is doing while M_FOCUSED. Each one has its own prop and moves.
void activity(Activity a, uint32_t now);
// Starts the happy dance again if a second task finishes while it is happy.
void celebrate(uint32_t since, uint32_t now);
// A small task gets a short cheer, one of three (0 to 2). -1 is the usual one.
void cheer(int which);
// Both glide with amount, 0..1. night turns the ball violet, lookAt aims the eyes.
void night(float amount);
void lookAt(float x, float y, float amount);
// Asleep in the dark: a light line grows inside his closed eyes and his mouth, because dark
// lines on a dark ball can't be seen on the real screen. amount is 0..1.
void moonlit(float amount);
// Sways, hops and waves its paws to a beat, on top of any mood. amount is 0..1.
void dance(float amount);
// One-frame acting modifiers for special moments (Little Scout, weather news).
// Consumed on the next draw() so returning to work always snaps cleanly back.
struct Act {
  float amount = 0;           // 0..1 blend weight
  float gx = 0, gy = 0;       // gaze target
  float crossEye = 0;         // >0 pulls eyes inward toward nose/forehead
  float roll = 0;             // head tilt in radians
  float stretch = 1.0f;       // squash/stretch multiplier
  float bounceY = 0;          // vertical hop / drop offset
  float offsetX = 0;          // horizontal lean offset
  float wScale = 1.0f;        // eye width multiplier
  float hScale = 1.0f;        // eye height multiplier
  float lidL = -1, lidR = -1; // upper lid override 0..1 (<0 = default)
  float botL = -1, botR = -1; // lower cheek-lift override 0..0.36 (<0 = default)
  float blush = -1;           // rosy cheek intensity (<0 = default)
  float smile = -99;          // smile curve (<-50 = default)
  float jaw = 0;              // open laughing mouth 0..14
  float mouthO = 0;           // small surprised/blowing 'o' mouth 0..9
  float tongue = 0;           // 0..1 concentrating/catching/panting pink tongue
  float shiver = 0;           // 0..1 rapid shivering + chattering wavy mouth
  int8_t shape = -1;          // -1 default, 1 happy ^ ^, 4 squish > <, 5 closed
  int8_t shapeR = -1;         // the same for the right eye only, to peek with one eye
  float glintBoost = 1.0f;    // eye specular boost
  float leafExtra = 0;        // perk up/down
  float leafWag = 0;          // wag angle
  float leafWind = 0;         // 0..1 blows crown leaf flat sideways in wind
  float leafYOffset = 0;      // shifts crown leaf vertically (e.g. jump lag / caption room)
  bool drawLeaf = true;       // false when hopped off-screen (extras draws peeking leaf)
  bool faceless = false;      // only ball and leaf, in any mood: secrets.cpp draws the face itself
  float leafTurn = 0;         // his leaf turns around its stem, in radians
  bool hideFace = false;      // true while away: sunlit orange ball only (clock fills screen)
  bool allowBlink = true;     // disable auto-blink during dramatic/concentrated beats
  float warmGlow = 0;         // 0..1 warm sunlit gold glow (SUN! / 32° HOT!)
  float coolTint = 0;         // 0..1 subtle frosty cool tint (BRRR -5° / SNOW!)
  float greyFade = 0;         // 0..1 muted overcast before SUN! breaks through
  float glossDim = 0;         // 0..1 fades upper-left skin shine when a cloud/sky hero sits there
};
void act(const Act& a);
// One-frame backdrop painted on the ball behind his leaf and face, consumed by draw().
void backdrop(void (*paint)());
// One frame of him as a whole little ball: anywhere, any size, squashed and turned, with
// something else around him. Eyes, mouth and leaf come along. Without it he fills the screen.
struct Body {
  float x = 120, y = 120, r = 122;  // his middle and his radius
  float squash = 1;                 // below 1 is flat and wide
  float turn = 0;                   // in radians, any number of times round
  float leafBend = 0;               // bends the big leaf down like a spoon
  void (*around)() = nullptr;       // paints the whole screen behind him, black if missing
};
void body(const Body& b);
// 1 turns his light down to the colours he sleeps in. Stays until it is changed.
void dusk(float amount);
// The end of his big leaf in the last picture.
void leafTip(float& x, float& y);
// Reusable Sunlit Plush paw & leaf helpers so extras.cpp matches the face seamlessly.
void paw(float x, float y, float rx, float ry, float rot, float s, bool rightSide,
         uint8_t alpha = 255, float contact = 1.0f);
void leafAt(float cx, float cy, float sc, float perk, float wind = 0, float rot = 0);
// Draws background, leaf, eyes, mouth and props, and returns the background colour.
// Position and scale glide to new values.
uint16_t draw(uint32_t now, float cy = 108, float scale = 1);
// Where the face is right now, so screens can place things around it.
void anchor(float& x, float& y, float& roll);
}  // namespace face
