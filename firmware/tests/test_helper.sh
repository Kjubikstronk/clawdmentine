#!/usr/bin/env bash
# Tests both helpers with a stand-in curl. The Windows one runs under PowerShell
# 7, and the Mac one under sh and Node (a real Mac uses osascript instead).
# Usage: PWSH=/path/to/pwsh firmware/tests/test_helper.sh
set -eu
here=$(cd "$(dirname "$0")/../.." && pwd); t=$(mktemp -d); mkdir "$t/bin" "$t/cfg"
# It answers like a Clawdmentine whose ID is AB12, unless the "off" file
# exists. With an "old" file it is a curl that can't fill in variables.
printf '#!/bin/sh\nif [ -e "%s/off" ]; then exit 7; fi\ncase "$*" in *--variable*) if [ -e "%s/old" ]; then exit 2; fi;; esac\ncase "$*" in */clawdmentine/id|*/clawdmentine/id\\?try=*) echo AB12;; esac\n' "$t" "$t" > "$t/bin/curl.exe"; cp "$t/bin/curl.exe" "$t/bin/curl"; chmod +x "$t/bin/"*
export PATH="$t/bin:$PATH" CLAUDE_CONFIG_DIR="$t/cfg"
win() { "${PWSH:-pwsh}" -NoProfile -File "$here/helper/link-windows.ps1" "$@"; }
mac() { a=(); for x in "$@"; do case $x in -Address) ;; -Remove) a+=(--remove);; *) a+=("$x");; esac; done
        sh "$here/helper/link-mac.sh" "${a[@]}" || true; }
for run in win mac; do
cat > "$t/cfg/settings.json" <<'J'
{"model":"opus","statusLine":{"type":"command","command":"my-line"},"permissions":{"allow":["Bash(ls)"],"deny":[]},"hooks":{"Stop":[{"hooks":[{"type":"command","command":"echo hi"},{"type":"command","command":"curl http://other/api/event?e=mine"}]}],"PreToolUse":[{"matcher":"Bash","hooks":[{"type":"command","command":"a.exe","args":["ü"]}]}]}}
J
cp "$t/cfg/settings.json" "$t/orig.json"
rm -f "$t"/cfg/*.before-*; for d in 20250101 20250202 20250303; do echo "$d" > "$t/cfg/settings.json.before-clawdmentine-$d-120000"; done
$run -Address http://192.168.1.50/; $run -Address 192.168.1.51
test "$(ls "$t"/cfg/*.before-* | wc -l)" = 2; test -e "$t/cfg/settings.json.before-clawdmentine-20250101-120000"
python3 - "$t" <<'P'
import json, sys
s = json.load(open(sys.argv[1] + "/cfg/settings.json", encoding="utf-8")); raw = json.dumps(s)
assert "1.50" not in raw and "1.51" in raw, "second run must replace the first"
assert s["model"] == "opus" and s["permissions"] == {"allow": ["Bash(ls)"], "deny": []}
assert len(s["hooks"]["Stop"]) == 2 and s["hooks"]["Stop"][0]["hooks"][0]["command"] == "echo hi"
assert len(s["hooks"]["PreToolUse"]) == 7
assert all("--noproxy" in h["args"] and "192.168.1.51" in h["args"] and "-o" in h["args"]
           for e in s["hooks"].values() for g in e for h in g["hooks"] if h["command"].startswith("curl") and "args" in h)
assert all(h["args"][-1].endswith("&id=AB12&s={{CLAUDE_CODE_SESSION_ID}}") and h["args"][-3:-1] == ["%CLAUDE_CODE_SESSION_ID", "--expand-url"] for e in s["hooks"].values() for g in e for h in g["hooks"] if h["command"].startswith("curl") and "args" in h)
assert "http://other/api/event?e=mine" in raw and s["statusLine"]["command"] == "my-line"
assert all(isinstance(g["hooks"], list) and isinstance(h.get("args", []), list)
           for e in s["hooks"].values() for g in e for h in g["hooks"])
P
mod=$t/cfg/skills/clawdmentine
grep -q "'http://192.168.1.51/clawdmentine/usage?id=AB12'" "$mod/hooks/register.js"
rm -rf "$t/$run"; cp -r "$mod" "$t/$run"
if command -v claude >/dev/null; then claude plugin validate "$mod" | grep -q 'Validation passed'; fi
touch "$t/old"; $run -Address 192.168.1.51; rm "$t/old"
grep -q '&id=AB12&s=0"' "$t/cfg/settings.json" || grep -q 'id=AB12\\u0026s=0"' "$t/cfg/settings.json"
if grep -q SESSION_ID "$t/cfg/settings.json"; then exit 1; fi
$run -Remove; test ! -e "$mod"
python3 -c "import json,sys; a,b=[json.load(open(p,encoding='utf-8')) for p in sys.argv[1:]]; assert a==b,(a,b)" "$t/orig.json" "$t/cfg/settings.json"
cp "$t/cfg/settings.json" "$t/before.json"; touch "$t/off"; $run -Address 1.2.3.4; rm "$t/off"
cmp "$t/before.json" "$t/cfg/settings.json"; test ! -e "$mod"   # a device that is off changes nothing
echo '[]' > "$t/cfg/settings.json"; $run -Address 1.2.3.4; grep -qx '\[\]' "$t/cfg/settings.json"
echo '{broken' > "$t/cfg/settings.json"; $run -Address 1.2.3.4; grep -q '{broken' "$t/cfg/settings.json"
rm "$t/cfg/settings.json"; $run -Address 1.2.3.4; python3 -m json.tool "$t/cfg/settings.json" >/dev/null
$run -Remove; test ! -e "$mod"
rm "$t/cfg/settings.json"; $run -Address 1.2.3.4; rm "$t/cfg/settings.json"; $run -Remove; test ! -e "$mod"
mkdir -p "$mod"; echo mine > "$mod/SKILL.md"
$run -Address 1.2.3.4; $run -Remove; grep -q mine "$mod/SKILL.md"; test ! -e "$t/cfg/settings.json"; rm -r "$mod"
# A try that broke off can be repaired, and unlinking leaves other people's files alone.
echo '{"model":"opus"}' > "$t/cfg/settings.json"; $run -Address 1.2.3.4; : > "$mod/hooks/register.js"; $run -Address 1.2.3.4
grep -q "id=AB12'" "$mod/hooks/register.js"
echo note > "$mod/notes.txt"; $run -Remove; grep -q note "$mod/notes.txt"; test ! -e "$mod/hooks"; test ! -e "$mod/.claude-plugin"
$run -Address 1.2.3.4; grep -q note "$mod/notes.txt"; test -s "$mod/hooks/register.js"; $run -Remove; rm -r "$mod"
# The settings may be a link to another place, and nothing half-written stays behind.
mkdir -p "$t/away"; echo '{"model":"opus"}' > "$t/away/s.json"; rm "$t/cfg/settings.json"; ln -s "$t/away/s.json" "$t/cfg/settings.json"
$run -Address 1.2.3.4; test -L "$t/cfg/settings.json"; grep -q clawdmentine/event "$t/away/s.json"; $run -Remove; rm "$t/cfg/settings.json"
if ls -A "$t/cfg" "$t/away" "$t/cfg/skills" | grep 'clawdmentine-[0-9]*$'; then exit 1; fi
echo "== $run ok"; done
# Settings that can't be read, and a disk that is full, must change nothing (only the Mac script can be tested like this).
real=$(command -v cat); echo '{"model":"opus"}' > "$t/cfg/settings.json"; cp "$t/cfg/settings.json" "$t/before.json"
printf '#!/bin/sh\ncase "$*" in *settings.json) exit 1;; esac\nexec %s "$@"\n' "$real" > "$t/bin/cat"; chmod +x "$t/bin/cat"
mac -Address 1.2.3.4 | grep -q 'could not read'; rm "$t/bin/cat"; hash -r; cmp "$t/before.json" "$t/cfg/settings.json"; test ! -e "$mod"
printf '#!/bin/sh\ncase "$*" in *DEVICE*) echo half; exit 1;; esac\nexec /usr/bin/env -i PATH=/usr/bin:/bin sed "$@"\n' > "$t/bin/sed"; chmod +x "$t/bin/sed"
mac -Address 1.2.3.4 | grep -q 'disk full'; rm "$t/bin/sed"; hash -r; cmp "$t/before.json" "$t/cfg/settings.json"; test ! -e "$mod"
if ls -A "$t/cfg" | grep 'clawdmentine-[0-9]*$'; then exit 1; fi
diff -r "$t/win" "$t/mac"   # both write the same plugin
echo "All helper tests passed"
