# His nights

By day the display is his face. At night the camera often moves back for a moment, and you see all of him: a small mandarin in a big, quiet night. Then it comes back in.

Night is from 22:00 to 6:00 on his clock. Without WiFi he doesn't know the time, and nothing here happens.

| Scene | Seconds | What happens |
|---|---|---|
| **He falls asleep** | | |
| `candle` | 9.6 | he blows out his candle, at the second try |
| `sheep` | 14 | he counts sheep, and the third one stays |
| `flock` | 12.2 | sheep jump over him, and one lies down on his head |
| `tuckin` | 10 | he pulls his quilt up with his mouth and wriggles in |
| **He is awake** | | |
| `wish`, `stargaze` | 14, 11.5 | a shooting star and a wish, from far away and from close |
| `starfall` | 11.7 | a star falls on his leaf, and he flicks it back up. Also while he sleeps |
| `boat` | 6.4 | a paper boat sails past |
| `stayup` | 12 | he isn't tired. Not at all. Only from 23:00 to 4:00 |
| `cookie` | 13 | a cookie, and nobody saw it |
| **He sleeps** | | |
| `fridge` | 14.5 | caught at the fridge |
| `moonswing` | 20 | he swings in the moon and finds a blanket |
| `dream` | 13 | a small cloud with him in it |
| `bubble` | 6.4 | he breathes out a bubble with a star in it |
| `roll` | 5.4 | he turns over, all the way round |
| `dawn` | 11.5 | the stars go out. Once between 6:00 and 8:00, when quiet hours are over |

`night_plan.cpp` has a programme for four nights, picked by the date, so nothing has to be saved. Once the programme is through, `roll`, `bubble`, `fridge`, `dream`, `starfall` and `moonswing` take turns until morning. The two with sheep, the two wishes, and the cookie and the fridge never share a night. Asleep, something happens every 12 minutes in the first hour, every 20 minutes after that, and every 30 minutes in quiet hours. In quiet hours only `candle`, `tuckin`, `moonswing`, `dream`, `bubble` and `roll` play, as dim as the rest of him.

The time and weather come up every 5 minutes while he is awake at night, and every 15 minutes while he sleeps. Ordinary trips are for the day. Weather news, the umbrella and the hourglass still come. New Year's fireworks go first.

**No hands.** He has none by day either, and they never looked right. He has a mouth, a leaf, and he can roll.

## His day

From 6:00 to 22:00 `nights::DayPlan` picks. Awake, he needs one quiet minute, and there are at least 12 minutes between two scenes. The same one comes back after 45 minutes at the earliest, and the one that has been away for longest comes first. If work cuts one off, it may come again after 15 minutes.

| Scene | Seconds | When | What happens |
|---|---|---|---|
| `toast` | 11.8 | 7:00 to 11:00 | the toast flies off, and he catches it |
| `loop` | 13.2 | 7:00 to 19:00 | he rolls along the rim, twice round |
| `cola` | 12.6 | 11:00 to 22:00 | one tiny burp with two bubbles, and it makes him giggle |
| `phone` | 13.6 | 13:00 to 18:00 | bored, until something is funny |
| `bath` | 13.8 | 19:00 to 22:00 | beware of the leaf |
| `dandelion` | 14.8 | at the real sunset, once | he blows on a dandelion |

When he sleeps by day, something happens every 10 minutes: he wakes up for one of these, and next time it's something in his sleep (`bubble`, `fridge`, `dream`, `roll`, `flock`, `moonswing`). In between, "Finished, ready for you" is on the screen. In quiet hours after 6:00 only the dark ones come, every 30 minutes.

The cola can has its own label. Keep it that way: no names, logos or patterns of real brands.

## How it works

- `face::draw` paints him as always, in full size. `gfx::place` then shrinks that picture inside the same frame buffer, and paints the night around him. It can also turn him like a real ball (`yaw`). So every mood and every `face::Act` works in small too.
- In `nights.cpp` (candle, sheep, moon, fridge, wish) all places are written as seen from far away, on 240 x 240. `cam` turns them into the real ones. `far` is 0 when his face fills the display and 1 when you see everything.
- `nights_sky.cpp` (star, flock, roll, dawn) and `days_play.cpp` (toast, cola, loop) use `face::body` instead: one frame of him as a whole ball, squashed and turned, with something else around him. `nights_close.cpp` has the scenes where he stays close.
- **Begin and end close to him, at rest:** `far` must be 0 at the start and the end.
- **Work can cut in at any moment.** `env` falls to 0 within 0.22 s, the camera rushes in, and he drops everything. "Needs you!" doesn't wait at all.
- `nights::Plan` decides when. `tests/test_nights.cpp` plays whole nights, cuts into every scene, and checks that nothing flashes.

## Looking at it

`python firmware/tools/preview.py OUT --nights` and `--day` make the GIFs. On a real one, open `/api/mood?m=sheep` the way the web page tries his moods, with the names from the table.
