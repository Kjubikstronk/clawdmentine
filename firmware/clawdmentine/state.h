// What Clawdmentine knows about one Claude Code chat. chats.h combines them, and the
// result, with the usage limits, is a State as well. Plain C++ with no hardware access, so
// the rules are covered by tests/test_state.cpp.
#pragma once
#include <stdint.h>

// After this long a question no longer takes over the face. He only reminds you of it, so
// a chat that was closed without a word can't hide the others.
static const uint32_t OLD_ASK = 60 * 60000;

enum Activity : uint8_t { ACT_OTHER, ACT_READ, ACT_EDIT, ACT_RUN, ACT_SEARCH };
enum Status : uint8_t { ST_IDLE, ST_THINKING, ST_WORKING, ST_NEEDS, ST_DONE, ST_ERROR, ST_SLEEP, ST_TIDY };

struct Limit {
  float pct = -1;        // -1 means unknown
  int64_t resetsAt = 0;  // Unix time
  // Percent used right now. Falls to 0 once the window has reset.
  float now(int64_t unixNow) const {
    return pct >= 0 && resetsAt && unixNow > 1600000000 && unixNow >= resetsAt ? 0 : pct;
  }
};

struct State {
  Status status = ST_IDLE;
  Activity activity = ACT_OTHER;  // what kind of step Claude is on
  bool sureAsk = false;           // see event()
  bool question = false;          // Claude asked something and waits for "answered"
  uint32_t since = 0;      // millis() when this status began
  uint32_t lastEvent = 0;  // millis() of the last event of any kind
  bool unread = false;     // finished, and nothing has happened since
  bool linked = false;     // has ever heard from Claude Code
  Limit fiveHour, week;
  uint32_t usageAt = 0;          // millis() when these last arrived
  uint8_t helpers = 0;     // how many helper agents are running
  bool shortDone = false;  // it took less than a minute
  bool bigDone = false;    // the task that just finished took long
  float context = -1;            // how full the chat is in percent, -1 means unknown
  uint8_t waiting = 0;     // how many chats wait for you, also those that have for hours
  uint32_t waitSince = 0;  // millis() when the first of them asked
  bool silent = false;     // the chat on the face should have sent news by now
  uint32_t heard = 0;      // millis() of its last news
  bool cloud = false;            // has a mailbox, so he is of use without a linked computer

  // Returns false if the event name is not known.
  bool event(const char* name, uint32_t now);
  void tick(uint32_t now);
  bool noNews(uint32_t now) const;  // busy, but quiet for longer than usual
  void wake(uint32_t now);
  void rest(uint32_t now);                          // nothing to show, so idle and later asleep
  void put(Status s, Activity a, uint32_t now);     // without the rules for late events

 private:
  Status afterTidy = ST_IDLE;
  // Tool steps that have started but not finished, and how many of these only wait for
  // a helper agent. One more than that means a step still waits for permission.
  uint8_t open = 0, agents = 0;
  bool assumed = false;    // counted a step whose start hasn't arrived
  bool justSent = false;   // a helper has started, and no step since
  uint32_t busyMs = 0;     // time spent on this task, without waiting for you
  bool busy() const { return status == ST_THINKING || status == ST_WORKING || status == ST_TIDY; }
  void set(Status s, uint32_t now);
};
const char* statusName(Status s);
