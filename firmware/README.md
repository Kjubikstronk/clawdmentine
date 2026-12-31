# Clawdmentine firmware

**It runs on a first real board (ESP32-C3 revision 0.4, 4 MB flash). Starting up, WiFi setup and the Claude desktop app on Windows all worked. It has not been tried with a real Mac. Measured on the board, most pictures take 26 to 50 ms.**

| Path | What it is |
|---|---|
| `clawdmentine/` | The Arduino sketch. Wiring and options are in `config.h`. |
| `clawdmentine.bin` | Everything in one file, for flashing at offset `0x0`. |
| `tools/preview.py` | Draws every screen on a PC with the real drawing code. |
| `tests/` | Tests for the status rules, every mood, the special moments, several chats at once, the cloud mailbox, sending to the display, update files and the two link scripts. |
| `../helper/` | Links Claude Code on Windows or a Mac to the device. |

## Wiring

| Display | ESP32-C3 Super Mini |
|---|---|
| VCC | 3.3 / 3V3 (not 5V) |
| GND | G / GND |
| SCL / SCK | GPIO 4 |
| SDA / MOSI | GPIO 5 |
| CS | GPIO 6 |
| DC | GPIO 7 |
| RES / RST | GPIO 10 |
| BL / BLK, if there is one | Leave it empty, as on the first real build, where the screen lights up without it. Use GPIO 3 only if the screen stays dark and the seller's page calls it a 3.3 V control pin |

## Build settings

Board package `esp32` by Espressif **3.3.13**, board **ESP32C3 Dev Module**, USB CDC On Boot **Enabled**, Partition Scheme **Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)**, Flash Mode **DIO**. It is too big for the default scheme.
Libraries: Adafruit GC9A01A 1.2.0, Adafruit GFX 2.0.1, Adafruit BusIO 1.17.4, ArduinoJson 7.4.2.

Flashing `clawdmentine.bin` with the cable clears the saved WiFi.

## Updating over WiFi

Open the device's address, choose the new `clawdmentine.bin` under **Update**, click **Update**, and type the code from the display on the page within two minutes. Pressing BOOT turns the update down. WiFi, settings and linking stay. The same file works for the cable and for this.

- Anyone on your WiFi can open the page, so nothing is installed without the code from his screen.
- The file is checked first (`update_check.h`). If a new version keeps crashing, the board goes back to the one before.
- Versions before 2026.12.30 can't do this. They need the cable once more.

## First start

1. The screen shows a QR code for a hotspot called `Clawdmentine-XXXX`. Its password is random and shown on the screen.
2. After your phone joins, the screen shows a second QR code for the setup page. Pick your 2.4 GHz WiFi there.
3. It restarts and shows its address, for example `192.168.1.50`.
4. Open that address on the computer where you use Claude Code and follow "Link Claude Code". Windows uses PowerShell, a Mac uses Terminal. The page says when it worked.
5. Start a new session on that computer: a local one in the Claude desktop app's Code tab, or one in the terminal.

The line contains that device's own address, so two devices on the same WiFi each follow their own computer. The same page shows the line that unlinks it again.

## What the screen shows

| Screen | Meaning |
|---|---|
| Looking up with a raised brow, "Pondering" | Claude is thinking |
| Holding a book, pencil, progress bar, magnifying glass or gears | Claude is using a tool, with the time so far |
| Yellow, hopping, big "!", "Needs you!" | A question or permission prompt is waiting. From a minute on he shows for how long, and "2 waiting" when more than one session does |
| Normal or asleep, "Still needs you · 2h" | A question has been waiting for more than an hour. He rests again and only reminds you |
| Puzzled, "No news for 9m" | Claude was busy, but nothing has arrived for a while: the computer may be asleep or offline, or the session closed |
| Green, confetti | Finished |
| Red, crossed eyes, "Hit a snag" | The turn ended with an error |
| Sweeping with a broom, "Tidying up" | Claude Code is compacting a long chat |
| Brown, asleep under a moon | Nothing for 10 minutes |
| Time and weather, with the face peeking in below | Nothing is happening. It comes and goes slowly, also during sleep |
| Drops of sweat | The chat is at least 85% full |
| Heavy eyes and a low battery | At least 90% of a usage limit is used |
| A surprise party, "Big one done!" | A task that took 10 minutes or more is finished |
| Tiny mandarins running around | Helper agents are working, up to four are shown |
| Violet night and fireworks | New Year, from 10 seconds before midnight. "Fireworks" on the web page plays a short version |
| Left and right edge | 5-hour and weekly limits |
| Grey usage screen, "from 2h ago" | The last numbers are more than an hour old |
| "Chat 62% full" on the usage screen | Context used, from the latest reply in any session |

**BOOT button:** a short press changes the screen (face, usage, clock, address). Holding it for 8 seconds forgets the WiFi.

## Switching him on

The big entrance (`startup.cpp`) plays at his very first start. Once it has ended, or the button skipped it, he remembers that, and every later start is the short one: a gold spark, a spinning half mandarin, and it's him. "Pack as a gift" makes him forget it.

## When he gets too warm

The chip measures its own temperature. It's on the web page under Update, and `/api/state` has it as `chip`. He normally runs at about 71 °C. Above 82 °C he draws 8 pictures a second instead of 30 and lets the radio nap while Claude isn't working, until the chip is below 77 °C again (`heat.h`). He still shows everything, "Needs you!" too. Only if that is not enough and the chip passes 89 °C, he says "Too warm! Unplug me for a bit" until it is below 82 °C. A waiting question still comes first. `/api/mood?m=warm` shows the message for 8 seconds. The case is cooler than the chip.

## Quiet hours

Off until switched on under Settings on the web page. The picture itself is darkened (`gfx::dim`), so it works without the BL wire, but the screen's own light then leaves a faint glow. With BL on GPIO 3 the light goes down too. Asleep he is darkest, with light lines for his closed eyes and mouth so they can still be seen, working is dim, "Needs you!" is brighter. No clock, weather or little jokes. The button brightens him for 10 seconds, and the New Year show is not dimmed.

## Known limits

- The weather comes from [Open-Meteo](https://open-meteo.com/) (free for non-commercial use, CC BY 4.0) every 15 minutes once you choose a city on the web page. The city search sends the name you type, and the device sends the position rounded to about 10 km, without encryption.
- Helpers are counted from Claude Code's start and stop messages. If one gets lost, the count can be off until your next message.
- Only sessions on the linked computer reach the device. Cloud sessions need the [cloud mailbox](../mailbox/README.md). SSH and WSL sessions don't read that computer's Claude Code settings.
- Usage limits come from a small [Claude Code plugin](https://code.claude.com/docs/en/plugins/mods/overview) that the link script adds. It needs Claude Code 2.1.287 or newer and an account that reports limits, such as Pro or Max. They appear after the first reply. It works in the desktop app and in the terminal, and never touches your login.
- Claude Code sends nothing when you approve a permission prompt. "Needs you!" switches back after 12 seconds, or once a step finishes if the prompt had been waiting longer. If several steps run at once in one session, another one finishing can also switch it back. Claude's own questions stay until you answer or close the session.
- After an hour a question no longer takes over the face, because a session that was closed without a word would hide all others. A line of text goes on reminding you, for 12 hours at most.
- "No news" comes after 8 quiet minutes, or after 20 while a step is still running, because a long build sends nothing either. He rests after 20 and 60 minutes. Cloud sessions are not included: their mailbox forgets old work by itself.
- With several Claude Code sessions open, a question comes first, then a session that just finished, then work (`chats.h`). This needs a link made with version 2026.12.30-6 or newer, and curl 8.3 or newer on the computer. Before that, the latest event wins.
- If the router gives the device a new address, it says so and asks to be linked again. Reserving its address in the router avoids that.
- One computer can be linked to one device at a time. Each message names its device, so a device that takes over an old address ignores them.

## If something goes wrong

| Problem | Try |
|---|---|
| Black screen | Check VCC, GND and RES (or RST). Flash again and check that the address is `0x0`. If there is a BL or BLK pin that the seller's page calls a 3.3 V control pin, wire it to GPIO 3. |
| Coloured noise | Switch off "Faster display" in his settings. If it was off already, set `SPI_HZ` to `20000000` in `config.h`, or use shorter wires. |
| Colours look like a negative | Set `DISPLAY_INVERTED` to `0` in `config.h`. |
| Picture is sideways | Change "Rotate picture" on the web page. |
| Can't find the home WiFi | The board only works with 2.4 GHz networks. |
| The board doesn't show up for flashing | Hold BOOT while plugging it in, and use a USB cable that carries data. |

The font is Fredoka (SIL Open Font License, `licenses/`). The QR code generator is by Project Nayuki (MIT, in its source file). The rest of the code is under [PolyForm Noncommercial 1.0.0](../LICENSE), so please don't sell it. [LICENSING.md](../LICENSING.md) lists the libraries inside `clawdmentine.bin`. It is an independent fan project, not affiliated with Anthropic.
