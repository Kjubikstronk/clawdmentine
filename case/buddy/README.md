# Clawdmentine buddy case

**Version 8 is the one to print. It is version 7 with the Miodroid Robotics logo sunk into the back. Version 7 is printed, assembled and running. The logo itself hasn't been printed yet.**

A rounded block with two ear bumps, little arms, chunky feet and a slight backward lean. Two printed parts snap together at a seam around the waist. No screws, glue or supports. The leaf stays on the screen.

See it from all sides in [`images/`](images/), or open the 3MF or STL files in `print/`.

![The back with the sunk-in logo](images/back-logo.png)

## Files

| File | What it is |
|---|---|
| `print/clawdmentine-buddy-8.3mf` | **print this one:** both halves laid out for the Bambu Lab A1 mini (73 x 156 mm of the 180 x 180 mm plate, 35 mm tall), about 50 g of PLA |
| `print/front-half.stl`, `print/back-half-8.stl` | the same halves, already turned the right way: front half face down, back half on its back. Keep them turned as they are, see "Print direction" |
| `print/clawdmentine-buddy-7.3mf`, `print/back-half-7.stl` | version 7: the same case without the logo |
| `snap-test/click-test-3.3mf` | small test print, about 9 g: a closed box with two of the case's clips. Print it first if your printer or filament is different |
| `screen-ring/screen-ring.3mf` | the part of the face around the screen, about 2.5 g, to try the real screen in |
| `images/` | renders |
| `source/skin.py` | makes the soft outer shape. Plain Python, anyone can run and change it |
| `source/logo.py` | sinks `source/print-case-back.svg` into the back and makes `source/skin-back-logo.stl`. Use your own SVG to change the logo, or use `skin-back.stl` to leave it out |
| `source/turn-for-printing.py` | turns the exported parts a quarter on the plate (put the exported files next to it) |
| `source/front.part.txt`, `source/back.part.txt` | everything that has to fit: screen seat, ESP32 holder, clips, USB hole. Written in Partdown, built with 3D Builds on claude.ai |

There is no STEP file, because the soft outer shape is a mesh.

## How the shape makes it printable

- **The front and back are flat, and the feet end level with the face.** Each half prints lying on that flat side, so nothing may stick out past it. Bulging feet would need supports.
- **The fronts of the arms and ears** slope at 45 degrees. That is the steepest slope that prints cleanly without support.
- **The latches print upright** and are about 23 mm long so they bend gently.
- **Also there:** cooling slots in the back, two toothpick holes in the belly for BOOT and RESET, and a coin slot at the seam under the belly.

## Sizes to change after the fit test

All in `source/front.part.txt`, and the back half follows them.

| Size | Now | Change it when |
|---|---|---|
| `glass_d` | 35.6 mm | the round glass is bigger or smaller |
| `glass_gap` | 0.9 mm in total | the glass is tight or rattles |
| `esp_w` | 18 mm | the ESP32 is wider or narrower |
| `esp_gap` | 0.6 mm in total | the ESP32 is tight between its rails |
| `esp_l` | 22.7 mm | the ESP32 is longer or shorter |
| `esp_slide` | 0.3 mm | the ESP32 can still slide forward, or the halves don't close because it is too long |
| `esp_slot` | 1.7 mm | the ESP32's front edge doesn't enter its slot |
| `lean` | 7 degrees | it should look up more or less |

`hook` in `source/front.part.txt` (1.0 mm, from 0.5 to 1.1) sets how firmly the clips hold. In `source/back.part.txt`: `play` (0.25 mm at the seam and clips) `reach` (30.95 mm, length of the ribs behind the screen; longer if the screen rattles, shorter if the halves do not close), `plug_w` and `plug_h` (15 x 9.2 mm opening for the cable's plug).

## Putting it together

The [main guide](../../README.md#6-put-it-together) has the same steps with more help.

1. Push the jumper wires onto the screen's pins and the ESP32, with USB unplugged from power. Test that everything works.
2. Lay the front half face down on a soft cloth. Put the screen in, glass in the round seat, pins at the top.
3. Slide the ESP32 into the back half, buttons toward the feet, under the small finger. Push a USB-C cable through the hole into it. The other end stays unplugged. The plug now holds the chip in place.
4. Lower the back half straight down. Guide the chip's free edge into the slot in the front half, keep the wires away from the clips, ribs and seam, and press until the clips click. If the last 2 to 3 mm don't close, don't force it: look for a caught wire or a chip beside its slot.
5. To open it, twist a coin in the slot under the belly.

## Checked by calculation

- The parts don't overlap. The ribs end 0.2 mm behind the screen's board. If the screen rattles, put a bit of folded paper or tape on the rib ends.
- Neither half needs supports. No outside slope is steeper than about 52 degrees from upright. The longest bridge is 14 mm, over the USB opening.
- Both meshes are watertight.
- Changing each fit size a little still builds without overlaps.
- It weighs about 65 g with its boards. It would have to tilt about 28 degrees to fall backward and 32 to fall forward, not counting the cable's pull.
- A straight USB plug sticking out 35 mm clears the desk by about 2.7 mm.
- The clips stretch by about 0.8% when they click in, by a hand formula. The three clips have almost twice the total width of the two in click test 3, so the case should hold a bit less than twice as hard.

- The wall around the inside is at least 1.6 mm, except for the thin places meant to be thin (screen lip, USB shoulder, slot).

## Print direction

The clips stand about 23 mm tall and the ribs 30 mm. The files are turned so that the bed's back-and-forth movement pushes on their wide sides. Don't use auto-orient, and don't turn the back half by 90 degrees. Use a brim.

## Why some things are the way they are

- **Logo on the back:** 44 x 9 mm, sunk in 0.6 mm (3 layers). That side lies on the print plate, so a raised logo isn't possible. If small parts of it smear in the first layer, wash the plate. The finest gaps are about 0.9 mm.
- **USB opening:** 15 x 9.2 mm straight through the wall, so that thick plugs fit.
- **Clips:** the hooks are 1.0 mm deep and the clips 2.0 mm thick. Hooks of 0.65 mm closed without a click and came apart easily.
- **Ribs behind the screen** don't bend, so their length has to match the real screen. It measured 3.33 mm thick with its foil on.
- **Pocket for the 8 solder tips** above the glass: 21.6 x 5.4 mm, for tips up to 2.6 mm tall.
- **A 0.6 mm gap behind the clips**, so that they can't fuse to the wall while printing.
- **No ledges under the ESP32,** because the solder joints of its pins sit there.

## Known, for a later version

- The chip doesn't stay in place until the case is closed.
- BOOT is hard to press through the belly hole, because the hole is about 1.3 mm off.
- **The slot for the chip's front edge is narrow around the WiFi antenna.** On one board the antenna came off when the case was pressed shut. Lower the back half straight down, and stop if you feel resistance.

Want to change something? Change `skin.py` or the `.part.txt` files, not only the STL or 3MF, because the next export would undo that.
