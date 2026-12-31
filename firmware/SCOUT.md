# The Little Scout: how the code and the drawings fit together

The rules are in `scout.cpp`, the drawings in `extras.cpp`. In quiet hours he stays home: no trips, news or clock.

The clock's digits at rest are finished pixels in `digits_data.cpp`. After changing `icingDigit()`, make them again with `tools/make_digits.cpp`.

## What to draw, and where

Three functions in `clawdmentine/extras.cpp` (see the comments in `extras.h`). They get a `Moment` from `scout.h` and its age in milliseconds.

| Function | What it says |
|---|---|
| `sceneLength(m)` | how long the moment takes. Yours to change. |
| `scenePose(m, age)` | where his face is, how big, and which mood. y above about 330 is below the rim, out of sight. |
| `scene(m, t, w, fx, fy, roll, age, env)` | everything else: the big clock, his find, his paws, the words. |

Split them into one function per moment. Add new moods, a sideways lean or a leaf that goes with him in `face.cpp` (`face::draw` and `drawLeaf`): right now his leaf stays at the top while he is away. The face follows `scenePose` through a spring (`centerS` in `face.cpp`), so make it stiffer if a jump needs more snap.

A `Moment` has:

- `scene`: which one, such as `TRIP_UMBRELLA` or `NEWS_SNOW`
- `quick`: true for the 5 s trip on a busy day
- `look`: 0 to 5, for the blossoms (the sprout and the tiny cloud of the other trips always look the same). He starts with two and discovers a new one every five days. Make 4 and 5 special.
- `season`
- `top` and `bottom`: the words, for example `RAIN` over `16:00`. Either can be empty. They can be up to 6 letters, such as `CLOUDY`, or a temperature such as `-12°` or `104°`.

`FONT_B` is new: capitals and digits, 34 pixels, made to be read from 60 cm. Two lines fit below a raised face. One long line doesn't fit on the round screen.

## Two promises to keep

1. **Begin and end at rest.** At age 0 and at the end, `scenePose` gives `{108, 1, M_NEUTRAL}` and `scene` draws nothing.
2. **Work can cut in at any moment.** `env` then falls from 1 to 0 within 0.3 s while the age stands still. Fade everything with it. The face is brought home for you.

## When things happen (`scout.cpp`, already done)

- **Ordinary trip:** 45 quiet seconds, and 10 minutes since the last one. Words: the weather now. Without a city: the day.
- **Quick trip:** on a busy day, 5 s into a gap, an hour after the last one.
- **Umbrella:** rain later today, more than an hour away. Once per shower.
- **Hourglass:** 90% of a limit used. Once per limit window.
- **Snail:** about once a week. **Tea:** after 3 hours of Claude's work in a day, from 16:00.
- **News:** rain within an hour (not within 2 hours of the umbrella), snow, 30 °C or more, -5 °C or less, gusts from 60 km/h, and the first sun after two grey days. Each once, until it has been away for a while.
- At least 2 minutes between any two. Asleep, he gets up only for weather news, the umbrella and the hourglass, from 7:00 to 23:00.
- The slow glide to the time and weather stays, in between.
- Only if you saw 60% of it does it count as told.

## Looking at it

`python firmware/tools/preview.py OUT --scout` writes one GIF per moment (`scout-pebble`, `scout-tea`, `scout-windy` and so on), plus `scout-cut-hop`, `scout-cut-away` and `scout-cut-find`, where work cuts in. For another look, set it in `Scout::example`.
