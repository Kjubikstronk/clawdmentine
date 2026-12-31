#pragma once
#include <stdint.h>

// The original boolean is stored as a byte. Keep 0 and 1 unchanged.
// A new link has one step left until the first event arrives.
struct LinkState {
  uint8_t saved = 0;
  bool pending = false;
  template<class Store> bool load(Store& store) {
    saved = store.getUChar("linked", 0);
    pending = saved == 2;
    return saved == 1;
  }
  template<class Store> void save(Store& store, bool heard) {
    uint8_t next = pending ? 2 : heard ? 1 : 0;
    if (next != saved && store.putUChar("linked", next)) saved = next;
  }
};
