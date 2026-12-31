// Looks through an update while it arrives, so that a wrong file never gets
// started. Plain C++, covered by tests/test_update.cpp.
//
// clawdmentine.bin holds everything for a cable install, and the program itself
// starts 64 KB into it. An update only needs the program, so the first part is
// skipped. A file with only the program works too.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Only programs that can update themselves carry this text. Without it, one wrong
// update would mean going back to the cable.
#define UPDATE_MARK "Clawdmentine-can-update-1"

// A pending trial would roll back on the restart used to pack. Finish
// that transition before committing an order that must survive a reset.
template<class Confirm, class Save>
bool prepareGift(bool trial, Confirm confirm, Save writeOrder) {
  return (!trial || confirm()) && writeOrder();
}

// Selecting the new boot image is the final step. A power cut after it
// must leave the WiFi trial requirement in place, even before the reply.
template<class Store, class Finish>
const char* finishUpdate(Store& store, bool online, Finish selectImage) {
  if (!store.putBool("upwifi", online)) return "Could not save update settings. Please try again";
  return selectImage() ? nullptr : "The file arrived damaged. Please try again";
}

class UpdateCheck {
 public:
  enum { HEAD = 36, PROGRAM_AT = 0x10000 };
  bool wrong = false;    // not a program for this chip
  size_t program = 0;    // bytes of the program seen so far

  // Hands every piece of the program to write(data, length).
  template <class F> bool feed(const uint8_t* p, size_t n, F write) {
    while (n && !wrong) {
      if (headLen < HEAD) {
        head[headLen++] = *p++;
        n--; pos++;
        if (headLen < HEAD) continue;
        if (!isImage()) { wrong = true; break; }
        if (isProgram()) { if (!out(head, HEAD, write)) return false; }
        else if (skipped) wrong = true;
        else skipping = skipped = true;
      } else if (skipping) {
        size_t skip = PROGRAM_AT - pos < n ? PROGRAM_AT - pos : n;
        p += skip; n -= skip; pos += skip;
        if (pos == PROGRAM_AT) skipping = false, headLen = 0;
      } else {
        pos += n;
        return out(p, n, write);
      }
    }
    return !wrong;
  }
  bool complete() const { return !wrong && marked && !skipping && headLen == HEAD; }

 private:
  uint8_t head[HEAD];
  size_t headLen = 0, pos = 0, match = 0;
  bool skipping = false, skipped = false, marked = false;

  bool isImage() const { return head[0] == 0xE9 && head[12] == 5 && head[13] == 0; }  // 5 = ESP32-C3
  bool isProgram() const {
    static const uint8_t MAGIC[4] = {0x32, 0x54, 0xCD, 0xAB};  // starts the description every program has
    return !memcmp(head + 32, MAGIC, 4);
  }
  template <class F> bool out(const uint8_t* p, size_t n, F write) {
    static const char mark[] = UPDATE_MARK;  // its first letter comes only once
    for (size_t i = 0; i < n && !marked; i++) {
      match = p[i] == mark[match] ? match + 1 : p[i] == mark[0] ? 1 : 0;
      if (match == sizeof mark - 1) marked = true;
    }
    program += n;
    return write(p, n);
  }
};
