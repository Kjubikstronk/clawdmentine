# Notes for coding agents

Clawdmentine is a 3D-printed desk Clawd with a round face. It shows animated eyes, live Claude Code status and usage limits. The readers of this repo are beginners.

**Working on the case?** Read [case/belly-button/README.md](case/belly-button/README.md) first, or [case/buddy/README.md](case/buddy/README.md) for the first case. They have the sizes that must stay and the known weak points.

## Top priority: amazing animations

**The most important goal is that the animations are AMAZING.** They come before new features.

- Aim for a character that feels alive: smooth motion, clear emotions, personality, and lovely moves from one mood to the next. Nothing should just snap or look stiff.
- Every state should be easy to recognise at a glance on a 1.28" round screen.
- Look at the moving result before and after your change, not only the code. Put a GIF of both in your pull request.
- It has to stay smooth on the ESP32-C3. A computer preview doesn't show its real speed, so say what you could not measure.
- Changes to other parts must not make the animations worse.

### How the animation code works

All in `firmware/clawdmentine/`:

- `face.cpp`: eyes, mouth, leaf, moods and the things it holds while working (`drawProp`). Each mood is a row in `POSES`. Springs move size, lids and gaze, and eye shapes swap mid-blink.
- `screens.cpp`: captions, usage lines on the rim, the comet, confetti, thought bubbles and the other screens.
- `startup.cpp`: his big entrance, only at his very first start, and the short one (3.9 s) for every other start.
- `extras.cpp`: the special moments, such as fireworks, weather, sweating and helpers. [firmware/MOMENTS.md](firmware/MOMENTS.md) has the concept and timing of each.
- `scout.cpp`: when the Little Scout goes out and what he brings. [firmware/SCOUT.md](firmware/SCOUT.md) explains how it meets the drawings.
- `nights.cpp`, `nights_sky.cpp`, `nights_close.cpp`: what he does at night. `night_plan.cpp`: when. [firmware/NIGHTS.md](firmware/NIGHTS.md) explains it.
- `secrets.cpp`, `secrets_glass.cpp`, `secrets_pocket.cpp`: his very rare secrets. `secret_plan.cpp`: when. [firmware/SECRETS.md](firmware/SECRETS.md) explains them.
- `gfx.cpp`: the smooth-edged polygon renderer.

Preview with `python firmware/tools/preview.py OUT` (needs g++, gcc and Pillow). It writes `screens.png` and `demo.gif`, and with `--moods` one GIF per mood. Check the in-between frames too, not only stills.

### What each state should feel like

It is a curious, cheerful little clementine that is proud to help. It is never cross with you.

| State | Feeling |
|---|---|
| Short start (`startup.cpp`) | A gold spark loops and lands, mandarin segments open, half a mandarin spins like a coin, and it's him |
| Idle | Alive but calm: breathing, head tilts, double-takes, small surprises |
| Pondering | Curious: one tall eye with a raised brow, one small eye, then an idea lands |
| Working | Busy and absorbed, wide awake. Reads a book, writes with its tongue out, watches a progress bar, searches with a magnifying glass, or turns gears |
| Needs you | Excited, hopping, big "!" and a glowing rim. Clear from across the room |
| Done | Pure joy: crouch, leap, laugh. Confetti stays off the eyes |
| Error | Shocked, then dizzy with a wobbly mouth. Funny, not alarming |
| Asleep | Warm dusk, slow breathing, moon |
| Changing screens | Closes and opens like a blink |

Keep the upper lids open and level while pondering and working. Lids that slant towards the nose make him look angry.

### Limits

- One 160 MHz core with no floating-point hardware. The loop is capped at about 30 fps. Sending a full screen takes 23 ms at 40 MHz, so `panel.h` sends only the parts that changed. Measured on a board, most pictures take 26 to 50 ms. There is little time left over: large see-through shapes and shading per pixel are the expensive things.
- One 115 KB frame buffer, with no room for a second. Free memory is tight.
- The program nearly fills its space, with less than 100 KB free. The flash holds two copies of it, so that it can update over WiFi. Still draw with code, not bitmaps, so shapes can move.
- No `delay()` or blocking calls. For loops, use whole-number time like `phase()`, or motion turns jerky after days.
- `fast_sin.h` replaces the slow `sinf()` and `cosf()` in the drawing files. Include it last.
- Keep important content inside the round edge.

### Keep

- Status readable at a glance, and "Needs you!" overriding every screen.
- The rules in `state.cpp`, with their tests passing.

## Fixed facts

- Board: ESP32-C3 Super Mini. Display: 1.28" round GC9A01, 240×240, SPI. Power: USB only.
- No battery, speaker, extra buttons or screws. The board's own BOOT button (GPIO 9) switches screens.
- Printer: Bambu Lab A1 mini, 180 × 180 mm plate. Material: PLA.
- Wiring: SCL 4, SDA 5, CS 6, DC 7, RES/RST 10, VCC 3.3/3V3, GND G/GND, BLK left empty. This wiring works on the first real build. If you change a pin, change the firmware, `README.md` and `docs/images/wiring.svg` together.
- The computer helper must work on Windows and macOS. Several devices on one WiFi network must not get mixed up.
- The main setup is the Claude desktop app on Windows. It has no [status line](https://code.claude.com/docs/en/statusline), so usage limits come from a small [Claude Code plugin](https://code.claude.com/docs/en/plugins/mods/overview) that the link script writes to `~/.claude/skills/clawdmentine`. They can be missing, so handle that. Never read login tokens.

## Layout

- `case/`: 3D models. `firmware/`: board code. `helper/`: computer program. The code has run on one real board, with WiFi setup and the Claude desktop app on Windows. It has not been tried with a real Mac. The case is `case/belly-button/`. The first case is `case/buddy/`: printed, assembled and running. The suitcase is `case/suitcase/`, not fully printed yet. The sources of the first case and the suitcase are Partdown text, and the newer case is Python, so use the STL or 3MF files to inspect shapes.
- Build: arduino-esp32 3.3.13, board "ESP32C3 Dev Module", USB CDC On Boot "Enabled", Partition Scheme "Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)", Flash Mode "DIO" (works on more boards than QIO). It does not fit in the default scheme. With arduino-cli: `--fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=min_spiffs,FlashMode=dio`. Libraries: Adafruit GC9A01A 1.2.0, Adafruit GFX 2.0.1, Adafruit BusIO 1.17.4, ArduinoJson 7.4.2.
- `docs/`: browser installer page (GitHub Pages, branch `main`, folder `/docs`) and pictures. Don't edit `docs/vendor/`. The installer always loads `firmware/clawdmentine.bin` from `main`. When that file changes, set `version` in `docs/manifest.json` to the one in `config.h`.
- `README.md`: the step-by-step tutorial. Its small face pictures come from `docs/images/make_thumbs.py`; run that again when `screens.png` changes.

## Rules

- Work on your own branch and open a pull request. Don't push to `main`.
- One topic per pull request. Say what you checked, how you checked it, and what you could not test on real hardware.
- Never commit WiFi names, passwords, tokens or personal details.
- Don't copy models or artwork from other projects. That includes Clawd Mochi's models.
- Nobody may sell him. Code is under PolyForm Noncommercial 1.0.0, everything else under CC BY-NC-SA 4.0. [LICENSING.md](LICENSING.md) says which file is which. If you add a font, library or other work by someone else, list it there. Say "free to build, source on GitHub", not "open source".
- Keep the tutorial in plain words, with one action per step and a check at the end of each section.
