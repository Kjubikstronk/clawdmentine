#include "../clawdmentine/wifi_save.h"
#include <cassert>
#include <map>
#include <string>

struct Flash {
  std::map<std::string, std::string> data;
  int writes;
  bool isKey(const char* k) { return data.count(k); }
  bool remove(const char* k) { return writes-- > 0 && data.erase(k); }
  size_t putString(const char* k, std::string v) {
    if (writes-- <= 0) return 0;
    data[k] = v;
    return v.size();
  }
  std::string getString(const char* k, const char* fallback) { return isKey(k) ? data[k] : fallback; }
};

int main() {
  for (bool fresh : {false, true}) for (std::string pass : {"", "second-test"}) {
    for (int cut = 0; cut <= 4; ++cut) {
      Flash f{{}, cut};
      if (!fresh) f.data = {{"ssid","first"}, {"pass","first-test"}, {"joined","1"}};
      bool ok = saveWifi(f, std::string("second"), pass);
      auto name = f.getString("ssid", "");
      assert(ok == (name == "second"));
      assert(name.empty() || (name == "first" && f.data["pass"] == "first-test") ||
             (ok && f.isKey("pass") && f.data["pass"] == pass && !f.isKey("joined")));
      if (cut == 4) assert(ok);
    }
  }
}
