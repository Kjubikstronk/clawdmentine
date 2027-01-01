#include "net.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <nvs_flash.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <time.h>
#include "config.h"
#include "gfx.h"
#include "heat.h"
#include "link_script.h"
#include "link_state.h"
#include "chats.h"
#include "mailbox.h"
#include "update_ask.h"
#include "update_check.h"
#include "web_page.h"
#include "wifi_save.h"

// Tells the board package that updateLoop() decides whether a new version is good.
extern "C" bool verifyRollbackLater() { return true; }

namespace net {
NetInfo info;
uint8_t rotation = 0, brightness = 255;
int8_t tilt = 0, right = 0, down = 0;
bool fast = false;
bool displayDirty = false;
static bool nightOn = false;                  // quiet hours, in minutes after midnight
static int nightFrom = 23 * 60, nightTo = 7 * 60;
void (*redraw)() = nullptr;

static State* state;
// Browsers like to open a spare connection and send nothing on it. The stock
// server would wait 5 seconds for it and miss events from Claude Code, so new
// connections wait here until they have something to say.
class PatientServer : public WebServer {
 public:
  using WebServer::WebServer;

 protected:
  NetworkClient& acceptClient() override {
    for (auto& w : waiting) {
      if (w.client) continue;
      w.client = _server.accept();
      if (!w.client) break;
      w.since = millis();
    }
    _currentClient = NetworkClient();
    for (auto& w : waiting) {
      if (!w.client) continue;
      if (w.client.available()) {
        _currentClient = w.client;
        w.client = NetworkClient();
        break;
      }
      if (!w.client.connected() || millis() - w.since > 5000) {
        w.client.stop();
        w.client = NetworkClient();
      }
    }
    return _currentClient;
  }

 private:
  struct { NetworkClient client; uint32_t since; } waiting[4];
};
static PatientServer server(80);
static DNSServer dns;
static Preferences prefs;
static String ssid, pass, tz, linkIp;
static bool tzChosen = false;
static bool oldLink = false;  // the computer was linked before chats were told apart
static LinkState pc;
static uint8_t savedScreen = 0;
static uint32_t lastRequest = 0;
static uint32_t lastTry = 0, restartAt = 0, hotspotAt = 0;
static bool wasUp = false;
// The setup code opens after this long without WiFi. A network that worked before is
// more likely off for a while than wrong, so it gets more time.
static const uint32_t GIVE_UP_NEW = 25000, GIVE_UP_START = 180000, GIVE_UP_LATER = 600000;
static uint32_t downSince = 0, giveUp = GIVE_UP_NEW;
static char tag[5];        // last four MAC digits, so two devices never share a name
static char pairId[5];     // what the computer's messages are addressed to. The same, until he is given away
static char hostName[24];

// Many Super Mini boards have a poorly matched antenna and fail to connect at
// full power. 8.5 dBm is the widely used fix. It has to be set after the radio
// has started.
static void calmRadio() { WiFi.setTxPower(WIFI_POWER_8_5dBm); }
static void joinWifi() {
  WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);  // no password means an open network
  calmRadio();
}

// Another website open in your browser could try to post to Clawdmentine. Browsers
// don't let it add this header, so changes that matter require it.
// The Host check stops a trick where a website points its own name at this
// device's address.
static const char* distrust() {  // nullptr means trusted
  String host = server.hostHeader();
  int colon = host.indexOf(':');
  if (colon >= 0) host.remove(colon);
  if (!info.setup && host != info.ip && !host.equalsIgnoreCase(info.host)) {
    return "Open this page by the address on Clawdmentine's screen";
  }
  return server.header("X-Clawdmentine") == "1" ? nullptr : "missing X-Clawdmentine header";
}
static bool trusted() {
  const char* why = distrust();
  if (why) server.send(403, "text/plain", why);
  return !why;
}

// ---- Weather, from open-meteo.com ----
// Fetching can take seconds, so a small task of its own does it and the face
// keeps moving. It only touches these, and loop() picks the result up.
static String city, latitude, longitude;
static bool fahrenheit = false;
static struct { char url[420]; Weather result; Forecast forecast; volatile bool running, ready, ok; } job;
static const char WEATHER_HOST[] = "api.open-meteo.com";
static uint32_t weatherDue = 0, weatherAt = 0;

static Sky skyFor(int code) {  // WMO weather codes
  if (code <= 1) return SKY_CLEAR;
  if (code == 2) return SKY_PARTLY;
  if (code == 3) return SKY_CLOUDY;
  if (code == 45 || code == 48) return SKY_FOG;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return SKY_SNOW;
  if (code >= 95) return SKY_STORM;
  return SKY_RAIN;
}

// One task does all asking, for the weather and the mailbox.
// Its memory is set aside when the program is built. While WiFi runs, there may
// not be a big enough free piece left to start a task.
static TaskHandle_t netWorker = nullptr;
static bool worker();
enum : uint32_t { ASK_WEATHER = 1, ASK_MAIL = 2 };
// What the last try came to, for /api/state: words, and the HTTP code if there was one.
static const char* volatile weatherNote = "off";
static volatile int weatherCode = 0;

// ---- Cloud work, from the user's own mailbox (see mailbox.h) ----
static Mailbox mailbox;
static Chats chats;
static uint32_t mailRound = 0;  // goes up with every change of mailbox, so a late answer is dropped
static const uint32_t MAIL_EVERY = 4000, MAIL_SLOWEST = 120000;
static struct { char host[80], key[80]; char what[12]; uint32_t n, round; volatile bool running, ready, ok; } mail;
static uint32_t mailDue = 0, mailWait = MAIL_EVERY, mailHeard = 0;
static const char* volatile mailNote = "off";
static volatile int mailCode = 0;

// Takes no more than it has room for, also when the server doesn't say how much it sends.
struct Body : Stream {
  char* const text;
  const size_t room;
  size_t used = 0;
  Body(char* to, size_t size) : text(to), room(size - 1) { text[0] = 0; }
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t* b, size_t n) override {
    if (n > room - used) return 0;  // refusing ends the transfer
    memcpy(text + used, b, n);
    used += n;
    text[used] = 0;
    return n;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
};

static bool fetchMail() {
  // Kept open between questions, which is quicker and spares memory.
  static NetworkClient client;
  static HTTPClient http;
  static char openHost[80] = "";
  if (strcmp(openHost, mail.host)) {
    http.end();
    client.stop();
    strlcpy(openHost, mail.host, sizeof openHost);
  }
  http.setReuse(true);
  http.setConnectTimeout(3000);
  http.setTimeout(3000);
  http.setAcceptEncoding("identity");
  mailCode = 0;
  if (!http.begin(client, mail.host, 80, "/now")) {
    mailNote = "bad address";
    return false;
  }
  http.addHeader("Authorization", mail.key);
  mailCode = http.GET();
  bool ok = false;
  if (mailCode != 200) {
    mailNote = mailCode < 0 ? "no connection" : mailCode == 401 ? "wrong key" : "refused";
  } else if (http.getSize() > 200) {
    mailNote = "not a mailbox";
  } else {
    char text[201];
    Body body(text, sizeof text);
    int got = http.writeToStream(&body);
    JsonDocument d;
    const char* what = got <= 0 || deserializeJson(d, (const char*)text) ? nullptr : d["state"].as<const char*>();
    ok = what && strlen(what) < sizeof mail.what;
    mailNote = ok ? "ok" : "not a mailbox";
    if (ok) strcpy(mail.what, what), mail.n = d["n"] | 0;
  }
  http.end();  // leaves a healthy connection open
  if (!ok) client.stop();
  return ok;
}

static void forgetMail() {
  mailNote = mailbox.on() ? "waiting" : "off";
  mailCode = 0;
  mailDue = millis();
  mailWait = MAIL_EVERY;
}

static void mailLoop(uint32_t now) {
  if (mail.ready) {
    mail.ready = false;
    mail.running = false;
    if (!mailbox.on() || mail.round != mailRound) {  // changed while the answer was on its way
      forgetMail();
    } else {
      if (mail.ok) mailbox.heard(mail.what, mail.n, now), mailHeard = now;
      // Ask less and less often while there is no good answer.
      mailWait = mail.ok ? MAIL_EVERY : min(mailWait * 2, MAIL_SLOWEST);
      mailDue = now + mailWait;
    }
  }
  if (!mailbox.on()) return;
  if (now - mailHeard > 180000) mailbox.lost(now), mailHeard = now;
  mailbox.loop(now);
  if (!info.connected || mail.running || (int32_t)(now - mailDue) < 0 || !worker()) return;
  strlcpy(mail.host, mailbox.host, sizeof mail.host);
  snprintf(mail.key, sizeof mail.key, "Bearer %s", mailbox.key);
  mail.round = mailRound;
  mail.running = true;
  xTaskNotify(netWorker, ASK_MAIL, eSetBits);
}

static bool fetchWeather() {
  weatherCode = 0;
  weatherNote = "looking up the address";
  IPAddress ip;
  if (WiFi.hostByName(WEATHER_HOST, ip) != 1) {
    weatherNote = "address lookup failed";
    return false;
  }
  weatherNote = "asking";
  NetworkClient client;
  HTTPClient http;
  http.setConnectTimeout(6000);
  http.setTimeout(6000);
  http.setAcceptEncoding("identity");
  if (!http.begin(client, job.url)) {
    weatherNote = "bad request";
    return false;
  }
  weatherCode = http.GET();  // below zero: an error of HTTPClient, such as -1 for no connection
  bool ok = false;
  if (weatherCode != 200) {
    weatherNote = weatherCode < 0 ? "no connection" : "refused";
  } else if (http.getSize() >= 4000) {
    weatherNote = "answer too long";
  } else {
    size_t size = http.getSize() < 0 ? 4000 : http.getSize() + 1;
    char* text = (char*)malloc(size);
    JsonDocument d;
    DeserializationError e = DeserializationError::NoMemory;
    if (text) {
      Body body(text, size);
      e = http.writeToStream(&body) <= 0 ? DeserializationError(DeserializationError::IncompleteInput) : deserializeJson(d, (const char*)text);
      free(text);
    }
    JsonVariantConst c = d["current"];
    if (e) {
      weatherNote = e.c_str();
    } else if (!c["temperature_2m"].is<float>() || !c["weather_code"].is<int>()) {
      weatherNote = "answer without weather";
    } else {
      Forecast f;
      f.at = c["time"] | (int64_t)0;
      f.temp = c["temperature_2m"];
      f.gust = c["wind_gusts_10m"] | 0.0f;
      f.code = c["weather_code"];
      f.day = (c["is_day"] | 1) != 0;
      // The next two hours in quarters, then the rest of the day in hours. Each value
      // is for the time before it.
      int64_t known = 0;
      for (int hours = 0; hours < 2; hours++) {
        JsonVariantConst p = d[hours ? "hourly" : "minutely_15"];
        int n = p["time"].size();
        for (int i = 0; i < n; i++) {
          int64_t to = p["time"][i] | (int64_t)0, from = to - (hours ? 3600 : 900);
          if (from < known) from = known;
          if (to <= from) continue;
          float wet = p["precipitation"][i] | 0.0f, snow = p["snowfall"][i] | 0.0f;
          f.stretch(from, to, wet >= (hours ? .3f : .1f) && snow <= 0);
          known = to;
        }
      }
      // Today's and tomorrow's. Where the sun doesn't go down there is none.
      for (JsonVariantConst v : d["daily"]["sunset"].as<JsonArrayConst>()) {
        int64_t at = v | (int64_t)0;
        if (at > f.at - 3600 && at < f.at + 86400) { f.sunset = at; break; }
      }
      job.forecast = f;
      job.result.temp = f.temp;
      job.result.cold = f.temp < 10;
      job.result.warm = f.temp >= 18;
      job.result.sky = skyFor(c["weather_code"]);
      job.result.night = (c["is_day"] | 1) == 0;
      weatherNote = "ok";
      ok = true;
    }
  }
  http.end();
  return ok;
}

static void netTask(void*) {
  for (;;) {
    uint32_t asked = 0;
    xTaskNotifyWait(0, UINT32_MAX, &asked, portMAX_DELAY);
    if (asked & ASK_WEATHER) {
      job.ok = fetchWeather();
      job.ready = true;
    }
    if (asked & ASK_MAIL) {
      mail.ok = fetchMail();
      mail.ready = true;
    }
  }
}
// Made for the first question, not at the start: the setup WiFi needs this memory. Nobody asks anything there.
static bool worker() {
  if (!netWorker) xTaskCreate(netTask, "asking", 5120, nullptr, 1, &netWorker);
  return netWorker;
}

static void forgetWeather() {
  screens::weather = Weather();
  screens::scout.forecast = Forecast();
  weatherAt = 0;
  weatherNote = latitude.length() ? "waiting" : "off";
  weatherDue = millis();
}

static void weatherLoop(uint32_t now) {
  if (job.ready) {
    job.ready = false;
    job.running = false;
    // The city may have changed while the answer was on its way.
    bool current = weatherDue != 0 && (int32_t)(weatherDue - now) > 0;
    if (job.ok && current) {
      screens::weather = job.result;
      if (fahrenheit) screens::weather.temp = job.result.temp * 1.8f + 32;
      screens::weather.fahrenheit = fahrenheit;
      Forecast& f = screens::scout.forecast;
      f = job.forecast;
      if (time(nullptr) > 1600000000) f.at = time(nullptr);  // else the clock isn't set yet, and the answer's own time is close
      f.fahrenheit = fahrenheit;
      f.south = latitude[0] == '-';
      weatherAt = now | 1;
      weatherDue = (now + 15 * 60000) | 1;
    }
  }
  // weatherAt can be a millisecond ahead of now, so compare with a sign.
  if (weatherAt && (int32_t)(now - weatherAt) > 3 * 3600000) screens::weather = Weather(), weatherAt = 0;  // too old
  if (!info.connected || !latitude.length() || job.running || (int32_t)(now - weatherDue) < 0 || !worker()) return;
  weatherDue = (now + 2 * 60000) | 1;  // the next try, if this one fails
  snprintf(job.url, sizeof job.url,
           "http://%s/v1/forecast?latitude=%s&longitude=%s&timeformat=unixtime"
           "&current=temperature_2m,weather_code,is_day,wind_gusts_10m&minutely_15=precipitation,snowfall"
           "&hourly=precipitation,snowfall&forecast_minutely_15=9&forecast_hours=16"
           "&daily=sunset&timezone=auto&forecast_days=2",
           WEATHER_HOST, latitude.c_str(), longitude.c_str());
  job.running = true;
  xTaskNotify(netWorker, ASK_WEATHER, eSetBits);
}

// ---- Updates over WiFi ----
static UpdateAsk asking;
static uint32_t sorryUntil = 0;  // "Update failed" is on the display
static UpdateCheck* check = nullptr;
static const char* updateError = nullptr;
static volatile char canUpdate[] = UPDATE_MARK;

static void updateEnds(bool failed = false) {
  asking.end();
  delete check;
  check = nullptr;
  if (failed) screens::notice("Update failed", "I'm still the old me");
  else screens::notice(nullptr, nullptr);
  sorryUntil = failed ? (millis() + 7000) | 1 : 0;
}

bool cancelUpdate() {
  if (asking.state != UpdateAsk::ASKED && asking.state != UpdateAsk::ALLOWED) return false;
  updateEnds();
  return true;
}

static uint32_t asker() { return (uint32_t)server.client().remoteIP(); }

static void handleUpdateAsk() {
  if (!trusted()) return;
  if (!asking.ask(asker(), esp_random(), millis())) {
    server.send(409, "text/plain", asking.locked(millis()) ? "Too many wrong codes. Try again in 10 minutes"
                                                           : "Another update is waiting. Try again in 2 minutes");
    return;
  }
  static char a[16];
  snprintf(a, sizeof a, "Code %d", asking.code);
  sorryUntil = 0;
  screens::notice(a, "Type it on my page");
  server.send(200, "text/plain", canUpdate[0] ? "ok" : "");  // the code itself is only on the display
}

static void handleUpdateCode() {
  if (!trusted()) return;
  if (asking.enter(asker(), server.arg("code").toInt(), millis())) {
    screens::notice("Thank you!", "The update starts now");
    server.send(200, "text/plain", "ok");
  } else if (asking.state == UpdateAsk::ASKED) {
    server.send(403, "text/plain", "That is not the code. Please look again");
  } else if (asking.state != UpdateAsk::NO) {  // another tab was quicker
    server.send(409, "text/plain", "An update is already starting");
  } else {
    screens::notice(nullptr, nullptr);
    server.send(410, "text/plain", asking.locked(millis()) ? "Too many wrong codes. Try again in 10 minutes" : "That took too long. Click Update again");
  }
}

static void updateProgress(size_t done, size_t total) {
  static int shown;
  static char text[24];
  int pct = total ? (int)(done * 100ull / total) : 0;
  if (!done) shown = -1;
  if (pct < shown + 4 && shown >= 0) return;
  shown = pct;
  snprintf(text, sizeof text, "%d%%, keep me plugged in", pct);
  screens::notice("Updating", text);
  if (redraw) redraw();
}

// Gets the file in small pieces.
static void handleUpdateData() {
  HTTPRaw& raw = server.raw();
  if (raw.status == RAW_START) {
    updateError = distrust();
    if (!updateError && !asking.start(asker(), server.header("X-Clawdmentine-Code").toInt()))
      updateError = "Type the code from Clawdmentine's screen first";
    if (updateError) {
      server.client().stop();  // no need to listen to the rest
      return;
    }
    delete check;
    check = new UpdateCheck;
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) updateError = "There is no room for updates. Install once with the cable";
    updateProgress(0, server.clientContentLength());
  } else if (asking.state != UpdateAsk::RUNNING) {
    return;
  } else if (raw.status == RAW_WRITE) {
    if (updateError) return;
    bool ok = check->feed(raw.buf, raw.currentSize, [](const uint8_t* p, size_t n) {
      return Update.write(const_cast<uint8_t*>(p), n) == n;
    });
    if (!ok) updateError = check->wrong ? "That is not a Clawdmentine file" : "Could not save the update";
    updateProgress(raw.totalSize, server.clientContentLength());
  } else if (raw.status == RAW_ABORTED) {
    Update.abort();
    updateEnds(true);
  }
}

// Runs once the whole file is here.
static void handleUpdateDone() {
  if (asking.state != UpdateAsk::RUNNING) {
    server.send(403, "text/plain", updateError ? updateError : "Type the code from Clawdmentine's screen first");
    return;
  }
  if (!updateError && !check->complete()) updateError = "That is not a Clawdmentine file that can update itself";
  if (!updateError) updateError = finishUpdate(prefs, info.connected, [] { return Update.end(true); });
  if (updateError) {
    Update.abort();
    updateEnds(true);
    server.send(400, "text/plain", updateError);
    return;
  }
  screens::notice("All new!", "Starting again");
  if (redraw) redraw();
  server.send(200, "text/plain", "ok");
  restartAt = (millis() + 1200) | 1;
}

// A new version has to prove itself: if it crashes or restarts before this, the
// board goes back to the version before. It also goes back if the old version was
// online and the new one is not after four minutes, because then only the cable
// would be left.
static bool onTrial() {
  esp_ota_img_states_t s;
  return esp_ota_get_state_partition(esp_ota_get_running_partition(), &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY;
}
static void updateLoop(uint32_t now) {
  static bool proven = false;
  static const bool trial = onTrial();
  static const bool wasOnline = trial && prefs.getBool("upwifi", false);
  if (!proven && now > (info.connected ? 20000 : wasOnline ? 240000 : 90000)) {
    proven = true;
    if (prefs.isKey("upwifi")) prefs.remove("upwifi");
    if (wasOnline && !info.connected) esp_ota_mark_app_invalid_rollback_and_reboot();  // returns only if it can't
    esp_ota_mark_app_valid_cancel_rollback();
  }
  if (asking.late(now)) updateEnds();
  if (sorryUntil && (int32_t)(now - sorryUntil) > 0) {
    sorryUntil = 0;
    screens::notice(nullptr, nullptr);
  }
}

static void sendJson(JsonDocument& d) {
  String s;
  serializeJson(d, s);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", s);
}

static Heat heat;
static bool napping = false;  // the radio
static uint32_t warmTry = 0;  // shows the message for a moment, to try it
bool hot() { return heat.hot; }
static uint32_t frames = 0, frameSum = 0, frameWorst = 0;
void frameTook(uint32_t ms) {
  frames++;
  frameSum += ms;
  if (ms > frameWorst) frameWorst = ms;
}

static void handleState() {
  JsonDocument d;
  time_t t = time(nullptr);
  bool clock = t > 1600000000;
  d["status"] = statusName(state->status);
  if (state->waiting) d["waiting"] = state->waiting;
  if (state->silent) d["silent"] = (millis() - state->heard) / 60000;
  d["mood"] = moodName(face::mood());
  d["screen"] = (int)screens::current;
  float five = state->fiveHour.now(t), week = state->week.now(t);
  if (five >= 0) d["five"] = five;
  if (week >= 0) d["week"] = week;
  if (state->context >= 0) d["context"] = state->context;
  if (clock && state->fiveHour.resetsAt > t) d["fiveReset"] = state->fiveHour.resetsAt;
  if (clock && state->week.resetsAt > t) d["weekReset"] = state->week.resetsAt;
  d["setup"] = info.setup;
  d["ssid"] = ssid;
  d["ip"] = info.ip;
  d["host"] = info.host;
  d["failed"] = info.failed;
  d["moved"] = info.moved;
  d["linked"] = state->linked;
  d["newLink"] = pc.pending && !info.moved;
  d["oldLink"] = oldLink;
  d["tzChosen"] = tzChosen;
  d["rotation"] = rotation;
  d["brightness"] = brightness;
  d["tilt"] = tilt / 2.0f;
  d["right"] = right;
  d["down"] = down;
  d["fast"] = fast;
  d["night"] = nightOn;
  char hm[6];
  snprintf(hm, sizeof hm, "%02d:%02d", nightFrom / 60 % 24, nightFrom % 60);
  d["nightFrom"] = String(hm);
  snprintf(hm, sizeof hm, "%02d:%02d", nightTo / 60 % 24, nightTo % 60);
  d["nightTo"] = String(hm);
  d["quiet"] = screens::quiet;
  d["tz"] = tz;
  d["heap"] = ESP.getFreeHeap();
  d["heapBlock"] = ESP.getMaxAllocHeap();
  d["uptime"] = millis() / 1000;
  if (!isnan(heat.now)) d["chip"] = roundf(heat.now), d["hot"] = heat.hot;  // the chip, in Celsius. The case is cooler.
  if (frames) d["frameAvg"] = frameSum / frames, d["frameWorst"] = frameWorst;  // milliseconds, since the last look
  frames = frameSum = frameWorst = 0;
  d["lastTrip"] = screens::scout.memory.lastTrip;
  d["version"] = VERSION;
  d["update"] = (int)asking.state;
  d["city"] = city;
  d["fahrenheit"] = fahrenheit;
  d["weather"] = (const char*)weatherNote;
  d["weatherCode"] = weatherCode;
  d["weatherStack"] = netWorker ? uxTaskGetStackHighWaterMark(netWorker) : 0;  // bytes never used
  if (weatherAt) d["temp"] = screens::weather.temp;
  // The key is never sent back.
  d["mailbox"] = mailbox.host;
  d["mail"] = (const char*)mailNote;
  d["mailCode"] = mailCode;
  sendJson(d);
}

// The computer's messages name the device they are meant for. An address can move
// to another device, and that one must not react.
static bool forMe() {
  if (server.arg("id") != pairId) {
    server.send(409, "text/plain", "meant for another Clawdmentine");
    return false;
  }
  if (linkIp != info.ip && info.connected) {  // so the computer knows this address
    linkIp = info.ip;
    prefs.putString("linkip", linkIp);
  }
  info.moved = false;
  return true;
}

static void handleId() { server.send(200, "text/plain", pairId); }

// The link script calls this once the computer's settings are saved.
static void handleLinked() {
  if (!forMe()) return;
  pc.pending = true;
  pc.save(prefs, state->linked);
  screens::tryMood(M_LOVE, millis());
  server.send(200, "text/plain", "");
}

// GET /clawdmentine/event?e=NAME&id=TAG, with the names from State::event()
static void handleEvent() {
  if (!forMe()) return;
  bool ok = chats.event(*state, server.arg("e").c_str(), Chats::idFrom(server.arg("s").c_str()), millis());
  if (ok) {
    pc.pending = false;
    oldLink = !server.hasArg("s");
    pc.save(prefs, state->linked);
  }
  server.send(ok ? 200 : 400, "text/plain", ok ? "" : "unknown event");
}

// The Claude Code plugin posts the usage limits here:
// {"five_hour": {"used": 37, "resets": 1798573118}, "seven_day": {...}, "context": 62}
static void handleUsage() {
  if (!forMe()) return;
  JsonDocument d;
  if (deserializeJson(d, server.arg("plain"))) {
    server.send(400, "text/plain", "Clawdmentine could not read that");
    return;
  }
  auto take = [](JsonVariantConst v, Limit& l) {
    if (!v["used"].is<float>()) return;  // absent before the first reply, so keep what we have
    l.pct = constrain(v["used"].as<float>(), 0.0f, 100.0f);
    l.resetsAt = v["resets"] | (int64_t)0;
  };
  state->usageAt = millis();
  take(d["five_hour"], state->fiveHour);
  take(d["seven_day"], state->week);
  if (d["context"].is<float>()) state->context = constrain(d["context"].as<float>(), 0.0f, 100.0f);
  server.send(200, "text/plain", "");
}

static void handleMood() {
  if (server.arg("m") == "entrance") {
    screens::playStartup(millis());
    server.send(200, "text/plain", "ok");
    return;
  }
  if (server.arg("m") == "party") {
    screens::playParty(millis());
    server.send(200, "text/plain", "ok");
    return;
  }
  if (server.arg("m") == "warm") {
    warmTry = (millis() + 8000) | 1;
    server.send(200, "text/plain", "ok");
    return;
  }
  if (server.arg("m") == "fireworks") {
    screens::show(SC_FACE, millis());
    screens::playNewYear(millis());
    server.send(200, "text/plain", "ok");
    return;
  }
  if (Scene s = sceneFromName(server.arg("m").c_str())) {  // the Little Scout, see scout.cpp for the names
    screens::playScene(s, millis());
    server.send(200, "text/plain", "ok");
    return;
  }
  if (Night n = nightFromName(server.arg("m").c_str())) {  // see nights.cpp for the names
    screens::playNight(n, millis(), !nights::startsAwake(n));
    server.send(200, "text/plain", "ok");
    return;
  }
  if (Secret s = secretFromName(server.arg("m").c_str())) {  // see secret_plan.cpp for the names
    screens::playSecret(s, millis());
    server.send(200, "text/plain", "ok");
    return;
  }
  int m = moodFromName(server.arg("m").c_str());
  if (m < 0) { server.send(400, "text/plain", "unknown mood"); return; }
  screens::tryMood((Mood)m, millis());
  server.send(200, "text/plain", "ok");
}

static void handleScreen() {
  int s = server.arg("s").toInt();
  if (s < 0 || s >= SC_COUNT) { server.send(400, "text/plain", "unknown screen"); return; }
  screens::show((Screen)s, millis());
  server.send(200, "text/plain", "ok");
}

static void handleSay() {
  if (!trusted()) return;
  String t = server.arg("t");
  t.trim();
  if (!t.length()) { server.send(400, "text/plain", "Type something first"); return; }
  screens::say(t.c_str(), millis());
  server.send(200, "text/plain", "ok");
}

static void applyTz() {
  setenv("TZ", tz.c_str(), 1);
  tzset();
}

static time_t checkedAt = 0;
void updateQuiet(time_t clock) {
  if (!nightOn || clock <= 1600000000) {
    screens::quiet = false;
    checkedAt = 0;
  } else if (checkedAt != clock) {
    struct tm here;
    localtime_r(&clock, &here);
    screens::quiet = screens::quietAt(here.tm_hour * 60 + here.tm_min, nightFrom, nightTo);
    checkedAt = clock;
  }
}

static void handleSettings() {
  if (!trusted()) return;
  checkedAt = 0;  // the zone or quiet window may change in this same second
  if (server.hasArg("rotation")) {
    rotation = server.arg("rotation").toInt() & 3;
    prefs.putUChar("rot", rotation);
    displayDirty = true;
  }
  if (server.hasArg("tilt")) {  // "live" while a slider moves: shown, but not saved
    bool save = !server.hasArg("live");
    int8_t t = constrain(lroundf(server.arg("tilt").toFloat() * 2), -20, 20);
    int8_t r = constrain(server.arg("right").toInt(), -8, 8), d = constrain(server.arg("down").toInt(), -8, 8);
    tilt = t; right = r; down = d;
    if (save) {
      prefs.putChar("tilt", tilt);
      prefs.putChar("right", right);
      prefs.putChar("down", down);
    }
    screens::guide(millis());
  }
  if (server.hasArg("brightness")) {
    brightness = constrain(server.arg("brightness").toInt(), 5, 255);
    prefs.putUChar("bright", brightness);
    displayDirty = true;
  }
  if (server.hasArg("fast")) {
    fast = server.arg("fast") == "1";
    prefs.putBool("fast", fast);
    displayDirty = true;
  }
  if (server.hasArg("night")) {
    nightOn = server.arg("night") == "1";
    prefs.putBool("night", nightOn);
  }
  for (bool from : {true, false}) {
    String v = server.arg(from ? "nightFrom" : "nightTo");
    int h = v.substring(0, 2).toInt(), m = v.substring(3).toInt();
    if (v.length() < 5 || v[2] != ':' || h < 0 || h > 23 || m < 0 || m > 59) continue;  // "23:00"
    (from ? nightFrom : nightTo) = h * 60 + m;
    prefs.putShort(from ? "nfrom" : "nto", h * 60 + m);
  }
  if (server.hasArg("tz") && server.arg("tz").length() && server.arg("tz").length() < 45) {
    tz = server.arg("tz");
    prefs.putString("tz", tz);
    tzChosen = true;
    applyTz();
  }
  if (server.hasArg("city")) {  // empty switches the weather off
    String name = server.arg("city");
    float la = server.arg("lat").toFloat(), lo = server.arg("lon").toFloat();
    bool on = name.length() && name.length() < 80 && fabsf(la) <= 90 && fabsf(lo) <= 180;
    city = on ? name : "";
    // One decimal is about 10 km: enough for the weather, and not an exact place.
    latitude = on ? String(la, 1) : "";
    longitude = on ? String(lo, 1) : "";
    prefs.putString("city", city);
    prefs.putString("lat", latitude);
    prefs.putString("lon", longitude);
    forgetWeather();
  }
  if (server.hasArg("fahrenheit")) {
    fahrenheit = server.arg("fahrenheit") == "1";
    prefs.putBool("fahr", fahrenheit);
    forgetWeather();
  }
  if (server.hasArg("mailbox")) {  // empty switches it off
    String line = server.arg("mailbox");
    line.trim();
    if (!line.length()) {
      mailbox = Mailbox();
    } else if (!mailbox.set(line.c_str())) {
      server.send(400, "text/plain", Mailbox::why(line.c_str()));
      return;
    }
    prefs.putString("mailbox", mailbox.on() ? String(mailbox.host) + "#" + mailbox.key : String());
    mailRound++;
    mailHeard = millis();
    forgetMail();
  }
  server.send(200, "text/plain", "ok");
}

static void handleScan() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) WiFi.scanNetworks(true);
  JsonDocument d;
  d["busy"] = n < 0;
  JsonArray a = d["networks"].to<JsonArray>();
  for (int i = 0; i < n && i < 25; i++) {
    JsonObject o = a.add<JsonObject>();
    o["ssid"] = WiFi.SSID(i);
    o["rssi"] = WiFi.RSSI(i);
  }
  if (n >= 0) WiFi.scanDelete();
  sendJson(d);
}

static void handleWifi() {
  if (!trusted()) return;
  String s = server.arg("ssid"), p = server.arg("pass");
  if (!s.length() || s.length() > 32 || p.length() > 63 || (p.length() && p.length() < 8)) {
    server.send(400, "text/plain", "Check the name, and that the password has at least 8 characters.");
    return;
  }
  if (!saveWifi(prefs, s, p)) {
    server.send(500, "text/plain", "I could not save that. Unplug me, plug me in again and try once more.");
    return;
  }
  prefs.putBool("met", true);
  server.send(200, "text/plain", "ok");
  restartAt = (millis() + 1200) | 1;
}

// Pack as a gift: he forgets everything about his giver and starts like new for the next
// person. The wiping happens right after a restart, before anything uses the memory.
//
// The order to pack is not kept in the settings, because those get erased: if the plug were
// pulled halfway, he would forget that he isn't finished. It is kept in a part of the chip
// that nothing else uses, and removed only when everything is done and checked.
struct PackOrder {
  char magic[8];
  uint8_t rot, bright;
  int8_t tilt, right, down;  // his screen sits in the case the same way as before
  uint8_t spare[3];
  uint32_t check;
};
static const char PACK_MAGIC[8] = {'P', 'A', 'C', 'K', 'H', 'I', 'M', '1'};
static uint32_t packCheck(const PackOrder& o) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < offsetof(PackOrder, check); i++) h = (h ^ ((const uint8_t*)&o)[i]) * 16777619u;
  return h;
}
static const esp_partition_t* packPlace() {
  return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
}
static bool readOrder(PackOrder& o) {
  const esp_partition_t* p = packPlace();
  return p && esp_partition_read(p, 0, &o, sizeof o) == ESP_OK && !memcmp(o.magic, PACK_MAGIC, sizeof o.magic) && o.check == packCheck(o);
}
static bool writeOrder(PackOrder& o) {
  const esp_partition_t* p = packPlace();
  memcpy(o.magic, PACK_MAGIC, sizeof o.magic);
  o.check = packCheck(o);
  PackOrder back;
  return p && esp_partition_erase_range(p, 0, p->erase_size) == ESP_OK && esp_partition_write(p, 0, &o, sizeof o) == ESP_OK &&
         readOrder(back) && !memcmp(&back, &o, sizeof o);
}
// Erases a whole part of the chip and looks whether really nothing is left.
static bool wipe(const esp_partition_t* p) {
  if (!p || esp_partition_erase_range(p, 0, p->size) != ESP_OK) return false;
  uint32_t part[64];
  for (size_t at = 0; at < p->size; at += sizeof part) {
    if (esp_partition_read(p, at, part, sizeof part) != ESP_OK) return false;
    for (uint32_t v : part) if (v != 0xFFFFFFFF) return false;
  }
  return true;
}

bool packed = false;
static void handleGift() {
  if (!trusted()) return;
  if (asking.state != UpdateAsk::NO) {
    server.send(409, "text/plain", "An update is running. Try again in 2 minutes");
    return;
  }
  PackOrder o = {};
  o.rot = rotation; o.bright = brightness;
  o.tilt = tilt; o.right = right; o.down = down;
  if (!prepareGift(onTrial(), [] { return esp_ota_mark_app_valid_cancel_rollback() == ESP_OK; },
                   [&] { return writeOrder(o); })) {
    server.send(500, "text/plain", "That did not work, so nothing was deleted. Please try again");
    return;
  }
  server.send(200, "text/plain", "ok");
  restartAt = (millis() + 1200) | 1;
}
static void loadCentering() {
  tilt = constrain(prefs.getChar("tilt", 0), -20, 20);
  right = constrain(prefs.getChar("right", 0), -8, 8);
  down = constrain(prefs.getChar("down", 0), -8, 8);
}
// Erases the memory itself, because removed entries could still be read out of the chip.
static void pack(const PackOrder& o) {
  nvs_flash_deinit();
  bool ok = wipe(esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, nullptr));
  // After a crash the chip keeps a copy of what he had in mind, for developers.
  const esp_partition_t* crash = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, nullptr);
  if (crash) ok = wipe(crash) && ok;
  ok = nvs_flash_init() == ESP_OK && ok;
  ok = prefs.begin("clawdmentine", false) && ok;
  ok = prefs.putUChar("rot", rotation = o.rot & 3) && ok;
  ok = prefs.putUChar("bright", brightness = o.bright) && ok;
  ok = prefs.putChar("tilt", tilt = o.tilt) && ok;
  ok = prefs.putChar("right", right = o.right) && ok;
  ok = prefs.putChar("down", down = o.down) && ok;
  fast = false;  // not kept: the safe speed is right for every cable
  // A new ID, so that a computer of his giver that is still linked can't reach him any more.
  char id[5];
  snprintf(id, sizeof id, "%04X", (unsigned)(esp_random() & 0xFFFF));
  ok = prefs.putString("pair", id) == 4 && ok;
  const esp_partition_t* place = packPlace();
  ok = ok && place && esp_partition_erase_range(place, 0, place->erase_size) == ESP_OK;
  PackOrder left;
  if (readOrder(left)) ok = false;
  displayDirty = packed = true;
  if (ok) screens::notice("All packed!", "Pull the plug now");
  else screens::notice("Not packed", "Plug me in again to retry");
}

static void handleRoot() {
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html; charset=utf-8", WEB_PAGE);
}

// Lets a computer link itself with one line:
//   Windows:  irm http://ADDRESS/link.ps1 | iex
//   Mac:      curl -s http://ADDRESS/link.sh | sh
// Unlinking must not leave the address warning behind. If the script then fails,
// the computer's next message simply links it again.
static void unlinked() {
  linkIp = "";
  prefs.remove("linkip");
  info.moved = pc.pending = oldLink = false;
  chats.clear();
  state->linked = false;
  pc.save(prefs, false);
}
static void sendScript(const char* script, const String& call) {
  server.setContentLength(strlen(script) + call.length());
  server.send(200, "text/plain; charset=utf-8", "");
  server.sendContent_P(script);
  server.sendContent(call);
}
static void handleLinkWindows() {
  bool rm = server.hasArg("remove");
  if (rm) unlinked();
  sendScript(LINK_WINDOWS, String("Invoke-ClawdmentineLink '") + (rm ? "" : info.ip) + "' $" + (rm ? "true" : "false") + "\n");
}
static void handleLinkMac() {
  bool rm = server.hasArg("remove");
  if (rm) unlinked();
  sendScript(LINK_MAC, String("clawdmentine_link '") + (rm ? "" : info.ip) + "' " + (rm ? "1" : "0") + "\n");
}

static void startHotspot() {
  info.setup = true;
  info.joining = false;
  info.failed = ssid.length();
  lastRequest = millis();
  snprintf(info.ssid, sizeof info.ssid, "%s-%s", DEVICE_NAME, tag);
  // A random password per device, kept across restarts. Letters and digits
  // that look alike are left out.
  String p = prefs.getString("appass", "");
  if (p.length() != 8) {
    static const char ABC[] = "abcdefghjkmnpqrstuvwxyz23456789";
    p = "";
    for (int i = 0; i < 8; i++) p += ABC[esp_random() % (sizeof ABC - 1)];
    prefs.putString("appass", p);
  }
  strlcpy(info.pass, p.c_str(), sizeof info.pass);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setAutoReconnect(false);  // constant retries would keep knocking phones off the hotspot
  WiFi.disconnect(false);        // ends a half-finished attempt, which would block the search below
  info.stuck = !WiFi.softAP(info.ssid, info.pass);  // loop() tries again
  hotspotAt = millis();
  calmRadio();
  strlcpy(info.ip, WiFi.softAPIP().toString().c_str(), sizeof info.ip);
  dns.start(53, "*", WiFi.softAPIP());  // makes phones open the setup page by themselves
  WiFi.scanNetworks(true);
}

void forgetWifi() {
  prefs.remove("ssid");
  prefs.remove("pass");
  prefs.putBool("met", true);
  delay(200);
  ESP.restart();
}

void begin(State& st) {
  state = &st;
  PackOrder order;
  if (readOrder(order)) return pack(order);
  prefs.begin("clawdmentine", false);
  ssid = prefs.getString("ssid", "");
  pass = prefs.getString("pass", "");
  tz = prefs.getString("tz", DEFAULT_TZ);
  tzChosen = prefs.isKey("tz");
  linkIp = prefs.getString("linkip", "");
  st.linked = pc.load(prefs);
  savedScreen = prefs.getUChar("screen", 0) % SC_COUNT;
  screens::current = (Screen)savedScreen;
  info.first = !ssid.length() && !prefs.getBool("met", false);
  strlcpy(info.home, ssid.c_str(), sizeof info.home);
  city = prefs.getString("city", "");
  latitude = prefs.getString("lat", "");
  longitude = prefs.getString("lon", "");
  fahrenheit = prefs.getBool("fahr", false);
  if (latitude.length()) weatherNote = "waiting";
  ScoutMemory m;
  if (prefs.getBytes("scout", &m, sizeof m) == sizeof m && m.version == ScoutMemory::FORMAT) screens::scout.memory = m;
  if (mailbox.set(prefs.getString("mailbox", "").c_str())) mailNote = "waiting";
  rotation = prefs.getUChar("rot", 0) & 3;
  loadCentering();
  brightness = prefs.getUChar("bright", 255);
  fast = prefs.getBool("fast", false);
  nightOn = prefs.getBool("night", false);
  nightFrom = prefs.getShort("nfrom", nightFrom);
  nightTo = prefs.getShort("nto", nightTo);
  displayDirty = true;

  uint64_t mac = ESP.getEfuseMac();  // byte 0 is the first MAC byte
  snprintf(tag, sizeof tag, "%02X%02X", (unsigned)(mac >> 32 & 255), (unsigned)(mac >> 40 & 255));
  String pair = prefs.getString("pair", "");
  strlcpy(pairId, pair.length() == 4 ? pair.c_str() : tag, sizeof pairId);
  snprintf(hostName, sizeof hostName, "%s-%s", MDNS_NAME, tag);
  for (char* c = hostName; *c; c++) *c = tolower(*c);
  snprintf(info.host, sizeof info.host, "%s.local", hostName);
  WiFi.persistent(false);
  WiFi.setHostname(hostName);
  bool setUp = prefs.getBool("hotspot", false);  // he lost his WiFi and restarted for the setup, see loop()
  if (setUp) prefs.remove("hotspot");
  if (ssid.length() && !setUp) {
    info.joining = true;
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);  // answer hooks quickly
    joinWifi();
    lastTry = downSince = millis();
    if (prefs.getBool("joined", false)) giveUp = GIVE_UP_START;
  } else {
    startHotspot();
    lastTry = millis();
  }
  configTzTime(tz.c_str(), "pool.ntp.org", "time.cloudflare.com");

  static const char* HEADERS[] = {"X-Clawdmentine", "X-Clawdmentine-Code"};
  server.collectHeaders(HEADERS, 2);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/link.ps1", HTTP_GET, handleLinkWindows);
  server.on("/link.sh", HTTP_GET, handleLinkMac);
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/clawdmentine/id", HTTP_GET, handleId);
  server.on("/clawdmentine/linked", HTTP_GET, handleLinked);
  server.on("/clawdmentine/event", HTTP_GET, handleEvent);
  server.on("/clawdmentine/usage", HTTP_POST, handleUsage);
  server.on("/api/mood", HTTP_GET, handleMood);
  server.on("/api/screen", HTTP_GET, handleScreen);
  server.on("/api/say", HTTP_POST, handleSay);
  server.on("/api/settings", HTTP_POST, handleSettings);
  server.on("/api/update/ask", HTTP_POST, handleUpdateAsk);
  server.on("/api/update/code", HTTP_POST, handleUpdateCode);
  server.on("/api/update", HTTP_POST, handleUpdateDone, handleUpdateData);
  server.on("/api/gift", HTTP_POST, handleGift);
  server.on("/api/scan", HTTP_GET, handleScan);
  server.on("/api/wifi", HTTP_POST, handleWifi);
  server.addMiddleware([](WebServer&, Middleware::Callback next) {
    lastRequest = millis();
    return next();
  });
  server.onNotFound([] {
    if (info.setup) {
      server.sendHeader("Location", String("http://") + info.ip + "/");
      server.send(302, "text/plain", "");
    } else {
      server.send(404, "text/plain", "not found");
    }
  });
  server.begin();
}

void loop(uint32_t now) {
  if (packed) return;
  if (restartAt) {
    // Don't accept a second pack request that could erase the verified order.
    if ((int32_t)(now - restartAt) >= 0) ESP.restart();
    return;
  }
  if (info.setup) dns.processNextRequest();
  server.handleClient();
  if (restartAt) return;
  now = millis();
  updateLoop(now);
  weatherLoop(now);
  mailLoop(now);
  if (warmTry && (int32_t)(now - warmTry) >= 0) warmTry = 0;
  info.tooHot = heat.tooHot || warmTry;
  state->cloud = mailbox.on();
  chats.show(*state, mailbox.work, millis());
  static uint32_t slowTick = 0;
  if (now - slowTick > 1000) {
    slowTick = now;
    heat.feel(temperatureRead());
    // The radio only naps while Claude isn't working: the computer waits just one second for him, and
    // "Needs you!" must never get lost. It stays awake for the hotspot and for updates too.
    bool calm = state->status == ST_IDLE || state->status == ST_SLEEP || state->status == ST_DONE;
    bool nap = heat.hot && calm && !info.setup && asking.state == UpdateAsk::NO;
    if (nap != napping) WiFi.setSleep(napping = nap);
    // Keeps "I'm online" from coming back when millis() starts over after 49 days.
    if (now - info.connectedAt > 60000) info.connectedAt = now - 60000;
    if (info.setup) info.guest = WiFi.softAPgetStationNum() > 0;
    if (screens::scout.dirty) {
      screens::scout.dirty = false;
      prefs.putBytes("scout", &screens::scout.memory, sizeof(ScoutMemory));
    }
    // The big entrance plays once. If the plug is pulled in the first half minute, it plays again.
    if (info.first && screens::startupOver() && now > 30000) prefs.putBool("met", true), info.first = false;
    pc.save(prefs, state->linked);  // retry a failed write
    // Save the chosen screen once it has settled, to spare the flash.
    static uint8_t seen = 0;
    if (screens::current == seen && seen != savedScreen) prefs.putUChar("screen", savedScreen = seen);
    seen = screens::current;
  }

  bool up = WiFi.status() == WL_CONNECTED;
  if (up && !wasUp) {
    if (info.setup) {  // a saved network came back
      dns.stop();
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      WiFi.setSleep(napping = false);  // changing mode can switch power saving back on
      calmRadio();
      WiFi.setAutoReconnect(true);
      info.setup = false;
    }
    info.connected = true;
    info.joining = info.failed = false;
    bool sameAsBefore = giveUp == GIVE_UP_LATER && now - downSince < 300000 && WiFi.localIP().toString() == info.ip;
    // After a short break he doesn't need to introduce himself again.
    info.connectedAt = sameAsBefore ? now - 60000 : now;
    if (!prefs.getBool("joined", false)) prefs.putBool("joined", true);
    giveUp = GIVE_UP_LATER;
    info.lost = false;
    mailDue = now;
    mailWait = MAIL_EVERY;
    strlcpy(info.ip, WiFi.localIP().toString().c_str(), sizeof info.ip);
    info.moved = linkIp.length() && linkIp != info.ip;
    MDNS.end();
    if (MDNS.begin(hostName)) MDNS.addService("http", "tcp", 80);
    Serial.printf("Online: http://%s or http://%s.local\n", info.ip, hostName);
  } else if (!up && wasUp) {
    lastTry = downSince = now;
    info.connected = false;
  }
  wasUp = up;
  if (info.setup && info.stuck && now - hotspotAt > 5000) startHotspot();
  if (up || !ssid.length()) return;

  info.lost = !info.setup && !info.joining && now - downSince > 8000;
  if (!info.setup && now - downSince > giveUp) {
    Serial.println("Can't join the saved WiFi, opening the setup hotspot");
    // The hotspot needs a lot of memory. What he used while he was online is only free again after a restart.
    if (giveUp == GIVE_UP_LATER && prefs.putBool("hotspot", true)) {
      delay(200);
      ESP.restart();
    }
    startHotspot();
    lastTry = now;
  } else if (info.setup && now - lastTry > 60000 &&
             (WiFi.softAPgetStationNum() == 0 || now - lastRequest > 180000)) {
    lastTry = now;
    WiFi.disconnect(false);  // ends a half-finished attempt first
    joinWifi();
  } else if (!info.setup && now - lastTry > 30000) {
    lastTry = now;
    WiFi.disconnect(false);
    joinWifi();
  }
}
}  // namespace net
