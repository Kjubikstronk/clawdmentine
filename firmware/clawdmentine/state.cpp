#include "state.h"
#include <string.h>

static const uint32_t SEC = 1000, MIN = 60 * SEC, BIG_TASK = 10 * MIN;

const char* statusName(Status s) {
  static const char* const N[] = {"idle", "thinking", "working", "needs-you", "done", "error", "sleeping", "tidying"};
  return N[s];
}

void State::set(Status s, uint32_t now) {
  if (status != s) {
    if (busy()) busyMs += now - since;
    since = now;
  }
  status = s;
}

void State::wake(uint32_t now) {
  lastEvent = now;
  if (status == ST_SLEEP) set(ST_IDLE, now);
}

bool State::noNews(uint32_t now) const {
  uint32_t quiet = now - lastEvent;
  return (status == ST_THINKING || status == ST_WORKING) && quiet < 0xFFFF0000u && quiet > (open ? 20 : 8) * MIN;
}

void State::rest(uint32_t now) {
  if (status != ST_IDLE && status != ST_SLEEP) set(ST_IDLE, now);
  tick(now);
}

void State::put(Status s, Activity a, uint32_t now) {
  bool work = s == ST_THINKING || s == ST_WORKING || s == ST_TIDY;
  if (work && !busy() && status != ST_NEEDS) busyMs = 0;
  if (work || s == ST_NEEDS) unread = false;
  set(s, now);
  activity = a;
  sureAsk = true;
  afterTidy = ST_THINKING;
  lastEvent = now;
}

bool State::event(const char* n, uint32_t now) {
  auto is = [n](const char* s) { return !strcmp(n, s); };
  uint32_t age = now - since;
  static const char* const TOOLS[] = {"tool", "read", "edit", "run", "search"};
  int tool = -1;
  for (int i = 0; i < 5; i++) if (is(TOOLS[i])) tool = i;
  if (tool >= 0) {
    if (assumed && status == ST_NEEDS && age < 2 * SEC) assumed = false;  // here it is
    else if (open < 99) open++;
    justSent = false;
  } else if (is("tooldone")) {
    if (open) open--;
    if (justSent && agents) agents--;  // this helper works in the background, nothing waits for it
  } else if ((is("prompt") && !busy()) || is("idle") || is("end") || is("done") || is("error")) {
    open = agents = 0;
  }

  if (is("start")) {
    // Opening a second session must not hide what the first one is doing.
    if (status == ST_IDLE || status == ST_SLEEP) set(ST_IDLE, now), unread = false;
  } else if (is("idle") || is("end")) {
    set(ST_IDLE, now);
    since = now;
    busyMs = helpers = 0;
    unread = false;
  } else if (is("prompt")) {
    // A message sent while Claude still works belongs to the same task.
    if (!busy() && status != ST_NEEDS) busyMs = 0, helpers = 0;
    set(ST_THINKING, now);
    unread = false;
  } else if (tool >= 0 || is("tooldone")) {
    // Hooks run in the background and can overtake each other. A tool event
    // landing right behind "ask", "done" or an interrupt is an old one, so
    // ignore it. A tool's start fires together with "ask", so it gets a longer
    // guard.
    // While Claude waits for you, other steps and helper agents can go on behind it.
    // Nothing says which step belongs to whom, so count: the one that waited for a
    // permission is through once no open step is left.
    bool stale = (status == ST_NEEDS && question && (tool < 0 || helpers)) ||
                 (status == ST_TIDY && (tool < 0 || age < 2 * SEC)) ||
                 (status == ST_NEEDS && (tool >= 0 ? helpers || age < 2 * SEC : open > agents)) ||
                 ((status == ST_DONE || status == ST_ERROR || status == ST_IDLE) && lastEvent && age < SEC);
    if (!stale) {
      if (tool >= 0) activity = (Activity)tool;
      set(ST_WORKING, now);
      unread = false;
    }
  } else if (is("compact")) {
    // Claude shortens a long chat, on its own in the middle of work or because
    // you asked for it. Afterwards the face goes back to what it was doing.
    if (status != ST_NEEDS && status != ST_TIDY) {
      afterTidy = status == ST_THINKING || status == ST_WORKING ? ST_THINKING : ST_IDLE;
      set(ST_TIDY, now);
      unread = false;
    }
  } else if (is("compacted")) {
    context = -1;  // the old figure is wrong now, and Claude's next reply brings a new one
    if (status == ST_TIDY) set(afterTidy, now);
  } else if (is("answered")) {
    if (status == ST_NEEDS && question) set(ST_THINKING, now);
  } else if (is("ask") || is("question")) {
    // "question" is Claude's own question or plan. "ask" is a notification, which
    // can also belong to a permission prompt.
    question = is("question") || (status == ST_NEEDS && age <= OLD_ASK && question);
    if (!question && open <= agents) open = agents + 1, assumed = true;
    set(ST_NEEDS, now);
    if (age > OLD_ASK) since = now;  // the "answered" of the old one got lost
    sureAsk = true;
  } else if (is("maybe")) {
    // A permission prompt. Claude Code sends nothing when you approve it, so
    // this goes back to "working" by itself, unless "ask" confirms that the
    // prompt is still waiting (that comes about six seconds later).
    if (status != ST_NEEDS) sureAsk = question = assumed = false;
    if (open <= agents) open = agents + 1, assumed = true;
    set(ST_NEEDS, now);
  } else if (is("helper")) {
    if (helpers < 99) helpers++;
    if (open > agents) agents++, justSent = true;
  } else if (is("helperdone")) {
    if (helpers) helpers--;
    if (agents) agents--;
  } else if (is("done")) {
    if (busy()) busyMs += now - since;
    shortDone = busyMs < MIN;
    bigDone = busyMs >= BIG_TASK;
    busyMs = 0;
    since = now;  // celebrate again even if already celebrating
    status = ST_DONE;
    unread = true;
  } else if (is("error")) {
    set(ST_ERROR, now);
  } else {
    return false;
  }
  lastEvent = now;
  linked = true;
  return true;
}

void State::tick(uint32_t now) {
  uint32_t age = now - since, quiet = now - lastEvent;
  // An event can carry a slightly newer time than this tick.
  if ((int32_t)age < 0 && age > 0xFFFF0000u) return;
  if (quiet > 0xFFFF0000u) return;
  if (quiet > 15 * MIN) helpers = 0;  // a "helperdone" got lost
  switch (status) {
    case ST_DONE: if (age >= (bigDone ? 14500u : shortDone ? 2600u : 8000u)) set(ST_IDLE, now); break;
    case ST_ERROR: if (age > 60 * SEC) set(ST_IDLE, now); break;
    // If Claude Code was closed mid-task, its "done" never arrives.
    case ST_THINKING:
    // A long step, such as a big build, sends nothing either, so it gets more time.
    case ST_WORKING: if (quiet > (open ? 60 : 20) * MIN) set(ST_IDLE, now); break;
    case ST_NEEDS:
      if (!sureAsk && age > 12 * SEC) set(ST_WORKING, now);
      else if (age > 12 * 60 * MIN) set(ST_IDLE, now);  // nobody is coming back to this one
      break;
    case ST_IDLE: if ((linked || cloud) && quiet > 10 * MIN) set(ST_SLEEP, now); break;
    case ST_TIDY: if (age > 5 * MIN && quiet > 5 * MIN) set(afterTidy, now); break;  // "compacted" got lost
    case ST_SLEEP: break;
  }
}
