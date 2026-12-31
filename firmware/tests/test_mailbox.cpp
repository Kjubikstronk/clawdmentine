// Run in the firmware folder: g++ -std=c++17 tests/test_mailbox.cpp clawdmentine/{chats,mailbox,state}.cpp -o t && ./t
#include <initializer_list>
#include <stdio.h>
#include <string.h>
#include "../clawdmentine/chats.h"
#include "../clawdmentine/mailbox.h"

static int failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed++; } } while (0)

struct Sim {
  State s; Chats c; Mailbox m; uint32_t t = 100000;
  Sim() { m.set("box.example.workers.dev#abcdefghijklmnop"); heard("idle", 0); go(1); }
  void heard(const char* w, uint32_t n) { m.heard(w, n, t); }
  void local(const char* e) { c.event(s, e, 1, t); }
  void go(uint32_t sec) { for (uint32_t i = 0; i < sec * 10; i++) { t += 100; m.loop(t); c.show(s, m.work, t); } }
};

int main() {
  {  // the line from the setup page
    Mailbox m;
    CHECK(m.set("box.me.workers.dev#0123456789abcdef-_") && !strcmp(m.host, "box.me.workers.dev") && !strcmp(m.key, "0123456789abcdef-_"));
    CHECK(!m.set("box.me.workers.dev") && !m.set("#0123456789abcdef") && !m.set("box/x.dev#0123456789abcdef"));
    for (const char* line : {"\"box.me.dev#0123456789abcdef-_\"", " \"https://box.me.dev/#0123456789abcdef-_\" ", "HTTP://box.me.dev#0123456789abcdef-_\r\n",
                             "\xE2\x80\x9C""box.me.dev/ #0123456789abcdef-_\xE2\x80\x9D", "`box.me.dev#0123456789abcdef-_`", "'box.me.dev#0123456789abcdef-_',"}) {
      Mailbox p; CHECK(p.set(line) && !strcmp(p.host, "box.me.dev") && !strcmp(p.key, "0123456789abcdef-_"));
    }
    const char* first = "CLAWDMENTINE_MAILBOX=\"https://box.me.dev#0123456789abcdef\"";
    CHECK(!m.set(first) && strstr(Mailbox::why(first), "first line") && strstr(Mailbox::why("box.me.dev"), "missing"));
    CHECK(!m.set("\" \"") && !m.set("") && !m.set("#") && !m.set("https://#0123456789abcdef") && !m.set("box.dev#0123456789!abcdef"));
    Mailbox q; CHECK(q.set("box.me.dev # 01234567\n89abcdef") && !strcmp(q.key, "0123456789abcdef"));  // spaces came from copying
    CHECK(!m.set("box.dev#short") && !m.set("box.dev#0123456789abcdef\r\nX: y") && !m.set("nodots#0123456789abcdef"));
    CHECK(!strcmp(m.host, "box.me.workers.dev"));  // a bad line changes nothing
  }
  {  // a cloud turn
    Sim x; x.heard("thinking", 1); x.go(1); CHECK(x.s.status == ST_THINKING);
    x.heard("edit", 2); x.go(1); CHECK(x.s.status == ST_WORKING && x.s.activity == ACT_EDIT);
    x.go(3600); CHECK(x.s.status == ST_WORKING);  // still busy in the mailbox, so never "ready"
    x.heard("done", 3); x.go(1); CHECK(x.s.status == ST_DONE && x.s.unread);
    x.go(20); CHECK(x.s.status == ST_IDLE);       // celebrates once
    x.heard("done", 4); x.go(1); CHECK(x.s.status == ST_DONE);
    x.heard("idle", 0); x.go(20); CHECK(x.s.status == ST_IDLE);
  }
  {  // a cloud question, answered
    Sim x; x.heard("needs-you", 1); x.go(60); CHECK(x.s.status == ST_NEEDS);
    x.heard("thinking", 2); x.go(1); CHECK(x.s.status == ST_THINKING);
    x.heard("idle", 0); x.go(1); CHECK(x.s.status == ST_IDLE);
  }
  {  // a cloud question outlives a local session, but is no news after a restart
    Sim x; x.heard("needs-you", 1); x.go(5); x.local("end"); x.go(1); CHECK(x.s.status == ST_NEEDS);
    Mailbox m; m.set("box.example.dev#abcdefghijklmnop");
    m.heard("needs-you", 7, 1000); CHECK(m.work.status == ST_IDLE);
  }
  {  // a local question is never hidden
    Sim x; x.local("question"); x.heard("edit", 1); x.go(30); CHECK(x.s.status == ST_NEEDS);
    x.heard("done", 2); x.go(5); CHECK(x.s.status == ST_NEEDS);
    x.heard("idle", 0); x.go(5); CHECK(x.s.status == ST_NEEDS);
  }
  {  // local work is shown first, and the cloud's work after it
    Sim x; x.local("prompt"); x.heard("edit", 1); x.go(5); CHECK(x.s.status == ST_THINKING);
    x.local("done"); x.go(12); CHECK(x.s.status == ST_WORKING);
    x.local("prompt"); x.heard("done", 2); x.go(3); CHECK(x.s.status == ST_THINKING);
    x.heard("needs-you", 3); x.go(2); CHECK(x.s.status == ST_NEEDS);
  }
  {  // the end of cloud work doesn't end local work
    Sim x; x.heard("run", 1); x.go(2); x.local("read"); x.heard("idle", 0); x.go(5); CHECK(x.s.status == ST_WORKING);
  }
  for (const char* e : {"start", "helper", "helperdone", "compacted", "answered", "idle", "end"}) {
    // these bring no local work, so the cloud's news still count
    Sim x; x.heard("run", 1); x.go(2); x.local(e); x.go(5); CHECK(x.s.status == ST_WORKING);
    x.heard("done", 2); x.go(2); CHECK(x.s.status == ST_DONE);
    Sim y; y.heard("run", 1); y.go(2); y.local(e); y.go(5); y.heard("idle", 0); y.go(2); CHECK(y.s.status == ST_IDLE);
  }
  {  // the cloud doesn't count as a linked computer
    Sim x; x.heard("run", 1); x.go(2); CHECK(x.s.status == ST_WORKING && !x.s.linked);
    x.local("start"); x.go(1); x.heard("done", 2); x.go(1); CHECK(x.s.linked);
  }
  {  // after a restart, only work counts
    Mailbox m; m.set("box.example.dev#abcdefghijklmnop");
    m.heard("done", 7, 1000); CHECK(m.work.status == ST_IDLE);
    Mailbox w; w.set("box.example.dev#abcdefghijklmnop"); w.heard("edit", 7, 2000); CHECK(w.work.status == ST_WORKING);
  }
  {  // the mailbox stopped answering
    Sim x; x.heard("run", 1); x.go(2); x.m.lost(x.t); x.go(1); CHECK(x.s.status == ST_IDLE);
  }
  {  // a message from this computer that changes nothing doesn't keep a cloud question
    Sim x; x.heard("needs-you", 1); x.go(1); x.local("read"); x.go(1); CHECK(x.s.status == ST_NEEDS);
    x.heard("idle", 0); x.go(1); CHECK(x.s.status == ST_WORKING);
  }
  {  // a question gives way to tidying, which has no time limit
    Sim x; x.heard("needs-you", 1); x.go(5); x.heard("tidying", 2); x.go(1); CHECK(x.s.status == ST_TIDY);
    x.go(900); CHECK(x.s.status == ST_THINKING || x.s.status == ST_TIDY); x.heard("idle", 0); x.go(1); CHECK(x.s.status == ST_IDLE);
  }
  {  // news from while the WiFi was off
    Sim x; x.heard("needs-you", 2); x.go(5); x.m.lost(x.t); x.go(1); CHECK(x.s.status == ST_IDLE);
    x.heard("needs-you", 3); x.go(1); CHECK(x.s.status == ST_NEEDS);
    x.m.lost(x.t); x.go(1); x.heard("needs-you", 3); x.go(1); CHECK(x.s.status == ST_NEEDS);  // still open
    x.heard("done", 4); x.go(20); CHECK(x.s.status == ST_IDLE); x.m.lost(x.t); x.heard("done", 4); x.go(1); CHECK(x.s.status == ST_IDLE);
    x.m.lost(x.t); x.heard("done", 5); x.go(1); CHECK(x.s.status == ST_DONE);
  }
  {  // a long tidying up in the cloud ends when the mailbox says so
    Sim x; x.heard("tidying", 1); x.go(400); CHECK(x.s.status == ST_TIDY); x.heard("run", 1); x.go(1); CHECK(x.s.status == ST_WORKING);
  }
  {  // another mailbox, which has nothing to say
    Sim x; x.heard("run", 5); x.go(2); CHECK(x.s.status == ST_WORKING); CHECK(x.m.set("other.example.dev#abcdefghijklmnop"));
    x.go(1); x.heard("idle", 0); x.go(1); CHECK(x.s.status == ST_IDLE);
    x.heard("run", 1); x.go(2); CHECK(!x.m.set("broken")); x.go(1); CHECK(x.s.status == ST_WORKING);
  }
  if (!failed) printf("mailbox: all fine\n");
  return failed;
}
