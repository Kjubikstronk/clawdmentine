# First test on a real Mac

The Mac steps have never run on a real Mac. Everything here comes from the code and from Apple's documentation. Tick each point, and write down the macOS version and the Claude app version.

## What could be different from Windows

The Mac gets the same hooks and the same plugin, so every feature is meant to work. These parts can still behave differently:

| Feature | What it needs | What could go wrong on a Mac |
| --- | --- | --- |
| Everything he shows | Claude may reach devices on the home network | Since macOS 15, each app needs permission for this ([Apple's explanation](https://developer.apple.com/documentation/technotes/tn3179-understanding-local-network-privacy)). Terminal has it automatically, but the Claude app doesn't. So linking can work while he then stays still. Apple also says the question may not appear when a very short program asks, and our hooks are very short. |
| Usage limits and chat fullness | Claude Code 2.1.287 or newer, a paid plan, and the permission | They are sent by the plugin inside Claude, not by `curl`. They could work when the hooks don't, or the other way round. |
| Stop signal (you press Stop) | Claude Code 2.1.335 or newer | On older versions he looks busy for up to 20 minutes. Same on Windows. |
| Helper mandarins | The same hooks as the rest | Nothing special is expected. |

## The test

Do it with the Claude desktop app, not in Terminal. Terminal is allowed automatically and would hide the most likely problem.

1. [ ] Update the Claude app. Open `http://ADDRESS` in Safari. "Mac or Linux" is already chosen.
2. [ ] Click Copy, open Terminal, paste. Does the Mac block the paste? Does "Paste Anyway" work?
3. [ ] Press Enter. It prints "Linked!" and the page says "Linked! One step left."
4. [ ] `~/.claude/settings.json` still has all older settings, and there is a backup beside it. On a Mac that had no such file, there is no backup.
5. [ ] Start a new local session in the Code tab and say hi. Does the Mac ask about the local network? Which app name does it show? Click Allow.
6. [ ] The page says "It works!" and he reacts. If not: is Claude listed under System Settings, Privacy & Security, Local Network? Turn it on, quit Claude, open it and try again.
7. [ ] After Claude's first answer, the usage numbers arrive.
8. [ ] Press Stop while Claude works. He calms down within a second or two.
9. [ ] Ask Claude to use two helpers (subagents). Two small mandarins appear, and leave when they finish.
10. [ ] A permission question shows "Needs you!".
11. [ ] Restart the Mac and try again. Try once more after the next Claude update, because the permission could be lost then.
12. [ ] Run the unlink line. The older settings are as before, and `~/.claude/skills/clawdmentine` is gone.
