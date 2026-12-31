// Claude Code can run several chats at once. This keeps each one's state apart and
// picks what the face shows. Plain C++, covered by tests/test_chats.cpp.
//
// Order: a question on this computer, a cloud question, a chat that just finished,
// then work. So a second chat can't hide that the first one waits for you.
#pragma once
#include "state.h"

struct Chats {
  static const int COUNT = 8;
  // id tells the chats apart. 0 means the computer didn't say (linked before
  // version 2026.12.30-6), and all of those share one place.
  bool event(State& face, const char* name, uint32_t id, uint32_t now);
  // Works out what to show. Call it on every loop. "cloud" comes from the mailbox.
  void show(State& face, State& cloud, uint32_t now);
  void clear();
  static uint32_t idFrom(const char* session);

 private:
  struct Chat { State s; uint32_t id = 0; bool used = false; } chat[COUNT];
  const State* last = nullptr;  // the one on the face
  bool seen = false;            // you wrote something, so older results are no news
};
