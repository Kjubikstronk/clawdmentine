// Run in the firmware folder: g++ -std=c++17 tests/test_update.cpp -o t && ./t
#include <assert.h>
#include <stdio.h>
#include <vector>
#include "../clawdmentine/update_ask.h"
#include "../clawdmentine/update_check.h"
typedef std::vector<uint8_t> Bytes;

static Bytes image(size_t n, bool program, uint8_t chip = 5, const char* mark = UPDATE_MARK) {
  Bytes b(n);
  for (size_t i = 0; i < n; i++) b[i] = i * 31 >> 3;
  b[0] = 0xE9; b[12] = chip; b[13] = 0;
  const uint8_t M[4] = {0x32, 0x54, 0xCD, 0xAB};
  memcpy(&b[32], program ? M : (const uint8_t*)"PPPP", 4);
  if (program) memcpy(&b[n / 2], mark, strlen(mark));
  return b;
}
static bool run(const Bytes& in, size_t piece, Bytes& got) {
  UpdateCheck c;
  got.clear();
  for (size_t i = 0; i < in.size(); i += piece)
    if (!c.feed(&in[i], piece < in.size() - i ? piece : in.size() - i,
                [&](const uint8_t* p, size_t n) { got.insert(got.end(), p, p + n); return true; })) return false;
  assert(got.size() == c.program);
  return c.complete();
}

int main(int argc, char** argv) {
  {  // one request, the right code, one upload
    UpdateAsk a;
    assert(!a.enter(1, 0, 1) && !a.start(1, 0));
    assert(a.ask(1, 482716 - 100000, 1000) && a.code == 482716);
    assert(!a.ask(2, 5, 2000) && !a.enter(2, 482716, 2000) && a.code == 482716);  // someone else
    assert(a.ask(1, 5, 2000) && a.code == 482716);                             // the page was reloaded
    assert(!a.start(1, 482716));                                               // not typed yet
    assert(!a.enter(1, 1111, 3000) && !a.enter(1, 0, 3000) && a.state == UpdateAsk::ASKED);
    assert(a.ask(1, 5, 3000) && a.enter(1, 482716, 3000) && !a.ask(2, 5, 3000));
    assert(!a.start(2, 482716) && !a.start(1, 1111) && !a.start(1, 0) && a.start(1, 482716));
    assert(!a.late(999999) && !a.ask(2, 5, 999999) && !a.start(1, 482716));
    a.end();
    assert(!a.start(1, 482716) && !a.start(1, 0) && !a.enter(1, 0, 5000));
    // three wrong codes, also with asking again in between, close it for ten minutes
    assert(a.ask(2, 7, 5000) && !a.enter(2, 1, 5000) && a.ask(2, 7, 5000) && !a.enter(2, 1, 5000) && !a.enter(2, 1, 5000));
    assert(a.state == UpdateAsk::NO && a.locked(5000) && !a.ask(2, 7, 605000) && !a.ask(3, 7, 605000));
    assert(a.ask(3, 7, 605001) && a.code == 100007);
    a.end();
    assert(a.ask(2, 7, 5000));
    assert(!a.late(125000) && a.late(125001) && !a.late(4990));
  }
  {  // A cut just after the order is committed must boot the same firmware.
    bool confirmed = false, ordered = false;
    auto save = [&] { assert(confirmed); return ordered = true; };
    assert(!prepareGift(true, [] { return false; }, save) && !ordered);
    assert(prepareGift(true, [&] { return confirmed = true; }, save) && ordered);
    assert(prepareGift(false, [] { assert(false); return false; }, [] { return true; }));
    assert(!prepareGift(false, [] { return true; }, [] { return false; }));
  }
  {  // Simulate power loss at the instant the next boot image becomes active.
    struct Flash {
      bool online = false, writable = true;
      bool putBool(const char* key, bool value) {
        assert(!strcmp(key, "upwifi"));
        if (!writable) return false;
        online = value;
        return true;
      }
    } f;
    assert(!finishUpdate(f, true, [&] { assert(f.online); return true; }));
    assert(!finishUpdate(f, false, [&] { assert(!f.online); return true; }));
    assert(finishUpdate(f, true, [] { return false; }));
    f.writable = false;
    assert(finishUpdate(f, true, [] { assert(false); return true; }));
  }
  Bytes prog = image(90000, true), whole = image(0x10000, false), got;
  whole.insert(whole.end(), prog.begin(), prog.end());
  for (size_t piece : {1, 7, 1000, 1436, 65536, 200000}) {
    assert(run(prog, piece, got) && got == prog);
    assert(run(whole, piece, got) && got == prog);
  }
  assert(!run(image(90000, true, 9), 1436, got));                                 // another chip
  assert(!run(image(90000, true, 5, "Clawdmentine-can-upd"), 1436, got));         // could not update itself again
  assert(!run(image(0x10000, false), 1436, got));                                 // the first part only
  assert(!run(Bytes(5000, 'x'), 1436, got) && got.empty());                       // not a program at all
  Bytes twice = image(0x10000, false), first = twice;
  twice.insert(twice.end(), first.begin(), first.end());
  assert(!run(twice, 1436, got) && got.empty());
  if (argc > 1) {  // the real file: test_update clawdmentine.bin
    FILE* f = fopen(argv[1], "rb");
    assert(f);
    Bytes b(1 << 22);
    b.resize(fread(b.data(), 1, b.size(), f));
    fclose(f);
    assert(run(b, 1436, got) && got.size() == b.size() - 0x10000 && !memcmp(got.data(), &b[0x10000], got.size()));
    puts("The real file is accepted");
  }
  puts("All update tests passed");
}
