#!/bin/sh
# Links Claude Code on a Mac (or Linux) to Clawdmentine, or unlinks it.
#
# The easy way is to copy the one-line command from Clawdmentine's own web page.
# By hand:  sh link-mac.sh 192.168.1.50      or:  sh link-mac.sh --remove
#
# It edits the Claude Code settings file in your home folder, and saves a backup
# next to it first. Your other settings and hooks are kept. It also adds a small
# Claude Code plugin, .claude/skills/clawdmentine, which sends the usage limits.
# That works in the Claude desktop app as well as in the terminal.

clawdmentine_link() {
  addr=$1; remove=$2; id=
  dir=${CLAUDE_CONFIG_DIR:-$HOME/.claude}; file=$dir/settings.json
  if [ "$remove" != 1 ]; then
    addr=$(printf %s "$addr" | sed -e 's|^https*://||' -e 's|/*$||')
    case $addr in ''|-*|*[!A-Za-z0-9.:-]*) echo "Give the address on Clawdmentine's screen, for example 192.168.1.50"; return 1;; esac
    # Every message names the device it is for, so if the router later gives this
    # address to another Clawdmentine, that one ignores them.
    id=$(curl -s --connect-timeout 2 -m 4 --noproxy "${addr%:*}" "http://$addr/clawdmentine/id")
    case $id in [0-9A-F][0-9A-F][0-9A-F][0-9A-F]) ;;
      *) echo "Nothing was changed: Clawdmentine did not answer at $addr. Is it on, and on the same WiFi as this computer?"; return 1;; esac
  fi
  # Claude Code gives every hook the number of its chat. curl 8.3 and newer can pass
  # it on, so Clawdmentine can tell two chats apart. Older ones send a 0.
  chats=0
  if [ "$remove" != 1 ] && [ "$(CLAWDMENTINE_TRY=1 curl -s --connect-timeout 2 -m 4 --noproxy "${addr%:*}" --variable %CLAWDMENTINE_TRY --expand-url "http://$addr/clawdmentine/id?try={{CLAWDMENTINE_TRY}}" 2>/dev/null)" = "$id" ]; then chats=1; fi
  plugin=$dir/skills/clawdmentine
  # Ours, also if an earlier try broke off halfway. Files that somebody added stay.
  if ! grep -q /clawdmentine/usage "$plugin/hooks/register.js" 2>/dev/null &&
     ! grep -q "Sends your Claude usage to Clawdmentine" "$plugin/.claude-plugin/plugin.json" 2>/dev/null; then
    for f in SKILL.md .claude-plugin/plugin.json hooks/hooks.json hooks/register.js; do
      if [ -s "$plugin/$f" ]; then echo "Nothing was changed: $plugin belongs to something else."; return 1; fi
    done
  fi
  unplug() {
    rm -f "$plugin/hooks/register.js" "$plugin/hooks/hooks.json" "$plugin/.claude-plugin/plugin.json"
    rmdir "$plugin/hooks" "$plugin/.claude-plugin" "$plugin" 2>/dev/null
    for f in hooks/register.js hooks/hooks.json .claude-plugin/plugin.json; do
      if [ -e "$plugin/$f" ]; then echo "Not finished: could not delete $plugin/$f. Please delete it yourself."; return 1; fi
    done
    if [ -d "$plugin" ]; then echo "Files that somebody else put into $plugin are still there."; fi
    return 0
  }
  # The JSON is edited by JavaScript, which every Mac has built in. Linux uses Node.
  js='function edit(text, base, remove, id, chats) {
    var ours = /\/clawdmentine\/event\?e=/, s;
    text = text.trim();
    try { s = text ? JSON.parse(text) : {}; } catch (e) { return "BAD"; }
    if (!s || typeof s !== "object" || Array.isArray(s)) return "BAD";
    var hooks = {};
    Object.keys(s.hooks || {}).forEach(function (event) {
      var groups = s.hooks[event].filter(function (g) {
        if (!g.hooks) return true;
        var n = g.hooks.length;
        g.hooks = g.hooks.filter(function (h) { return !ours.test([h.command].concat(h.args || []).join(" ")); });
        return g.hooks.length || !n;
      });
      if (groups.length) hooks[event] = groups;
    });
    if (remove !== "1") {
      var bare = base.replace(/^http:\/\//, "").replace(/:\d+$/, "");
      var other = "^(?!(Read|Edit|Write|NotebookEdit|Bash|PowerShell|Grep|Glob|WebSearch|WebFetch|AskUserQuestion|ExitPlanMode)$)";
      var notAsk = "^(?!(AskUserQuestion|ExitPlanMode)$)";
      [["SessionStart", "start", "startup|resume|clear|fork"], ["UserPromptSubmit", "prompt"], ["PreToolUse", "tool", other],
       ["PreToolUse", "read", "Read"], ["PreToolUse", "edit", "Edit|Write|NotebookEdit"],
       ["PreToolUse", "run", "Bash|PowerShell"], ["PreToolUse", "search", "Grep|Glob|WebSearch|WebFetch"],
       ["PreToolUse", "question", "AskUserQuestion|ExitPlanMode"], ["PostToolUse", "tooldone", notAsk], ["PostToolUseFailure", "tooldone", notAsk],
       ["PostToolUse", "answered", "AskUserQuestion|ExitPlanMode"], ["PostToolUseFailure", "answered", "AskUserQuestion|ExitPlanMode"],
       ["PermissionRequest", "maybe", notAsk],
       ["Notification", "ask", "permission_prompt|elicitation_dialog"], ["Stop", "done"],
       ["PreCompact", "compact"], ["PostCompact", "compacted"],
       ["SubagentStart", "helper"], ["SubagentStop", "helperdone"],
       ["StopFailure", "error"], ["Interrupt", "idle"], ["SessionEnd", "end"]].forEach(function (p) {
        var quick = p[0] === "Interrupt" || p[0] === "SessionEnd";
        var url = base + "/clawdmentine/event?e=" + p[1] + "&id=" + id + "&s=";
        var h = { type: "command", command: "curl", args: ["-s", "-o", "/dev/null", "--noproxy", bare, "--connect-timeout", "1", "-m", quick ? "1" : "3"].concat(chats === "1" ? ["--variable", "%CLAUDE_CODE_SESSION_ID", "--expand-url", url + "{{CLAUDE_CODE_SESSION_ID}}"] : [url + "0"]), timeout: 5 };
        if (!quick) h.async = true;
        var g = p[2] ? { matcher: p[2], hooks: [h] } : { hooks: [h] };
        (hooks[p[0]] = hooks[p[0]] || []).push(g);
      });
    }
    if (Object.keys(hooks).length) s.hooks = hooks; else delete s.hooks;
    return JSON.stringify(s, null, 2);
  }'
  edit() {
    if command -v osascript >/dev/null 2>&1; then
      osascript -l JavaScript -e "$js; function run(a) { return edit(a[0], a[1], a[2], a[3], a[4]); }" "$@"
    elif command -v node >/dev/null 2>&1; then
      node -e "$js; console.log(edit.apply(null, process.argv.slice(1)))" -- "$@"
    else echo NO_NODE; fi
  }
  # The settings may be a link to a file somewhere else. That link has to survive.
  while [ -L "$file" ]; do
    to=$(readlink "$file") || return 1
    case $to in /*) file=$to;; *) file=$(dirname "$file")/$to;; esac
  done
  text=' '
  if [ -e "$file" ]; then
    # A file that can't be read must not look like an empty one.
    text=" $(cat "$file")" || { echo "Nothing was changed: could not read $file."; return 1; }
  elif [ "$remove" = 1 ]; then
    if [ -d "$plugin" ]; then unplug || return 1; echo "Clawdmentine is unlinked."; else echo "Nothing to remove."; fi
    return 0
  fi
  new=$(edit "$text" "http://$addr" "$remove" "$id" "$chats")
  case $new in '{'*) ;;
    BAD) echo "Nothing was changed: $file is not valid JSON, please fix it first."; return 1;;
    NO_NODE) echo "Nothing was changed: this needs Node.js on Linux."; return 1;;
    *) echo "Nothing was changed: could not edit $file."; return 1;; esac
  stage_plugin() {
  rm -rf "$stage"; mkdir -p "$stage" || return 1
  printf '%s' '{"name": "clawdmentine", "version": "1.0.0", "description": "Sends your Claude usage to Clawdmentine"}' > "$stage/plugin.json" || return 1
  printf '%s' '{"modules": ["./register.js"]}' > "$stage/hooks.json" || return 1
  sed -e "s|ADDRESS|$addr|" -e "s|DEVICE|$id|" > "$stage/register.js" <<'JS' || return 1
// Sends your Claude usage limits and how full the chat is to Clawdmentine on your
// own WiFi, and nothing else.
const url = 'http://ADDRESS/clawdmentine/usage?id=DEVICE'
export function register(on) {
  on('session.measure', async ($, e, next) => {
    const body = {}
    for (const l of e.rateLimits) {
      if (l.kind === 'five_hour' || l.kind === 'seven_day')
        body[l.kind] = { used: l.percentUsed, resets: Math.floor(Date.parse(l.resetsAt) / 1000) || 0 }
    }
    if (e.context.percent !== undefined) body.context = e.context.percent
    if (Object.keys(body).length) {
      // Not awaited, so Claude never waits for a Clawdmentine that is off.
      $.http.fetch(url, { method: 'POST', body: JSON.stringify(body), timeoutMs: 3000 }).catch(() => {})
    }
    return next(e)
  })
}
JS
  grep -q "id=$id'" "$stage/register.js" && tail -n 1 "$stage/register.js" | grep -q '^}' &&
    grep -q '}$' "$stage/plugin.json" && grep -q '}$' "$stage/hooks.json"
  }
  # Everything is written beside the real files first and checked. Only then does it move into place.
  mkdir -p "$dir" || return 1
  stage=$dir/.clawdmentine-$$; fresh=$file.clawdmentine-$$
  give_up() { rm -rf "$stage" "$fresh"; echo "$1"; return 1; }
  if [ "$remove" != 1 ]; then
    stage_plugin || { give_up "Nothing was changed: could not write into $dir. Is the disk full?"; return 1; }
  fi
  if [ -e "$file" ]; then cp -p "$file" "$fresh"; fi   # keeps who may read it
  printf '%s\n' "$new" > "$fresh" && [ "$(cat "$fresh")" = "$new" ] ||
    { give_up "Nothing was changed: could not write into $(dirname "$file"). Is the disk full?"; return 1; }
  if [ -e "$file" ]; then
    backup=$file.before-clawdmentine-$(date +%Y%m%d-%H%M%S)
    while [ -e "$backup" ]; do backup=$backup-2; done
    cp -p "$file" "$backup" && cmp -s "$file" "$backup" || { rm -f "$backup"; give_up "Nothing was changed: could not save a backup of $file."; return 1; }
    echo "Backup saved: $backup"
    # Linking often must not pile up copies. The first and the newest one stay.
    first=
    for b in "$file".before-clawdmentine-*; do
      if [ -z "$first" ]; then first=$b; elif [ "$b" != "$backup" ]; then rm -f "$b"; fi
    done
  fi
  if [ "$remove" != 1 ]; then
    mkdir -p "$plugin/.claude-plugin" "$plugin/hooks" &&
    mv -f "$stage/plugin.json" "$plugin/.claude-plugin/plugin.json" &&
    mv -f "$stage/hooks.json" "$plugin/hooks/hooks.json" &&
    mv -f "$stage/register.js" "$plugin/hooks/register.js" ||
      { give_up "Not linked: could not write into $plugin. Your settings were not changed."; return 1; }
  fi
  mv -f "$fresh" "$file" || { give_up "Not finished: could not replace $file. Your settings were not changed."; return 1; }
  rm -rf "$stage"
  if [ "$remove" = 1 ]; then
    unplug || return 1
    echo "Clawdmentine is unlinked. Start a new Claude Code session to finish."
    echo "The backups of your settings are still there. Delete them if you like: $file.before-clawdmentine-*"
    return 0
  fi
  echo "Linked! Start a new Claude Code session on this computer and say hi."
  echo "In the Claude desktop app, that is a new local session in the Code tab."
  if [ "$(uname)" = Darwin ]; then
    echo "If your Mac asks whether Claude may find devices on your local network, click Allow."
  fi
  # Clawdmentine shows heart eyes and forgets any "my address changed" warning.
  curl -sf --connect-timeout 2 -m 4 --noproxy "${addr%:*}" -o /dev/null "http://$addr/clawdmentine/linked?id=$id" ||
    echo "Your settings are saved, but Clawdmentine stopped answering. Check that it is still on."
}

# --- command line ---
addr=; remove=0
for a in "$@"; do case $a in --remove) remove=1;; *) addr=$a;; esac; done
clawdmentine_link "$addr" "$remove"
