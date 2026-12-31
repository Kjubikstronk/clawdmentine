// Cloud work: what Claude does in the cloud, as told by the user's own mailbox.
// Plain C++ with no hardware access, covered by tests/test_mailbox.cpp. The
// network part is in net.cpp, and chats.h decides when the face shows it.
#pragma once
#include "state.h"

struct Mailbox {
  char host[80] = "", key[68] = "";
  State work;  // what the cloud is doing
  bool on() const { return host[0]; }
  // Takes "HOST#KEY" from the mailbox's setup page, also with quotes, spaces or https://
  // around it. False if it is something else, and then nothing changes. Otherwise what the
  // old mailbox said is dropped.
  bool set(const char* line);
  // Why set() said no, in words for the owner.
  static const char* why(const char* line);
  // It stopped answering, so stop showing its state. What was already seen is kept,
  // so that news from the meantime still counts afterwards.
  void lost(uint32_t now);
  // The newest answer. "n" changes with every new "done".
  void heard(const char* what, uint32_t n, uint32_t now);
  void loop(uint32_t now);

 private:
  char want[12] = "idle";
  uint32_t wantN = 0;
  bool first = true, gone = false;
  void rest(uint32_t now);
};
