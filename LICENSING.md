# Who may do what with Clawdmentine

**Build him, change him, gift him. Just don't sell him.** He is free to build, and his source is on GitHub.

This page is a short guide. The licence texts are what counts.

Required Notice: Copyright (c) 2026 Kjubikstronk (https://github.com/Kjubikstronk/clawdmentine)

## His two licences

| What | Where | Licence |
| --- | --- | --- |
| **Code** | Program files in `firmware/`, `helper/` and `mailbox/`, the finished `firmware/clawdmentine.bin`, `docs/index.html`, `docs/manifest.json`, `.github/`, and every script (`.py`, `.sh`, `.ps1`), also those in `case/` and `docs/` | [PolyForm Noncommercial 1.0.0](LICENSE) |
| **Everything you look at, print or read** | Case and suitcase models with their source files (`case/`), drawings, his look and animations, GIFs in `firmware/previews/`, pictures and photos in `docs/images/`, the logo on his back, and all guides (`.md` files) | [CC BY-NC-SA 4.0](LICENSE-CC-BY-NC-SA-4.0.txt) ([short version](https://creativecommons.org/licenses/by-nc-sa/4.0/)) |

His face is drawn by code. The code that draws it is under the code licence. The pictures and animations that come out of it are under CC BY-NC-SA 4.0.

New files follow the same split, unless they say something else.

## Two extra permissions

On top of both licences, Kjubikstronk also allows everyone to:

- **Use him at work.** You may build him, have him on your desk and link him to Claude during paid work too.
- **Pay a print shop.** You may pay someone to print the parts for your own Clawdmentine or for one you give away, and they may take money for that print job.

Selling him stays forbidden: finished ones, kits, printed cases, his files or changed versions of him. A print shop may not offer him as a product either.

## Sharing him, or your own version

- Say where he comes from: "Clawdmentine by Kjubikstronk", with a link to https://github.com/Kjubikstronk/clawdmentine.
- Say what you changed.
- Keep both licence files and this page, with its "Required Notice" line, with the files.
- Share your changed case, drawings or guide under CC BY-NC-SA 4.0 too.

## Work by other people

These parts are **not** under the two licences above. They keep their own.

| Part | Made by | Licence | Used for |
| --- | --- | --- | --- |
| [Fredoka](https://github.com/hafontia/Fredoka-One) font, in `firmware/clawdmentine/font_data.cpp` | The Fredoka Project Authors | [SIL Open Font License 1.1](firmware/licenses/Fredoka-OFL.txt) | Text on his screen |
| [QR code generator](https://www.nayuki.io/page/qr-code-generator-library), `firmware/clawdmentine/qrcodegen.c` and `.h` | Project Nayuki | MIT, at the top of both files | QR codes on his screen |
| [ESP Web Tools](https://github.com/esphome/esp-web-tools), `docs/vendor/esp-web-tools/`, with the packages bundled in it | ESPHome and others | [Apache 2.0](docs/vendor/esp-web-tools/LICENSE); bundled packages keep their own | The one-click installer page |
| [Poppins](https://github.com/itfoundry/Poppins) font, only as letter shapes in the suitcase models | The Poppins Project Authors | [SIL Open Font License 1.1](https://github.com/google/fonts/blob/main/ofl/poppins/OFL.txt) | The words on the suitcase door |

These libraries aren't in this repository as source, but they are built into `firmware/clawdmentine.bin`:

| Library | Made by | Licence |
| --- | --- | --- |
| [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) 3.3.13 | Espressif and others | [LGPL 2.1](firmware/licenses/arduino-esp32-LGPL-2.1.txt) |
| [ESP-IDF](https://github.com/espressif/esp-idf), with the parts inside it | Espressif and others | Mostly [Apache 2.0](firmware/licenses/ESP-IDF-Apache-2.0.txt); [its own list](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/COPYRIGHT.html) names the rest |
| [Adafruit GFX](https://github.com/adafruit/Adafruit-GFX-Library) 2.0.1 | Adafruit Industries | [BSD](firmware/licenses/Adafruit-GFX-BSD.txt) |
| [Adafruit GC9A01A](https://github.com/adafruit/Adafruit_GC9A01A) 1.2.0 | Adafruit Industries | [BSD](firmware/licenses/Adafruit-GC9A01A-BSD-notice.txt) |
| [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO) 1.17.4 | Adafruit Industries | [MIT](firmware/licenses/Adafruit-BusIO-MIT.txt) |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) 7.4.2 | Benoit Blanchon | [MIT](firmware/licenses/ArduinoJson-MIT.txt) |

You may change the LGPL and other library parts in `clawdmentine.bin` for your own use, and take the file apart to find mistakes in that. How to build it yourself is in the [firmware notes](firmware/README.md).

The cloud mailbox is installed with [Wrangler](https://github.com/cloudflare/workers-sdk) by Cloudflare (MIT or Apache 2.0). It is downloaded when you set the mailbox up and isn't in this repository.

Weather data comes from [Open-Meteo](https://open-meteo.com/) under CC BY 4.0. Its free service is for noncommercial use.

[Clawd Mochi](https://github.com/yousifamanuel/clawd-mochi) by Yousif Amanuel was the inspiration. None of its code or models are used here.

**Claude and Clawd belong to Anthropic.** This is an unofficial fan project, and these licences give no rights to Anthropic's names or characters.

## Copies from before

Earlier versions of Clawdmentine, without this page, were under the MIT licence. Copies that people already got under MIT stay under MIT. The licences here are for the versions that come with this page.
