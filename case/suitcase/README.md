# The "Moving In" suitcase

A little suitcase for a finished Clawdmentine. You can carry him around in it, or give him away as **a gift**. Open the front like a door, and it says "I'M MOVING IN!"

![Closed, and open with him inside](images/hero.jpg)

> 🚧 **Not fully printed yet.** The door, clasp and size are printed and work. The hinge pin, name plate, case, handle and heart wall have only been checked on a computer so far. Print the small file first.

No screws, no magnets. Six parts, your hands, and a little thin double-sided tape for the name plate.

**It is an optional extra.** He works just as well without it.

It fits the [case from the main guide](../buddy/README.md), versions 7 and 8 in `case/buddy/`. It isn't made for any other case. Closed, it is about 106 mm wide, 83 mm deep and 108 mm tall with the handle.

---

## 1. What to print, in this order

| File | What's in it | Filament | Print it? |
| --- | --- | --- | --- |
| [`1-pin-and-name-plate`](print/1-pin-and-name-plate.3mf?raw=true) | Hinge pin and name plate | 7 g | **First.** If they're good, they are the final parts |
| [`2-case-and-handle`](print/2-case-and-handle.3mf?raw=true) | Case and handle | 108 g | After file 1 looks good |
| [`3-heart-wall`](print/3-heart-wall.3mf?raw=true) | The wall with the heart | 11 g | Yes |
| [`4-door`](print/4-door.3mf?raw=true) | The door | 34 g | Yes |

The grams include the brim. That is about 160 g in all.

![The hinge pin and the name plate](images/new-parts.jpg)

### Settings

Bambu Lab A1 mini (180 × 180 mm). Check these after opening each file:

| Setting | Value |
| --- | --- |
| Filament, nozzle | PLA, 0.4 mm |
| Layer height | 0.2 mm |
| Walls | 3, but 4 for the handle and the hinge pin |
| Infill | 15%, but 30% for the handle and 100% for the hinge pin |
| Supports | Off |
| Brim | Outer brim, 8 mm. It fits on the plate in every file |
| Auto-orient and auto-arrange | **Don't use them.** Everything already lies the right way |

**Optional:** want the letters in another colour? Add a filament change at 1.2 mm, where the letters start. That works for the name plate only, so print it without the pin.

### Check the small print first

1. ✅ The head and both halves of the pin's split tip are whole.
2. ✅ You can read every word on the name plate.

**Something is off?** Don't print file 2 yet. [Open an issue](https://github.com/Kjubikstronk/clawdmentine/issues/new) with a photo.

---

## 2. Put it together

Break off all brims first, also inside the grooves on top of the case and around the feet of the handle.

**1. Name plate.** Put two strips of thin double-sided tape on its flat back. The small notches in its edge line up with the strap lines on the door. Press it on. It covers the text on the door completely. A few small drops of glue work too, but then it stays on for good.

![The name plate on the closed suitcase](images/plate.jpg)

**2. Heart wall.** Lay the case on its back, so that you look into it from above. Hold the wall with the heart the right way up. The wide dip goes to the side with the grooves for the handle. Push it straight down until it sits behind the two small bumps. On the day you pack him, the cable goes in first.

![The heart wall goes straight down into the case](images/wall.jpg)

**3. Handle.** Stand the case on its feet. Slide the handle into the two grooves from the front, with the arch at the back, until it stops.

![The handle slides in from the front](images/handle.jpg)

**4. Door and pin.** Hold the door half open, with its hinge ring between the two rings of the case. Push the pin in from above, with the flat side of its head to the front, until the head sits in its pocket. The split tip snaps out below the hinge and holds it.

![The head of the pin (yellow here) sits inside the top ring](images/hinge.jpg)

To take the pin out, push its tip up from below and pull it out at the top.

**5. Close it.** Swing the door shut until the clasp clicks. The closed door also keeps the handle from sliding out.

> **Always close the door before you lift the suitcase by its handle.** While the door is open, the handle can slide out.

---

## 3. Pack him

1. Unplug him. Open the door and lay the suitcase on its back.
2. Hook a finger into the heart and pull the heart wall out.
3. Wind up the USB cable. The coil must be no bigger than about 80 × 65 mm and 20 mm thick. Lay it in.
4. Push the heart wall back in, over the cable.
5. Want to add a card? A postcard-size sheet (105 × 148 mm) of normal paper fits if you fold it twice. Lay it on the heart wall.
6. Lower him in with his back first and his face looking at you. The small rail goes between his feet.
7. Close the door until it clicks, and stand the suitcase up.

![First the card, then the buddy](images/buddy.jpg)

**Taking him out:** open the door and pull him forward by his sides. If he sits tight, push a finger through the heart in the back, past the cable, and nudge him out.

![Push through the heart in the back to get him out](images/push.jpg)

✅ **Check:** the door closes without force. If it doesn't, the cable is too thick or the card isn't flat.

---

## What has been checked

On a computer: all parts are closed meshes, nothing collides while the door swings from 0 to 170 degrees, and all four files slice in PrusaSlicer. On a real printer: only the door with its clasp.

## Change it

The model is in [`source`](source), as Partdown text with every size. The pin, the name plate and the hole in the case were made with [`build_final_parts.py`](source/build_final_parts.py), which is the exact source for those three. `case.part.txt` and `pin.part.txt` were updated by hand to match, but not compiled again.

Some pictures were made before the name plate existed, so it is missing there.
