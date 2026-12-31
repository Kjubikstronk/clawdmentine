#include "mailbox.h"
#include <ctype.h>
#include <string.h>

bool Mailbox::set(const char* pasted) {
  // No space belongs in it, so a space or line break in the middle came from copying too.
  char clean[160];
  size_t n = 0;
  for (; *pasted; pasted++) {
    if (isspace((unsigned char)*pasted)) continue;
    if (n == sizeof clean - 1) return false;
    clean[n++] = *pasted;
  }
  clean[n] = 0;
  const char* line = clean;
  // Whatever came along when copying: quotes of any kind, spaces, https:// and a slash.
  while (*line && !isalnum((unsigned char)*line)) line++;
  if (!strncasecmp(line, "https://", 8)) line += 8;
  else if (!strncasecmp(line, "http://", 7)) line += 7;
  const char* hash = strchr(line, '#');
  if (!hash) return false;
  size_t h = hash - line, k = strlen(hash + 1);
  while (h && line[h - 1] == '/') h--;
  while (k && !isalnum((unsigned char)hash[k]) && hash[k] != '-' && hash[k] != '_') k--;
  if (h < 4 || h >= sizeof host || k < 16 || k >= sizeof key) return false;
  bool dot = false;
  for (const char* c = line; c < line + h; c++) {
    if (!isalnum((unsigned char)*c) && *c != '-' && *c != '.') return false;
    dot |= *c == '.';
  }
  for (const char* c = hash + 1; c <= hash + k; c++) if (!isalnum((unsigned char)*c) && *c != '-' && *c != '_') return false;
  if (!dot) return false;
  *this = Mailbox();
  memcpy(host, line, h);
  memcpy(key, hash + 1, k);  // the rest of both is zero already
  return true;
}

const char* Mailbox::why(const char* line) {
  if (strstr(line, "CLAWDMENTINE_MAILBOX"))
    return "That's the first line, which is for Claude's cloud. I need the other one, under \"2. For Clawdmentine\"";
  if (!strchr(line, '#')) return "Something is missing. The line has a # in the middle. Please copy all of it";
  return "That doesn't look like the line from your mailbox page. Please copy it again, all of it and nothing else";
}

void Mailbox::rest(uint32_t now) {
  if (work.status != ST_DONE) work.put(ST_IDLE, ACT_OTHER, now);  // a "done" ends by itself
}

void Mailbox::lost(uint32_t now) {
  gone = true;
  rest(now);
}

void Mailbox::heard(const char* what, uint32_t n, uint32_t now) {
  if (strlen(what) >= sizeof want) return;
  bool same = !strcmp(what, want) && n == wantN;
  // After a restart, an old "done" or question is no news. Work still is.
  bool news = !same && !first, back = gone;
  first = gone = false;
  if (same && !back) return;
  strcpy(want, what);
  wantN = n;
  static const struct { const char* name; Status s; Activity a; } WORK[] = {
      {"thinking", ST_THINKING, ACT_OTHER}, {"tool", ST_WORKING, ACT_OTHER}, {"read", ST_WORKING, ACT_READ},
      {"edit", ST_WORKING, ACT_EDIT},       {"run", ST_WORKING, ACT_RUN},    {"search", ST_WORKING, ACT_SEARCH},
      {"tidying", ST_TIDY, ACT_OTHER}};
  for (auto& w : WORK) if (!strcmp(what, w.name)) return work.put(w.s, w.a, now);
  if (!strcmp(what, "needs-you") && (news || same)) work.put(ST_NEEDS, ACT_OTHER, now), work.since = now;
  else if ((!strcmp(what, "done") || !strcmp(what, "error")) && news) work.event(what, now);
  else rest(now);
}

// The mailbox itself forgets old states, so work stays as long as it says so.
void Mailbox::loop(uint32_t now) {
  if (work.status != ST_IDLE && work.status != ST_SLEEP && work.status != ST_DONE && work.status != ST_ERROR) work.lastEvent = now;
}
