# Clawdmentine

A cute 3D-printed desk buddy with a round screen for a face. He shows you what Claude Code is doing, tells you when he needs you, and keeps an eye on your usage limits. When nothing is happening, he looks around, shows the time and weather, and falls asleep.

<img src="docs/images/photo-idea.jpg" width="520" alt="The finished Clawdmentine: an orange 3D-printed case with a round, smiling screen">

![His faces, drawn by his real software on a computer](firmware/previews/demo.gif)

> 🚧 **Almost ready.** The first real build is finished: he runs in his closed case, on WiFi, linked to Claude on a Windows PC. This is still open:
>
> - **Mac:** the steps are written, but nobody has tried them on a real Mac yet.

**You don't need any electronics or coding experience.** There is no soldering, no glue and no screws. Follow the steps in order. Each one ends with a check, so you always know it worked before you move on.

| Step | What you do |
| --- | --- |
| [1. Get the parts](#1-get-the-parts) | Buy a screen, a tiny computer board and some wires |
| [2. Print the case](#2-print-the-case) | Print two small test pieces, then the case |
| [3. Load the software](#3-load-the-software) | Plug in the board and load one file from your browser |
| [4. Connect the wires](#4-connect-the-wires) | Push on 7 wires |
| [5. Join your WiFi](#5-join-your-wifi) | Scan a code with your phone |
| [6. Put it together](#6-put-it-together) | Fit everything into the case |
| [7. Link Claude Code](#7-link-claude-code) | Paste one line on your computer |
| [8. Get to know him](#8-get-to-know-him) | See what his faces mean, and set the weather |

Is your printer busy? Do steps 3, 4, 5 and 7 on the table while it prints.

Stuck? Jump to [Fix a problem](#fix-a-problem).

---

## 1. Get the parts

| Part | How many | What to look for |
| --- | --- | --- |
| ESP32-C3 Super Mini | 1 | The tiny computer. Choose one with **pins already soldered**. |
| Round display, 1.28", GC9A01 | 1 | The face. It must say **GC9A01**, **240×240** and **SPI**, and run on **3.3 V**. Choose one with **straight pins** already soldered to the back. |
| Jumper wires, female to female | 7 | Both ends have a **socket**, not a metal pin. Short 10 cm wires are easier to tuck into the case. |
| USB-A to USB-C cable | 1 | It must carry **data**. Some cables only charge. Choose one with a wide, flat USB-A plug on the other end, because some small boards don't turn on with USB-C at both ends. A thin, bendy cable sits best on a desk. |
| PLA filament, orange | 1 spool | You will use about 65 g, including the test pieces. |

You also need a wooden toothpick, a coin, a 3D printer, a **2.4 GHz** WiFi network, and a computer with Chrome or Edge. This build is designed for a Bambu Lab A1 mini, which has a 180 × 180 mm plate. Larger printers work too.

The live usage display needs Claude Code with a paid Claude plan such as Pro or Max.

> **Pins came loose in the bag?** Then they need soldering first. It is a beginner-sized job, or you can swap the board for one that says "pre-soldered".

> **No USB-A port on your computer?** A small USB-C to USB-A adapter works too.

> **No 3D printer?** Ask a library, a maker space or an online print service. They need the files from [step 2](#2-print-the-case).

✅ **Check:** you have all five parts, both boards have metal pins, and their labels match the table in [step 4](#4-connect-the-wires). An extra pin called BL or BLK is fine.

---

## 2. Print the case

The case has two halves that click together. First print two small pieces of it, to check that your parts fit.

| Setting | Value |
| --- | --- |
| Nozzle | 0.4 mm |
| Layer height | 0.2 mm |
| Walls | 3 |
| Infill | 15% for the test pieces, 10% for the case |
| Supports | Off |
| Brim | **Outer brim, 8 mm**. This is a thin rim around the part that holds it on the plate. You break it off afterwards |
| Auto-orient | **Don't use it.** The parts already lie the right way |

### The test pieces

1. Download [`screen-ring.3mf`](case/buddy/screen-ring/screen-ring.3mf?raw=true) and [`click-test-3.3mf`](case/buddy/snap-test/click-test-3.3mf?raw=true).
2. Open one of them in Bambu Studio, or in the program for your printer. If it says that the file isn't from Bambu Lab and only loads the shapes, that's fine.
3. At the top left, pick your printer, your plate and **PLA**.
4. Copy the settings from the table above into the settings on the left. The brim is under **Others**.
5. Click **Slice plate**, then **Print plate**.
6. Do the same with the other file. Together they use about 12 g of filament.
7. Break off the whole brim, also along the edges that meet.
8. Lay the screen face down in the ring. The round glass should drop in, and the board should lie flat.
9. Push the two halves of the small box together until they click. They should hold when you pull.
10. Put a coin in the slot and twist to open the box again.
11. Measure your ESP32 board with a ruler. The case is made for about 18 × 22.7 mm, without the part of the USB port that sticks out.

**Something doesn't fit?** [Open an issue](https://github.com/Kjubikstronk/clawdmentine/issues/new) with your measurements and a photo. If you know 3D design, the [case notes](case/buddy/README.md#sizes-to-change-after-the-fit-test) say which size to change.

✅ **Check:** the screen lies flat in the ring, and the small box clicks shut, holds, and opens again without breaking.

### The case

Your buddy works without a case too, so you can go on with step 3 while it prints.

1. Wash the print plate with warm water and dish soap, and dry it. His face lies flat on it.
2. Download [`clawdmentine-buddy-8.3mf`](case/buddy/print/clawdmentine-buddy-8.3mf?raw=true). It has a small Miodroid logo sunk into the back. Nobody has printed the logo yet, but the rest of the case is printed and works. Prefer a plain back? Take [`clawdmentine-buddy-7.3mf`](case/buddy/print/clawdmentine-buddy-7.3mf?raw=true).
3. Open it and set it up like the test pieces, but with 10% infill. Both halves fit on one 180 × 180 mm plate.
4. Slice and print it. It uses about 50 g of filament. If a corner lifts off the plate, stop, wash the plate again and start over.
5. Break off the brim.
6. Click the empty halves together once, and open them again with a coin.

✅ **Check:** the halves close without a gap, and no clip is cracked.

---

## 3. Load the software

Do this **before** connecting any wires. It is easier to find a problem with only one part on the table.

1. Open the **[Clawdmentine installer](https://kjubikstronk.github.io/clawdmentine/)** in **Chrome** or **Edge** on a computer. Other browsers and phones often can't do this.
2. Plug the ESP32 board into your computer.
3. Click **Connect**, choose the new device in the list, and click **Connect** again.
4. Click **Install** and wait. This replaces anything already on the board. Keep the cable plugged in until it says it is finished.
5. Unplug the board.

**The installer doesn't work?** It is new, so tell us, and use this way instead:

<details>
<summary>Load the file by hand</summary>

1. Download [`clawdmentine.bin`](firmware/clawdmentine.bin?raw=true).
2. Plug the ESP32 board into your computer.
3. Open **[this loading page](https://espressif.github.io/esptool-js/)** in **Chrome** or **Edge** on a computer. It belongs to Espressif, the company that makes the chip.
   It looks technical, but you only need the few things named here.
4. Under **Program**, click **Connect** and choose the new device. It is often called "USB JTAG/serial debug unit".
5. Change the flash address from `0x1000` to **`0x0`**. With the wrong address, the board won't start.
6. Choose the `clawdmentine.bin` file you downloaded.
7. Leave the other options as they are.
8. Click the **Program** button and wait. This replaces anything already on the board.
9. When the black box says `Hash of data verified.` and `Leaving...`, unplug the board.

</details>

**No device in the list?** Look for two tiny buttons on the board. Hold the one labelled **BOOT**, press and release **RESET** (it may be labelled RST), then let go of BOOT. Click **Connect** again. If the list is still empty, try another USB-C cable.

You only need the cable for this once. Later updates [go over WiFi](#update-him-later-without-the-cable).

✅ **Check:** the installer said it is finished, or you saw `Hash of data verified.` in the black box. The board itself doesn't show anything yet, because it has no screen.

---

## 4. Connect the wires

**Unplug the USB cable first.**

Do your wires come as one wide strip? Peel off seven of them. Then push on one wire at a time. Always go by the printed labels, because the pins may be in a different order on your boards.

![Wiring between the display and the ESP32 board](docs/images/wiring.svg)

| Display label | goes to | ESP32 label |
| --- | --- | --- |
| VCC | → | **3.3** (may say 3V3) |
| GND | → | **G** (may say GND) |
| SCL (may say CLK or SCK) | → | **4** |
| SDA (may say DIN or MOSI) | → | **5** |
| CS | → | **6** |
| DC | → | **7** |
| RES (may say RST) | → | **10** |

The wire colours in the picture are only suggestions. Any colour works.

**Extra pin labelled BL or BLK?** It controls the screen's light. Leave it empty. Our screen lights up without it. If yours stays dark, see [Fix a problem](#fix-a-problem).

**An example:** on our screen, with the glass facing you and the pins at the bottom, the labels from left to right are BLK, CS, DC, RES, SDA, SCL, VCC and GND. Yours may differ, so read your own labels.

> ⚠️ **Connect VCC to 3.3 (or 3V3), not 5V.** Check this wire twice.

Before you plug the cable back in:

1. Follow each wire from the screen to the ESP32 with your finger.
2. Check that every socket covers exactly one pin.
3. Plug the USB cable in.

He starts with static and a creepy face. **That's his joke, not a wiring fault.** Give him 15 seconds to break free.

✅ **Check:** he smiles, says "Oh. Hi!" and shows a QR code. If the screen stays black, or the noise is still there after 15 seconds, unplug him and compare each label with the table.

<img src="docs/images/first-start.png" width="560" alt="The first start in four pictures: a creepy face in grey static, behind bars, breaking free, and a friendly hello">

---

## 5. Join your WiFi

Do this while the parts are still on the table, so the screen is easy to see.

<img src="docs/images/screens/setup.png" width="130" alt="The screen with a QR code and the words Scan to set up"> <img src="docs/images/screens/online.png" width="130" alt="The green screen that shows the address"> <img src="docs/images/page-wifi.png" width="230" alt="The setup page on a phone, with the WiFi list and the password field">

1. Scan the QR code on the screen with your phone to join its hotspot, called `Clawdmentine-XXXX`.
2. A second QR code appears. Scan it to open the setup page.
3. Choose your home WiFi, type its password and tap **Save and connect**. It must be a **2.4 GHz** network.

Does your phone say the hotspot has no internet? That's normal. Choose to stay connected. If the setup page opens by itself, you don't need the second QR code.

Does the screen say "Can't join"? Then the password was probably wrong. Wait for the QR code, scan it and try again.

Can't scan? Wait a few seconds. The screen also shows the hotspot's name, password and page address as text.

While it connects, the screen says "Joining" and shows your WiFi's name.

✅ **Check:** the screen turns green and shows an address, such as `192.168.1.50`. Write yours down, because you need it in step 7. Check that your phone is back on your home WiFi.

---

## 6. Put it together

**Do steps 3, 4 and 5 before you close the case.** The **BOOT** button is hard to reach afterwards. It has a small hole under the belly, but on our first build we couldn't press the button through it. You can still load new software with the cable while the case is closed.

Unplug the USB cable first. There are no screws and no glue.

![The two halves pulled apart, with the screen and the board inside](case/buddy/images/open.png)

1. **Check the picture first.** Hold the screen with its pins at the top and plug in the cable. If his face is upside down, type `http://` and the address from step 5 into your browser, and change **Rotate picture** under **Settings**. Then unplug the cable.
2. **Look at the two buttons** on the ESP32, and remember which one is **BOOT**. You may need it later.
3. **Peel the clear film off the glass**, if there is one.
4. **Lay the front half face down** on something soft, such as a folded towel.
5. **Lay the screen in it.** Leave its wires on. The glass goes into the round opening, and the pins point to the top, where the ears are.
6. **Hold the board to the back half with the cable.** The board slides around until the case is closed, so let the USB cable hold it. The other end of the cable stays unplugged.
   - Push the cable's plug through the hole in the back half, from the outside.
   - Turn the board so its two buttons face the feet and its pins point to the ears. Leave its wires on.
   - Slide it between the two rails and under the small finger, right up to the back wall. Push the plug into it.
7. **Tuck the wires** in loose curves into the middle, away from the USB port and the clips.
8. **Lower the back half** onto the front half. Guide the free end of the board, the one without the USB port, into the slot on the floor of the front half.
9. **Close it.** Push the back half straight on until it clicks. Go gently: the slot is narrow around the small WiFi antenna at the board's end. On one of our boards the antenna came off when the case was pressed shut.
10. **Plug the other end of the cable in.** His face appears.

To open him again, unplug the cable, put a coin in the slot under the belly and twist.

**Doesn't the plug reach the board?** The board must sit right against the back wall. If it does, try a cable with a slimmer plug.

**Do the last 2 to 3 mm stay open?** Don't force it. The board is beside its slot, or a wire is caught. Lift the back half off and try again. Look for leftover brim too.

To power him every day, use a USB port on your computer or monitor, or a phone charger.

**Does the screen rattle?** Put a bit of folded paper between the back of the screen and the ribs in the back half.

✅ **Check:** the case is closed, the face is the right way up, and it lights up when you plug it in.

<img src="docs/images/photo-terminal.jpg" width="420" alt="The closed case from the front, with a happy face on the screen">

Done! This is what he looks like when he is closed.

---

## 7. Link Claude Code

🚧 *This worked with the Claude desktop app on Windows. Nobody has tried the Mac steps on a real Mac yet. If you do, please [tell us how it went](https://github.com/Kjubikstronk/clawdmentine/issues/new).*

Clawdmentine works with the **Claude desktop app** and with Claude Code in the terminal. Do this on the computer where you use Claude. It must be on the same WiFi as Clawdmentine. Update the Claude app first, because the usage numbers need a recent version.

1. Type `http://` and the address from the screen into your browser, for example `http://192.168.1.50`. On a Mac, use Safari.
2. Find **Link Claude Code**. Your kind of computer is already chosen.
3. Check that the address in the line matches the one on the screen, then click **Copy**.
4. Open the window for commands:
   - **Windows:** press the Windows key, type `powershell` and press Enter.
   - **Mac:** press ⌘ Space, type `terminal` and press Enter.
5. Paste the line (**Ctrl V** on Windows, **⌘ V** on a Mac) and press Enter. He gets heart eyes, and the page says **Linked!**
6. Start a new session. In the Claude desktop app, open the **Code** tab, choose **Local** and pick a folder.
7. Say hi to Claude. The page now says **It works!**

**Two questions your Mac may ask:**

- **"Paste blocked"** in Terminal. Newer Macs warn about many copied commands. Check that the line is the one from your own Clawdmentine's page, then choose **Paste Anyway**.
- **May Claude find devices on your local network?** Click **Allow**. Clawdmentine is such a device, and without this he hears nothing.

<img src="docs/images/page-link.png" width="420" alt="The Link Claude Code part of the page, with the Windows and Mac buttons, the line and the Copy button">

The line looks like this, with your own address in it:

| Computer | Line |
| --- | --- |
| Windows | `irm http://ADDRESS/link.ps1 \| iex` |
| Mac | `curl -sS http://ADDRESS/link.sh \| sh` |

It adds Clawdmentine to your Claude Code settings and saves a backup of them first. It also adds a small plugin that sends your usage numbers and how full the chat is. Your prompts, code and login are never sent.

A linked laptop also tries to reach him when you are on another WiFi. It then sends the kind of each step and your usage numbers to that same address there. If you don't want that, unlink it first.

> ⚠️ The line runs a small script from your Clawdmentine. Only do this on your own home WiFi, and only with the line from your own Clawdmentine's page.

Clawdmentine only sees sessions that run **on your computer**. Normal chats and sessions over SSH or WSL can't reach it. For Claude in the cloud, such as in projects, set up your own free [cloud mailbox](mailbox/README.md) (optional).

✅ **Check:** the page says **It works!**, and he reacts when Claude starts working.

### Building more than one?

Do these steps once for each one. The line contains that Clawdmentine's own address, so two on the same WiFi don't get mixed up. Each computer can be linked to one Clawdmentine at a time.

### Changed your mind?

Run the unlink line on your computer, then start a new Claude Code session:

| Computer | Line |
| --- | --- |
| Windows | `irm "http://ADDRESS/link.ps1?remove=1" \| iex` |
| Mac | `curl -sS "http://ADDRESS/link.sh?remove=1" \| sh` |

Is he broken, or gone? This line does the same without him:

| Computer | Line |
| --- | --- |
| Windows | `& ([scriptblock]::Create((irm https://raw.githubusercontent.com/Kjubikstronk/clawdmentine/main/helper/link-windows.ps1))) -Remove` |
| Mac | `curl -sS https://raw.githubusercontent.com/Kjubikstronk/clawdmentine/main/helper/link-mac.sh \| sh -s -- --remove` |

---

## 8. Get to know him

![Four photos of him: Claude is thinking, Claude is reading, running a command, something went wrong](docs/images/photo-faces.jpg)

| | You see | It means |
| --- | --- | --- |
| <img src="docs/images/screens/idle.png" width="80" alt=""> | Looking around | Nothing is happening |
| <img src="docs/images/screens/pondering.png" width="80" alt=""> | One raised eyebrow, "Pondering" | Claude is thinking |
| <img src="docs/images/screens/working.png" width="80" alt=""> | Busy with something, such as a book, a keyboard or a magnifying glass | Claude is working. The timer shows how long this step has taken |
| <img src="docs/images/screens/needs-you.png" width="80" alt=""> | Yellow with a big "!" | **Claude is waiting for your answer** |
| <img src="docs/images/screens/done.png" width="80" alt=""> | Green with confetti | Claude is finished |
| <img src="docs/images/screens/big-one.png" width="80" alt=""> | A surprise party, "Big one done!" | A task that took 10 minutes or more is finished |
| <img src="docs/images/screens/error.png" width="80" alt=""> | Red with crossed eyes | Something went wrong |
| <img src="docs/images/screens/helpers.png" width="80" alt=""> | Tiny mandarins running around | Claude has helper agents working |
| <img src="docs/images/screens/tidying.png" width="80" alt=""> | Sweeping with a broom | Claude is shortening a long chat to make room |
| <img src="docs/images/screens/sweating.png" width="80" alt=""> | Drops of sweat | This chat is nearly full |
| <img src="docs/images/screens/limit-low.png" width="80" alt=""> | Heavy eyes and a low battery | One of your usage limits is almost used up |
| <img src="docs/images/screens/weather.png" width="80" alt=""> | The time and weather | A quiet moment. It comes and goes slowly |
| <img src="docs/images/screens/asleep.png" width="80" alt=""> | Asleep, with a moon | Nothing has happened for 10 minutes |
| <img src="docs/images/screens/usage.png" width="80" alt=""> | The usage screen | Your 5-hour and weekly limits, and how full this chat is |
| <img src="docs/images/screens/new-year.png" width="80" alt=""> | Fireworks | Happy New Year! They start 10 seconds before midnight |

The light lines on the left and right edge of his face are your 5-hour and weekly usage.

Usage numbers appear after Claude's **first reply** in a session. Until then, it is normal for them to be missing. It doesn't mean you have run out.

### Change the screen

Press the **BOOT** button to switch between the face, usage, clock and address. In the closed case, click the buttons on his page in your browser instead.

The steps below that need BOOT may not work through the hole under the belly. If a toothpick can't press it, [open the case](#6-put-it-together) with a coin.

If he is asleep, the first press only wakes him. Press again to switch.

**Lost his address?** Press BOOT until it shows.

**New WiFi?** Plug him in and wait. After 3 minutes without his old WiFi he shows the setup code, and you continue as in [step 5](#5-join-your-wifi). No button is needed. If the case is open, holding BOOT for 8 seconds is faster.

### Set the weather and make him yours

1. Type `http://` and his address into your browser, for example `http://192.168.1.50`.
2. Under **Weather**, type your city, click **Search** and pick it from the list.
3. Under **Settings**, check the time zone.
4. Under **Moods**, try out his faces or let him say something.
5. Does his screen sit a little crooked in the case? Under **Settings**, **Center him** turns and moves the picture. Lines on his screen help you while you do it.

<img src="docs/images/page-moods-weather.png" width="420" alt="The Moods and Weather parts of the page">

Your city's name and rough position go to [Open-Meteo](https://open-meteo.com/), a free weather service. If you don't pick a city, only the time and date appear.

✅ **Check:** leave him alone for about half a minute. The time glides in, with your weather.

### Give him away

1. Is a computer still linked to him? [Unlink it](#changed-your-mind) first. Skip this if you linked that computer to another Clawdmentine afterwards, because it would unlink that one too.
2. Open his page and scroll down to **Pack as a gift**. If you want to see his big entrance, click **Watch his entrance** now.
3. Click **Pack him**, then **Yes, pack him**. This deletes your WiFi, the link to your computer, your mailbox line, your city and your settings from him. It can't be undone.
4. Wait until his screen says "All packed!", then pull the plug. If it says "Not packed", plug him in again, and he tries once more.

At his new home he makes a big entrance when he is plugged in, and then shows the setup code. The big entrance plays only once, so it is best not to plug him in again before the next person does. If you have to, pull the plug within 20 seconds, and it will play again.

### Update him later, without the cable

1. Download the new [`clawdmentine.bin`](firmware/clawdmentine.bin?raw=true).
2. Open his address in your browser and scroll down to **Update**.
3. Choose the file and click **Update**.
4. He now shows a 6-digit code. Type it on his page within two minutes and click **OK**. You don't need his buttons, so this works with the case closed.
5. Keep him plugged in until he says hello again.

Your WiFi, your settings and the link to your computer stay.

✅ **Check:** the version number on the page has changed.

---

## Fix a problem

| What you see | Try this |
| --- | --- |
| The board doesn't turn on | Try a USB-A to USB-C cable. Some small boards don't work with USB-C at both ends. |
| It turns off by itself on a power bank | Many power banks switch off when so little power is used. Use a USB port on your computer or a phone charger. |
| The board isn't in the browser's list | Use Chrome or Edge. Try another USB-C cable. Then hold BOOT, tap RESET, and let go of BOOT. |
| The screen stays black | Unplug it. Check VCC and GND first, then the other five wires. Push every connector fully on. If the wires are right, do [step 3](#3-load-the-software) again and check that the address is `0x0`. |
| The screen stays black and has a BL or BLK pin | Look at the seller's page. If BL is a 3.3 V **control** pin, connect it to **3** with one more wire. If it doesn't say, ask the seller first, because some BL pins need more power than the board's pin can give. |
| The screen shows noise for more than 15 seconds, or strange colours | The static and the creepy face at his first start are a joke. If the noise stays, push every connector fully on. Shorter wires help too. The [software notes](firmware/README.md#if-something-goes-wrong) have more fixes. |
| The picture is sideways or upside down | Open its address in your browser and change **Rotate picture**. |
| It says "Can't join" | The WiFi password was probably wrong. Wait for the QR code, scan it and type the password again. |
| It can't find your WiFi | It only works with 2.4 GHz networks. Look for that setting on your router. |
| Your WiFi was off for a while | Nothing to do. He keeps his face and the clock, says "Looking for WiFi" and comes back by himself. After 10 minutes he shows the setup code, in case your WiFi has changed. |
| It doesn't react to Claude | Start a new session in the Code tab and make sure it is a **Local** one, because cloud sessions need the [cloud mailbox](mailbox/README.md). Check that both are on the same WiFi. Guest WiFi often stops devices from talking to each other. |
| It doesn't react to Claude on a Mac, but linking worked | Open **System Settings**, **Privacy & Security**, **Local Network** and turn on **Claude**. Then quit Claude and open it again. A VPN can also block it. |
| The page won't open on a Mac | Use Safari. Other browsers need to be turned on under **System Settings**, **Privacy & Security**, **Local Network**. |
| It says its address changed | Do [Link Claude Code](#7-link-claude-code) again with the new address. To stop this for good, look in your router for a setting that always gives him the same address. |
| His page doesn't open | Press BOOT until his address shows, and type it with `http://` in front. Check that your computer is on the same WiFi. |
| The loading page shows an error or stops | Unplug the board, plug it in again and start [step 3](#3-load-the-software) over. Nothing is broken. Try another cable if it happens again. |
| "Needs you!" disappears although Claude still waits | [Link your computer](#7-link-claude-code) once more. Since version 2026.12.30-6, he can then tell your Claude sessions apart. |
| He is too bright at night | Switch on **Quiet hours** under **Settings** on his page. He gets dim, and darker still while he sleeps. A faint glow stays unless the screen's BLK pin is wired to GPIO 3. |
| The case doesn't close, or a clip broke | Take off all leftover brim, check for trapped wires, and see that the board's end is in its [slot](#6-put-it-together). For a broken clip, print that half again. |
| "Needs you!" stays after you answered | After you allow a step, it can stay until that step finishes. If it is still there later, send Claude a message. That clears it. |
| The time is wrong | Open its address in your browser and pick your **Time zone** under **Settings**. |
| The weather is missing | Pick your city under **Weather** on the same page. It needs internet, and new weather comes every 15 minutes. |
| The usage numbers are missing | Send Claude one message first. They only appear on paid plans. Update the Claude app too, because they need Claude Code 2.1.287 or newer. |

Still stuck? [Open an issue](https://github.com/Kjubikstronk/clawdmentine/issues/new) and add a photo of your wiring. Keep WiFi passwords and setup codes out of the photo.

## Give him away in a little suitcase

<img src="case/suitcase/images/hero.jpg" width="560" alt="An orange suitcase, closed, and open with Clawdmentine standing inside">

He makes a lovely gift. This optional 3D-printed suitcase fits the case from this guide. It carries him and his cable, and says "I'M MOVING IN!" when you open it. The [suitcase guide](case/suitcase/README.md) has every step.

🚧 *Not fully printed yet. The door and its clasp are printed and work. The other parts have only been checked on a computer so far.*

---

## Build him, change him, gift him

Clawdmentine is free to build, with the source on GitHub. Print him, give him a new colour, teach him new tricks, or make one for a friend.

**Just don't sell him, please.** That goes for finished ones, kits, printed cases, his files and changed versions of him.

Having him on your desk at work is fine, and so is paying a print shop to print your own one.

Sharing your own version? Lovely! Say that he comes from [Clawdmentine by Kjubikstronk](https://github.com/Kjubikstronk/clawdmentine), and let others share it the same way. [Who may do what](LICENSING.md) has the details.

---

## Make it your own

| Folder | What's inside |
| --- | --- |
| [`case/buddy/`](case/buddy/) | The 3D model of the case |
| [`case/suitcase/`](case/suitcase/) | The gift suitcase |
| [`firmware/`](firmware/) | The code that runs on the board, and how to build it |
| [`helper/`](helper/) | The scripts that link Claude Code to Clawdmentine |
| [`docs/`](docs/) | Pictures for this guide, and the page for a one-click installer |

## Credits and licence

Inspired by [Clawd Mochi](https://github.com/yousifamanuel/clawd-mochi) by Yousif Amanuel. Clawdmentine uses a different screen, with its own case and code.

Made with a lot of help from Claude, Codex and Antigravity.

Copyright (c) 2026 Kjubikstronk. The code is under [PolyForm Noncommercial 1.0.0](LICENSE). The case, suitcase, drawings, animations, logo, photos and this guide are under [CC BY-NC-SA 4.0](LICENSE-CC-BY-NC-SA-4.0.txt).

Some parts come from other people and keep their own licences: the [Fredoka](firmware/licenses/Fredoka-OFL.txt) font, Project Nayuki's QR code generator, [ESP Web Tools](https://github.com/esphome/esp-web-tools) and the libraries inside his software. They are all [listed here](LICENSING.md#work-by-other-people). Weather data comes from [Open-Meteo](https://open-meteo.com/) (CC BY 4.0).

This is an unofficial fan project. It is not made, sponsored or endorsed by Anthropic. Claude and Clawd belong to Anthropic.
