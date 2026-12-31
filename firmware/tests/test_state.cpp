// Run in the firmware folder: g++ -std=c++17 tests/test_state.cpp clawdmentine/state.cpp -o t && ./t
#include <stdio.h>
#include "../clawdmentine/state.h"

static int failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed++; } } while (0)

int main() {
  const uint32_t MIN = 60000;
  {  // a normal turn
    State s; s.event("prompt", 1000); CHECK(s.status == ST_THINKING);
    s.event("tool", 5000); CHECK(s.status == ST_WORKING);
    s.event("tooldone", 9000); CHECK(s.since == 5000);  // the work timer keeps running
    s.event("done", 12000); CHECK(s.status == ST_DONE && s.unread);
    s.tick(14599); CHECK(s.status == ST_DONE && s.shortDone);
    s.tick(14600); CHECK(s.status == ST_IDLE && s.unread);
    s.tick(12000 + 11 * MIN); CHECK(s.status == ST_SLEEP && s.unread);
    s.event("prompt", 12000 + 12 * MIN); CHECK(s.status == ST_THINKING && !s.unread);
  }
  {  // hooks arriving out of order
    State s; s.event("ask", 5000); s.event("tool", 5100); CHECK(s.status == ST_NEEDS);
    s.event("tooldone", 5900); CHECK(s.status == ST_WORKING);  // answered quickly
    s.event("ask", 9000); s.event("tool", 12000); CHECK(s.status == ST_WORKING);
    s.event("done", 13000); s.event("tooldone", 13200); CHECK(s.status == ST_DONE);
    s.event("prompt", 13400); CHECK(s.status == ST_THINKING);
  }
  {  // an event stamped just after the tick's clock was read
    State s; s.event("prompt", 1003); s.tick(1000); CHECK(s.status == ST_THINKING);
    s.event("done", 2003); s.tick(2000); CHECK(s.status == ST_DONE);
    s.event("start", 20003); s.tick(20000); CHECK(s.status == ST_DONE);
  }
  {  // Claude's own question: only the answer clears it, not another step finishing
    State s; s.event("run", 1000); s.event("question", 5000); s.event("tooldone", 6000);
    CHECK(s.status == ST_NEEDS);
    s.event("ask", 11000); s.event("tooldone", 15000); s.tick(60000); CHECK(s.status == ST_NEEDS);
    s.event("answered", 61000); CHECK(s.status == ST_THINKING);
    s.event("tool", 62000); s.event("answered", 63000); CHECK(s.status == ST_WORKING);
    s.event("question", 70000); s.event("read", 75000); CHECK(s.status == ST_WORKING);  // "answered" got lost
    s.event("question", 80000); s.event("done", 81000); s.event("ask", 90000);
    s.event("tooldone", 95000); CHECK(s.status == ST_WORKING);  // a later permission prompt is not a question
  }
  {  // a long chat is compacted
    State s; s.event("run", 1000); s.event("compact", 5000); CHECK(s.status == ST_TIDY);
    s.event("tooldone", 5200); s.event("run", 5300); CHECK(s.status == ST_TIDY);  // late ones
    s.context = 90; s.event("compacted", 60000); CHECK(s.status == ST_THINKING && s.context < 0);
    s.event("done", 70000); s.event("compact", 71000); s.event("compacted", 90000); CHECK(s.status == ST_IDLE);
    s.event("compacted", 91000); CHECK(s.status == ST_IDLE);
    s.event("compact", 100000); s.event("prompt", 101000); CHECK(s.status == ST_THINKING);
    s.event("compact", 110000); s.event("edit", 113000); CHECK(s.status == ST_WORKING);
    s.event("ask", 120000); s.event("compact", 121000); CHECK(s.status == ST_NEEDS);
    s.event("done", 130000); s.event("compact", 140000); s.tick(140000 + 6 * MIN); CHECK(s.status == ST_IDLE);
  }
  {  // a long task gets the big dance, and waiting for you doesn't count
    State s; s.event("prompt", 1000); s.event("run", 5000); s.event("done", 1000 + 10 * MIN);
    CHECK(s.bigDone); s.tick(1000 + 10 * MIN + 14000); CHECK(s.status == ST_DONE);
    s.tick(1000 + 10 * MIN + 16001); CHECK(s.status == ST_IDLE);
    s.event("prompt", 20 * MIN); s.event("question", 21 * MIN); s.event("answered", 40 * MIN);
    s.event("done", 41 * MIN); CHECK(!s.bigDone);
    s.event("prompt", 50 * MIN); s.event("prompt", 56 * MIN); s.event("edit", 58 * MIN);
    s.event("done", 61 * MIN); CHECK(s.bigDone);
    s.event("prompt", 62 * MIN); s.event("done", 63 * MIN); CHECK(!s.bigDone && !s.shortDone);
    s.tick(63 * MIN + 7000); CHECK(s.status == ST_DONE); s.tick(63 * MIN + 8000); CHECK(s.status == ST_IDLE);
  }
  {  // helper agents
    State s; s.event("prompt", 1000); s.event("helper", 2000); s.event("helper", 2100); CHECK(s.helpers == 2);
    CHECK(s.status == ST_THINKING); s.event("helperdone", 9000); CHECK(s.helpers == 1);
    s.event("done", 10000); CHECK(s.helpers == 1);  // one still runs in the background
    s.event("helperdone", 11000); s.event("helperdone", 12000); CHECK(s.helpers == 0 && s.status == ST_DONE);
    s.event("helper", 13000); s.tick(13000 + 16 * MIN); CHECK(s.helpers == 0);
    s.event("prompt", 40 * MIN); s.event("helper", 41 * MIN); s.event("idle", 42 * MIN); CHECK(s.helpers == 0);
  }
  {  // a permission prompt while helpers and other steps go on (needs the starts, as Claude Code sends them)
    auto needs = [](State& s) { return s.status == ST_NEEDS; };
    State s; s.event("prompt", 1000); s.event("tool", 2000); s.event("helper", 2100); s.event("tooldone", 2200);  // in the background
    s.event("run", 9000); s.event("maybe", 9100); s.event("ask", 15000); CHECK(needs(s));
    s.event("read", 20000); CHECK(needs(s)); s.event("tooldone", 20300); CHECK(needs(s));  // the helper's
    s.event("read", 21000); s.event("tooldone", 90000); CHECK(needs(s));  // approved while the helper reads
    s.event("tooldone", 90500); CHECK(s.status == ST_WORKING);

    s = State(); s.event("prompt", 1000);  // Claude waits for two helpers, and one of them needs you
    s.event("tool", 2000); s.event("tool", 2010); s.event("helper", 2100); s.event("helper", 2110);
    s.event("run", 8000); s.event("maybe", 8100); s.event("ask", 14000);
    s.event("edit", 16000); s.event("tooldone", 17000); CHECK(needs(s));
    s.event("tooldone", 20000); CHECK(s.status == ST_WORKING);
    s.event("helperdone", 21000); s.event("tooldone", 21100); s.event("helperdone", 22000); s.event("tooldone", 22100);
    s.event("run", 23000); s.event("maybe", 23100); s.event("ask", 29000); CHECK(needs(s));
    s.event("tooldone", 30000); CHECK(s.status == ST_WORKING);

    s = State(); s.event("prompt", 1000);  // three steps at once, one has to wait
    s.event("read", 2000); s.event("read", 2010); s.event("run", 2020); s.event("maybe", 2100);
    s.event("tooldone", 2500); s.event("ask", 8100); s.event("tooldone", 9000); CHECK(needs(s));
    s.event("tooldone", 20000); CHECK(s.status == ST_WORKING);
    s.event("run", 21000); s.event("run", 21001); s.event("maybe", 21100); s.event("ask", 27000);  // a finish got lost
    s.event("tooldone", 28000); CHECK(needs(s)); s.event("read", 31000); CHECK(s.status == ST_WORKING);
  }
  {  // permission prompts
    State s; s.event("run", 1000); CHECK(s.activity == ACT_RUN);
    s.event("maybe", 1050); CHECK(s.status == ST_NEEDS);
    s.tick(13100); CHECK(s.status == ST_WORKING);         // approved, build is running
    s.event("maybe", 20000); s.event("ask", 26000);
    s.tick(60000); CHECK(s.status == ST_NEEDS);           // confirmed, still waiting
    s.event("tooldone", 61000); s.event("maybe", 70000);
    s.tick(82100); CHECK(s.status == ST_WORKING);         // the next prompt starts fresh
  }
  {  // a second session opens, and an interrupt
    State s; s.event("tool", 5000); s.event("start", 6000); CHECK(s.status == ST_WORKING);
    s.event("idle", 7000); s.event("tooldone", 7200); CHECK(s.status == ST_IDLE);
    State b; b.event("tool", 100); CHECK(b.status == ST_WORKING);  // first event after power-on
  }
  {  // Claude Code closed mid-task
    State s; s.event("tool", 0); s.tick(19 * MIN); CHECK(s.status == ST_WORKING);
    s.tick(21 * MIN); CHECK(s.status == ST_WORKING && s.noNews(21 * MIN));  // a long step, or closed: he says he hears nothing
    s.tick(61 * MIN); CHECK(s.status == ST_IDLE);
  }
  {  // millis() wraps after 49 days
    State s; s.event("done", 0xFFFFFF00u); s.tick(1000); CHECK(s.status == ST_DONE);
    s.tick(9000); CHECK(s.status == ST_IDLE);
  }
  {  // limits
    Limit l; CHECK(l.now(1800000000) < 0);
    l.pct = 80; l.resetsAt = 1800000000;
    CHECK(l.now(1799999999) == 80); CHECK(l.now(1800000000) == 0); CHECK(l.now(5) == 80);
  }
  State s; CHECK(!s.event("nonsense", 1)); CHECK(!s.event("", 1));
  puts(failed ? "FAILED" : "All state tests passed");
  return failed != 0;
}
