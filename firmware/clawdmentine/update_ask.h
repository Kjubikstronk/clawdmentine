// Who may update, and when. Anyone on the same WiFi can open the web page, so an
// update needs the code from the display: typing it on the page proves that you
// are next to the device. That works in the closed case, where the button is hard
// to reach. Plain C++, covered by tests/test_update.cpp.
#pragma once
#include <stdint.h>

class UpdateAsk {
 public:
  enum State { NO, ASKED, ALLOWED, RUNNING };
  enum { TRIES = 3 };
  static const uint32_t WAIT = 120000, LOCK = 600000;
  State state = NO;
  int code = 0;  // 100000 to 999999, only ever shown on the display

  // After too many wrong codes, nobody can ask for ten minutes.
  bool locked(uint32_t now) {
    if (lock && now - lockedAt > LOCK) lock = false;
    return lock;
  }
  // A browser asks. False if another one waits, or after too many wrong codes.
  bool ask(uint32_t from, uint32_t random, uint32_t now) {
    if (locked(now) || (state != NO && !(state == ASKED && from == who))) return false;
    if (state == NO) code = 100000 + random % 900000, tries = 0;  // asking again brings no new tries
    state = ASKED;
    who = from;
    since = now;
    return true;
  }
  bool enter(uint32_t from, int typed, uint32_t now) {
    if (state != ASKED || from != who) return false;
    if (typed == code) {
      state = ALLOWED;
      since = now;
      return true;
    }
    if (++tries >= TRIES) {
      end();
      lock = true;
      lockedAt = now;
    }
    return false;
  }
  bool start(uint32_t from, int typed) {
    if (state != ALLOWED || from != who || typed != code) return false;
    state = RUNNING;
    return true;
  }
  bool late(uint32_t now) const {
    uint32_t age = now - since;
    return (state == ASKED || state == ALLOWED) && age > WAIT && age < 0xFFFF0000u;
  }
  void end() { state = NO; code = 0; }

 private:
  uint32_t who = 0, since = 0, lockedAt = 0;
  uint8_t tries = 0;
  bool lock = false;
};
