#include "chats.h"
#include <string.h>

static const uint32_t SEC = 1000, MIN = 60 * SEC;

// Events can be stamped slightly later than the clock of this loop.
static uint32_t ago(uint32_t t, uint32_t now) { return now - t > 0xFFFF0000u ? 0 : now - t; }
static bool busy(const State& s) { return s.status == ST_THINKING || s.status == ST_WORKING || s.status == ST_TIDY; }
static bool asksNow(const State& s, uint32_t now) { return s.status == ST_NEEDS && ago(s.since, now) <= OLD_ASK; }
static bool resting(const State& s) { return s.status == ST_IDLE || s.status == ST_SLEEP; }

uint32_t Chats::idFrom(const char* s) {  // FNV-1a
  if (!*s || !strcmp(s, "0")) return 0;
  uint32_t h = 2166136261u;
  for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
  return h ? h : 1;
}

void Chats::clear() {
  for (Chat& c : chat) c = Chat();
  last = nullptr;
}

bool Chats::event(State& face, const char* name, uint32_t id, uint32_t now) {
  if (!State().event(name, now)) return false;
  // After linking again, messages carry a number, also those of chats that were open
  // before. The place for messages without one would never hear of an end.
  if (id) for (Chat& c : chat) if (c.used && !c.id) {
    if (last == &c.s) last = nullptr;
    c = Chat();
  }
  Chat* place = nullptr;
  for (Chat& c : chat) if (c.used && c.id == id) place = &c;
  if (!place) {
    // A free place, or else the chat that has been quiet the longest. Resting ones go
    // first, and one that has just asked you something goes last.
    uint64_t best = 0;
    for (Chat& c : chat) {
      uint64_t rank = !c.used ? 3 : resting(c.s) ? 2 : asksNow(c.s, now) ? 0 : 1;
      rank = (rank << 32 | ago(c.s.lastEvent, now)) + 1;
      if (rank > best) best = rank, place = &c;
    }
    if (last == &place->s) last = nullptr;
    *place = Chat();
    place->id = id;
    place->used = true;
  }
  place->s.event(name, now);
  if (!strcmp(name, "prompt") || !strcmp(name, "start")) {
    for (Chat& c : chat) c.s.unread = false;
    seen = true;
  }
  // How full the chat is: wrong after tidying up, and it may belong to a chat that is closed now.
  if (!strcmp(name, "compacted") || !strcmp(name, "start") || !strcmp(name, "end")) face.context = -1;
  face.linked = true;
  face.lastEvent = now;
  return true;
}

void Chats::show(State& face, State& cloud, uint32_t now) {
  if (seen) cloud.unread = false;
  seen = false;
  State* all[COUNT + 1];
  int n = 0;
  for (Chat& c : chat) if (c.used) all[n++] = &c.s;
  all[n++] = &cloud;
  bool unread = false, busyHere = false;
  unsigned helpers = 0;
  int waiting = 0;
  uint32_t longest = 0;
  for (int i = 0; i < n; i++) {
    all[i]->tick(now);
    unread |= all[i]->unread;
    helpers += all[i]->helpers;
    if (all[i]->status == ST_NEEDS && all[i]->sureAsk) {
      waiting++;
      if (ago(all[i]->since, now) > longest) longest = ago(all[i]->since, now);
    }
    if (all[i] != &cloud) busyHere |= busy(*all[i]) && !all[i]->noNews(now);
  }

  // Work or a question that starts in another chat ends the party for this one.
  for (int i = 0; i < n; i++) {
    if (all[i]->status != ST_DONE) continue;
    for (int j = 0; j < n; j++) {
      const State& s = *all[j];
      if ((busy(s) || s.status == ST_NEEDS) && ago(s.since, now) < ago(all[i]->since, now)) { all[i]->rest(now); break; }
    }
  }

  const State* pick = nullptr;
  int best = 0;
  uint32_t tie = 0;
  for (int i = 0; i < n; i++) {
    const State& s = *all[i];
    bool away = &s == &cloud;
    uint32_t age = ago(s.since, now), quiet = ago(s.lastEvent, now);
    int rank = 0;
    uint32_t t = 0;
    if (s.status == ST_NEEDS) {
      if (!asksNow(s, now)) continue;  // only a reminder is left of it, see State::waiting
      // An old cloud question lets this computer's work show again.
      rank = !away ? 9 : age < 2 * MIN || !busyHere ? 8 : 3;
      t = age;  // the one waiting longest
    } else if (s.status == ST_DONE || (s.status == ST_ERROR && age < 8 * SEC)) {
      rank = away ? 5 : 7;
      t = ~age;  // the newest
    } else if (busy(s)) {
      // A newer silent prompt must not hide a still-running build.
      rank = s.noNews(now) ? 3 : away ? 4 : 6;
      // Stay with one chat while it is active, so the face doesn't jump about.
      t = &s == last && quiet < 30 * SEC ? ~0u : ~quiet - 1;
    } else if (s.status == ST_ERROR) {
      rank = 2;
      t = ~age;
    }
    if (rank > best || (rank && rank == best && t > tie)) best = rank, tie = t, pick = &s;
  }

  last = pick;
  face.unread = unread;
  face.helpers = helpers > 99 ? 99 : helpers;
  if (pick && pick->status == ST_NEEDS && !waiting) waiting = 1;  // not confirmed yet
  face.waiting = waiting;
  face.waitSince = now - longest;
  face.silent = pick && pick->noNews(now);
  if (!pick) {
    face.rest(now);
    return;
  }
  face.status = pick->status;
  face.since = pick->since;
  face.activity = pick->activity;
  face.shortDone = pick->shortDone;
  face.bigDone = pick->bigDone;
  face.heard = pick->lastEvent;
  face.lastEvent = now;  // he falls asleep 10 minutes after all of it has ended
}
