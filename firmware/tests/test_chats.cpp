// Run in the firmware folder: g++ -std=c++17 tests/test_chats.cpp clawdmentine/{chats,state}.cpp -o t && ./t
#include <initializer_list>
#include <stdio.h>
#include "../clawdmentine/chats.h"
#include "../clawdmentine/link_state.h"

static int failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed++; } } while (0)

struct Sim {
  State s, cloud; Chats c; uint32_t t;
  Sim(uint32_t start = 100000) : t(start) {}
  void on(uint32_t id, const char* e) { CHECK(c.event(s, e, id, t)); c.show(s, cloud, t); }
  void go(uint32_t sec) { for (uint32_t i = 0; i < sec * 5; i++) { t += 200; c.show(s, cloud, t); } }
};
enum { A = 11, B = 22, C = 33 };

int main() {
  {  // Reboot before the first event, after it, and immediately after unlink.
    struct Flash {
      uint8_t value = 0;
      int writes = 0;
      bool writable = true;
      uint8_t getUChar(const char*, uint8_t) { return value; }
      bool putUChar(const char*, uint8_t v) {
        if (!writable) return false;
        ++writes; value = v; return true;
      }
    } f;
    LinkState a, b, c, d;
    CHECK(!a.load(f) && !a.pending);
    a.pending = true; a.save(f, false);
    CHECK(!b.load(f) && b.pending);
    b.pending = false; f.writable = false; b.save(f, true);
    f.writable = true; b.save(f, true); b.save(f, true);
    CHECK(c.load(f) && !c.pending && f.writes == 2);
    c.save(f, false);
    CHECK(!d.load(f) && !d.pending);
  }
  for (const char* q : {"question", "ask"})
    for (const char* e : {"read", "prompt", "done", "error", "end", "idle", "start", "tooldone", "compact", "helper"}) {
      Sim x; x.on(A, "prompt"); x.go(5); x.on(A, q); x.go(5); x.on(B, e); x.go(1);
      CHECK(x.s.status == ST_NEEDS); x.go(600); CHECK(x.s.status == ST_NEEDS);  // B never hides it
    }
  {  // answered in A, while B works
    Sim x; x.on(A, "question"); x.go(3); x.on(B, "edit"); x.go(3); x.on(A, "answered"); x.go(1);
    CHECK(x.s.status == ST_THINKING || x.s.status == ST_WORKING); x.on(A, "end"); x.go(1);
    CHECK(x.s.status == ST_WORKING && x.s.activity == ACT_EDIT);
  }
  {  // closing or finishing B while A works
    Sim x; x.on(A, "run"); x.go(2); x.on(B, "prompt"); x.go(2); x.on(B, "end"); x.go(1); CHECK(x.s.status == ST_WORKING);
    x.on(B, "prompt"); x.go(2); x.on(B, "done"); x.go(1); CHECK(x.s.status == ST_DONE);
    x.go(10); CHECK(x.s.status == ST_WORKING && x.s.unread);
    x.on(A, "end"); x.go(1); CHECK(x.s.status == ST_IDLE && x.s.unread);   // B's result still waits for you
    x.on(C, "prompt"); x.go(1); CHECK(!x.s.unread);
  }
  {  // two working chats: the face stays with one, and moves on when that one goes quiet
    Sim x; x.on(A, "read"); x.go(2); uint32_t since = x.s.since;
    for (int i = 0; i < 5; i++) { x.on(B, "edit"); x.go(2); x.on(A, "read"); x.go(2); CHECK(x.s.activity == ACT_READ && x.s.since == since); }
    x.on(B, "edit"); x.go(31); x.on(B, "edit"); x.go(1); CHECK(x.s.activity == ACT_EDIT);
  }
  {  // a chat closed without a word is forgotten, a question after an hour
    Sim x; x.on(A, "prompt"); x.go(21 * 60); CHECK(x.s.status == ST_IDLE); x.go(11 * 60); CHECK(x.s.status == ST_SLEEP);
    x.on(A, "question"); x.go(59 * 60); CHECK(x.s.status == ST_NEEDS && x.s.waiting == 1);
    // After an hour he rests again, but goes on reminding you, for 12 hours at most.
    x.go(2 * 60); CHECK(x.s.status == ST_IDLE && x.s.waiting == 1); uint32_t asked = x.s.waitSince;
    x.go(60 * 60); CHECK(x.s.status == ST_SLEEP && x.s.waiting == 1 && x.s.waitSince == asked && x.t - asked > 120 * 60000);
    x.go(11 * 3600); CHECK(x.s.waiting == 0 && x.s.status == ST_SLEEP);
  }
  {  // an old question never hides anything: not work, not a result, not a newer question
    Sim x; x.on(A, "question"); x.go(61 * 60);
    x.on(B, "read"); x.go(1); CHECK(x.s.status == ST_WORKING && x.s.waiting == 1);
    x.on(B, "done"); x.go(1); CHECK(x.s.status == ST_DONE); x.go(10); CHECK(x.s.status == ST_IDLE && x.s.waiting == 1);
    x.on(B, "question"); x.go(1); CHECK(x.s.status == ST_NEEDS && x.s.waiting == 2 && x.t - x.s.since < 5000);
    x.on(B, "answered"); x.on(B, "end"); x.go(1); CHECK(x.s.status == ST_IDLE && x.s.waiting == 1);
    x.on(A, "answered"); x.on(A, "end"); x.go(1); CHECK(x.s.waiting == 0);
  }
  for (const char* e : {"end", "prompt"}) {  // the reminder goes when the chat ends or goes on
    Sim x; x.on(A, "question"); x.go(61 * 60); CHECK(x.s.waiting == 1); x.on(A, e); x.go(1); CHECK(x.s.waiting == 0);
  }
  {  // the same chat asks again after its "answered" got lost: that is a new question
    Sim x; x.on(A, "question"); x.go(61 * 60); CHECK(x.s.status == ST_IDLE); x.on(A, "question"); x.go(1);
    CHECK(x.s.status == ST_NEEDS && x.t - x.s.since < 5000);
  }
  {  // old questions don't keep the places of chats that need you now
    Sim x; for (uint32_t i = 1; i < 9; i++) x.on(i, "question");
    CHECK(x.s.waiting == 8); x.go(61 * 60); x.on(50, "question"); x.go(1); CHECK(x.s.status == ST_NEEDS && x.s.waiting == 8);
    for (uint32_t i = 60; i < 80; i++) { x.on(i, "read"); x.go(1); } CHECK(x.s.status == ST_NEEDS && x.t - x.s.since < 40000);
  }
  {  // several at once: the count, and the one that waits longest
    Sim x; x.on(A, "question"); x.go(120); x.on(B, "ask"); x.go(60); CHECK(x.s.waiting == 2 && x.t - x.s.since >= 180000);
    x.on(A, "answered"); x.go(1); CHECK(x.s.status == ST_NEEDS && x.s.waiting == 1 && x.t - x.s.since < 70000);
    x.on(C, "maybe"); x.go(1); CHECK(x.s.waiting == 1);  // may be through already, so it doesn't count yet
    x.on(C, "ask"); x.go(1); CHECK(x.s.waiting == 2);
  }
  { Sim x; x.on(A, "maybe"); CHECK(x.s.status == ST_NEEDS && x.s.waiting == 1); x.go(13); CHECK(x.s.waiting == 0); }
  {  // no news: he says so after 8 minutes, and after 20 while a step still runs
    Sim x; x.on(A, "prompt"); x.on(A, "read"); x.on(A, "tooldone"); uint32_t t = x.t; x.go(7 * 60); CHECK(!x.s.silent);
    x.go(2 * 60); CHECK(x.s.silent && x.s.status == ST_WORKING && x.s.heard == t);
    x.on(A, "read"); CHECK(!x.s.silent && x.s.status == ST_WORKING);
    x.go(19 * 60); CHECK(!x.s.silent); x.go(2 * 60); CHECK(x.s.silent && x.s.status == ST_WORKING);
    x.go(40 * 60); CHECK(!x.s.silent && x.s.status == ST_IDLE);
  }
  {  // a silent chat gives way to one with news, and to a question
    Sim x; x.on(A, "prompt"); x.go(9 * 60); CHECK(x.s.silent); x.on(B, "edit"); x.go(1); CHECK(!x.s.silent && x.s.activity == ACT_EDIT);
    x.on(B, "end"); x.go(1); CHECK(x.s.silent); x.on(B, "question"); x.go(1); CHECK(!x.s.silent && x.s.status == ST_NEEDS);
  }
  {  // An open build can still be active while a newer thinking chat has gone silent.
    Sim x; x.on(A, "run"); x.go(60); x.on(B, "prompt"); x.go(9 * 60);
    CHECK(!x.s.silent && x.s.status == ST_WORKING && x.s.activity == ACT_RUN);
  }
  {  // An old unanswered question and a new permission are different requests.
    Sim x; x.on(A, "question"); x.go(61 * 60); x.on(A, "ask"); x.go(4);
    x.on(A, "tooldone"); CHECK(x.s.status == ST_WORKING && !x.s.waiting);
  }
  {  // a late message after the chat was closed doesn't bring it back
    Sim x; x.on(A, "run"); x.go(2); x.on(A, "end"); x.t += 200; x.on(A, "tooldone"); CHECK(x.s.status == ST_IDLE);
  }
  {  // more chats than places: a waiting one is kept
    Sim x; x.on(1, "question"); for (uint32_t i = 2; i < 40; i++) { x.on(i, i % 3 ? "read" : "done"); x.go(1); }
    CHECK(x.s.status == ST_NEEDS); x.on(1, "answered"); x.go(1); CHECK(x.s.status != ST_NEEDS);
  }
  {  // helpers of all chats, and a helper working on behind a question
    Sim x; x.on(A, "prompt"); x.on(A, "helper"); x.on(B, "prompt"); x.on(B, "helper"); CHECK(x.s.helpers == 2);
    x.on(A, "question"); x.go(5); x.on(A, "read"); x.on(A, "tooldone"); CHECK(x.s.status == ST_NEEDS);
    x.on(A, "answered"); x.on(A, "read"); CHECK(x.s.status == ST_WORKING);
  }
  {  // before linking again, all chats share one place, as before
    Sim x; x.on(0, "prompt"); x.go(3); x.on(0, "question"); x.go(3); x.on(0, "answered"); x.go(1); CHECK(x.s.status == ST_THINKING);
    x.on(0, "done"); x.go(1); CHECK(x.s.status == ST_DONE); x.go(9); CHECK(x.s.status == ST_IDLE && x.s.unread);
  }
  for (const char* e : {"run", "question"}) {  // linked again while a chat was open: its old state doesn't stay
    Sim x; x.on(0, e); x.go(5); x.on(A, "prompt"); x.go(1); CHECK(x.s.status == ST_THINKING);
    x.on(A, "end"); x.go(1); CHECK(x.s.status == ST_IDLE);
  }
  {  // the button wakes him
    Sim x; x.on(A, "end"); x.go(11 * 60); CHECK(x.s.status == ST_SLEEP); x.s.wake(x.t); x.go(5); CHECK(x.s.status == ST_IDLE);
    x.go(11 * 60); CHECK(x.s.status == ST_SLEEP);
  }
  {  // tidying clears the old figure of the chat
    Sim x; x.s.context = 90; x.on(A, "run"); x.on(A, "compact"); CHECK(x.s.status == ST_TIDY && x.s.context == 90);
    x.on(A, "compacted"); CHECK(x.s.status == ST_THINKING && x.s.context < 0);
  }
  {  // he doesn't sweat for a chat that is closed, but goes on when only a new message comes
    Sim x; x.s.context = 90; x.on(A, "prompt"); CHECK(x.s.context == 90); x.on(A, "end"); CHECK(x.s.context < 0);
    x.s.context = 90; x.on(B, "start"); CHECK(x.s.context < 0);
  }
  {  // only a mailbox and no linked computer: he still falls asleep
    State face, cloud; Chats c; face.cloud = true; for (uint32_t t = 0; t < 11 * 60000; t += 1000) c.show(face, cloud, t);
    CHECK(face.status == ST_SLEEP && !face.linked);
  }
  {  // millis() starts over after 49 days
    Sim x(0xFFFFFFFFu - 3000); x.on(A, "question"); x.go(5); x.on(B, "read"); x.go(5); CHECK(x.s.status == ST_NEEDS);
    x.on(A, "end"); x.go(2); CHECK(x.s.status == ST_WORKING);
  }
  {  // A new task in a second chat interrupts even the party.
    Sim x; x.on(A, "prompt"); x.go(601); x.on(A, "done"); CHECK(x.s.bigDone);
    x.go(2); x.on(B, "read"); CHECK(x.s.status == ST_WORKING);
    x.on(B, "end"); x.go(1); CHECK(x.s.status == ST_IDLE && x.s.unread);  // it doesn't start again
  }
  {  // Work that was already going on in a second chat doesn't.
    Sim x; x.on(B, "prompt"); x.on(B, "run"); x.on(A, "prompt"); x.go(601); x.on(A, "done");
    x.go(2); x.on(B, "read"); CHECK(x.s.status == ST_DONE && x.s.bigDone);
  }
  CHECK(Chats::idFrom("") == 0 && Chats::idFrom("0") == 0 && Chats::idFrom("a1") != Chats::idFrom("a2"));
  { Sim x; CHECK(!x.c.event(x.s, "nonsense", A, 1)); CHECK(!x.s.linked); }
  puts(failed ? "FAILED" : "All chat tests passed");
  return failed != 0;
}
