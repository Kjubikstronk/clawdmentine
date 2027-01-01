# Belly Button: his case

A rounder, slimmer case, with a chip that clicks in and out. The [build guide](../../README.md) uses this one.

<img src="images/photo-front.jpg" width="400" alt="Him from the front, with a face on his screen"> <img src="images/photo-back.jpg" width="400" alt="Him from behind, with the cable plugged in">

*A real print. The coin slot at his side is a little narrower in the files here. What else is not tested yet is [listed below](#not-tested).*

![Front, back, side and from below](images/all-sides.jpg)

## Print it

Open [`print/belly-button.3mf`](print/belly-button.3mf). It has everything on one plate, turned the right way: the front half and the back half. For the A1 mini, [`print/belly-button-a1-mini.3mf`](print/belly-button-a1-mini.3mf) is the same plate from Bambu Studio, with all the settings below already in it.

| Setting | Use |
|---|---|
| Printer, material | Bambu Lab A1 mini, 0.4 mm nozzle, PLA |
| Layer height | 0.16 mm |
| Walls | 3 |
| Infill | 10%, gyroid |
| Supports | **off** |
| Brim | **none** ("No-brim", not "Auto"). It leaves an edge around his face. If a corner lifts, use a 5 mm outer brim |
| Outer wall speed | 40 mm/s |
| Shortest time per layer | 12 seconds |
| Auto-orient, auto-arrange | **don't use them.** The thin latches and clips must bend from side to side on the plate, not front to back |

It takes **about 41 g** and about 4 and a half hours. Both numbers come from PrusaSlicer, so Bambu Studio will show something a little different.

Need only a new back? Print [`print/back-half-only.3mf`](print/back-half-only.3mf), about 17 g and a bit over 2 hours.

**Taking the back off the plate:** let the plate cool down completely, take it off the printer and bend it until the back pops loose. Hold the back at its low outer edge. Never pull at the tall clips or ribs, they snap sideways between their layers.

If the slicer warns about long bridges, you can ignore it.

## First try, with a spare chip

Do this before your good chip goes in. No wires, no power.

1. Slide the spare chip in (step 4 below). Both latches should click with light finger pressure.
2. Turn the front half over. The chip must stay in.
3. Look at the far end: the space around the antenna's place must be free of plastic threads.
4. Take it out again and look at the latches. If one is cracked, or turned white at its foot, stop there.

## Put it together

![All parts](images/parts.jpg)

Never push on the chip's far end, away from USB. The small antenna sits there.

1. Lay the front half face down on a soft cloth.
2. Push the wires onto the screen and the chip. Plug in the USB cable and check that he works. Unplug it again.
3. Lay the screen into its seat, with its pins at the top (the side with the ears).
4. Hold the chip by its USB end, with its two small buttons toward the belly. Let it slide straight down between the two latches until both click. **If it doesn't go down with light finger pressure, take it out and look. Don't push harder.**
5. Push a wooden toothpick straight into each of the two holes in his belly. You should feel a small click.
6. Bend the cables down at the screen's plugs. Gather what is left over into a loose ring in the **middle** of the case, behind the screen. Keep the four corners and the two side walls free, because ribs and clips go there. No cable may go under the far end of the chip, where the antenna is. Short 10 cm cables make this step easy, 20 cm ones should fit too.
7. Put the lid on and press both sides until they click. The chip is already locked, so closing doesn't move it. **If it stops early, don't force it. Open it and look for a cable in a corner.**

To open him: twist a coin in the slot behind either arm. To take the chip out: push both latches apart and pull at the metal USB socket.

## The two holes in his belly

![The two toothpick holes](images/holes.jpg)

Look at him from the front. The hole on the **right** is BOOT, the hole on the **left** is RESET. The buttons are about 7.5 mm deep. Use wood, not a needle: metal could touch the chip's contacts.

To load firmware by hand, hold BOOT while you plug in the cable.

## Sizes

He is 34 mm deep, 74.3 wide and 70.9 high on the desk. His first case is 40, 83 and 71.8.

![Cut open](images/cuts.png)

- Around the antenna, 11 mm in width, 3 in depth and 3 in height are free. The antenna is 5.3 mm away from the screen's circuit board (first case: about 9).
- The chip stops only at its bare edge, more than 5.5 mm from the middle.
- Chip boards from 22.4 to 23.0 mm long and 0.8 to 1.3 mm thick fit.
- The cables have 10.6 mm to bend behind the screen's plugs (first case: 14.6).
- A USB plug goes 4.8 mm into the back before it clicks into the chip.

## Checked in the 3D model

The full result is in [`source/check-result.txt`](source/check-result.txt).

- No part runs into another: closed, while the chip slides in, and while the lid comes down.
- With a crooked board (0.6 mm sideways, 1.5 mm too high or too low), the antenna touches nothing of the case on its whole way in.
- With the case open, the chip is held on all sides, with 0.2 to 0.35 mm of play.
- The lid never touches the chip or the screen while closing. The clips start to press 4.75 mm before it is shut (first case: 8).
- A 2 mm toothpick goes straight up to BOOT anywhere from 7.5 to 9 mm from the USB edge and 1.9 to 3.3 mm from the middle, and to RESET from 2.7 to 3.5 mm.
- A plug body of 12.35 x 6.5 mm (the biggest the USB-C standard allows) and a fat one of 14.4 x 8.6 mm both fit.

## How far the latches bend

Each latch bends 1.2 mm when the chip clicks in, or 1.5 if the chip is pushed to one side. They are printed standing up, so bending pulls the layers apart, which is PLA's weakest direction. Two ways of calculating ([`source/latch_strain.py`](source/latch_strain.py)) agree within about 5%:

| | Latch, 1.6 to 1.2 mm thick |
|---|---|
| Stretch, chip in the middle | 0.54% |
| Stretch, chip pushed to one side | 0.67% |
| Force to push one latch aside | about 2 N |

One [study](https://hull-repository.worktribe.com/OutputFile/4511736) measured PLA breaking across its layers at 1.3 to 3.8%. [Bambu's data sheet](https://cdn.shopify.com/s/files/1/0380/5149/files/Bambu_PLA_Basic_Technical_Data_Sheet.pdf) gives 7.5% for its PLA Basic. So even the lowest value is about twice what the latches need. This only holds if the layers stick well: print with dry filament, and don't raise the fan or lower the nozzle temperature. The two clips of the lid stretch 0.69%. Their foot is 2.3 mm thick.

## Not tested

- **This exact file.** A version just before it was printed and clicks shut over long cables with real parts, after the two lower ribs of the back were cut shorter by hand. Here they are already shorter. The two toothpick holes, a narrower coin slot and a little more room beside the latches are new and not printed yet.
- **The front without a brim.** The printed fronts had a 5 mm brim. It lies on more than 20 cm² of flat plastic, so it should hold on a clean plate.
- **The latches after many uses.** They clicked well with a real chip, see also "How far the latches bend".
- **WiFi.** Not tested in the closed case with an undamaged antenna yet. The antenna is closer to the screen's board than in the first case. Check his signal before and after you close him.
- **The two toothpick holes.** They are checked in the 3D model only. The places of BOOT and RESET come from a photo of the real board.
- **The height of the antenna with its solder.** 1.5 mm is a guess, and there is room for 3.
- **The slicer was PrusaSlicer**, not Bambu Studio.

He tips a little easier than the first case: backward at about 25 degrees (28) and forward at about 28 (32), without a cable.

The gift suitcase in [`../suitcase/`](../suitcase/) is made for the first case. He would need a new one.

## Files

- `print/`: the plate as 3MF, and every part as STL, already turned for printing.
- `model/`: every part in its place inside him, with the bought parts as solid blocks.
- `source/belly.py`: the model. All sizes to change are at the top. `source/skin.py` is his outer shape.
- `source/check.py`, `latch_strain.py`, `render.py`, `cuts.py`: the checks and the pictures.

To change something: `pip install numpy scipy scikit-image trimesh manifold3d shapely rtree networkx lxml`, change `belly.py` or `skin.py`, then run `python belly.py` and `python check.py`. It must end with `CLASHES: 0`.
