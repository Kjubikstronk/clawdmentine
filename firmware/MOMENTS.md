# Special moments

All of these moments work. Change anything about the look, the acting and the timing inside a moment, as long as the feeling below comes across.

## Where to draw

- `clawdmentine/extras.cpp`: one function per moment. Redraw freely. Keep the names, the inputs and the meaning of `env` from `extras.h` (0 = gone, 1 = fully there; it already fades for you).
- `clawdmentine/face.cpp`: for the acting, such as a new pose or a better night colour. `face::night()` and `face::lookAt()` are there for you.
- `clawdmentine/screens.cpp` decides when a moment shows and where the face goes. Leave its rules alone. The face positions and sizes in `drawFace` (`cy` and `scale`) may be tuned.
- Please leave `state.cpp`, `net.cpp`, `web_page.h`, `helper/` and `clawdmentine.bin` alone. They hold the rules and the network code.

## The moments, most important first

### 1. New Year's Eve fireworks (`newYear`)
**Feeling:** the best ten seconds of his year.
- **Start:** Dec 31, 23:59:50 local time. The orange ball turns into a night sky over about a second. He looks up. Numbers count 10 to 1, one beat each, and he gets more excited.
- **Midnight:** a big first burst, the new year appears, he laughs and jumps. For one minute there are many colourful rockets, reflected on him if possible. Then two calmer minutes.
- **End:** the last sparks fall and the night fades back to orange. If you start work after the first minute, work wins. "Needs you!" always wins.
- **Watch out:** the bursts are the hero, so keep them big, varied and off the year and the eyes.

### 2. Slow glide to the time and weather (`timeAndWeather`)
**Feeling:** calm. He quietly makes room and looks up at the time, like someone checking a clock on the wall.
- **Start:** after 20 quiet seconds, also while he sleeps. It takes 2.8 seconds: he sinks and gets smaller until he peeks in from the bottom, the time settles in from above, then the weather and temperature drift in. Nothing pops.
- **Stay:** about 14 seconds. The weather is alive: sun, moon, sun and clouds, clouds, fog, rain, snow, storm. He wears sunglasses when it is sunny and at least 18 °C, and a scarf below 10 °C or in snow (`weatherWear`). The scarf is a rare moment: he wears it for one clock, then not again for at least 30 minutes (`SCARF_EVERY`). Lovely extra: he watches a snowflake.
- **End:** the same way back in 2.8 seconds, then about 45 seconds of just him. If something happens, he is back in about a third of a second.
- **Watch out:** the time must be readable from across the room. Without a city there is no weather, and the date shows instead. While he sleeps the ball is dark, so `dusk` is true.

### 3. Sweating, the chat is nearly full (`sweat`)
**Feeling:** brave but nervous. Funny, never suffering.
- From 85% full, while thinking, working or idle. `how` goes from 0 to 1 at 100%.
- It lies on top of every working prop, so keep it small and near the forehead. Nervous eyes or a wobbly smile are welcome.

### 4. Sleepy, the usage limit is almost used up (`limitLow`)
**Feeling:** a toy with a low battery. Heavy lids, a yawn, catching himself before he nods off.
- From 90% used, only when nothing else happens. The caption shows when the limit is fresh again.
- **Watch out:** it must look different from really being asleep. It has its own mood, `M_DROWSY`.

### 5. Big happy dance after a long task (`bigDance`)
**Feeling:** "We did it!" Much bigger than the normal "All done!".
- After 10 minutes or more of real work. Lasts 16 seconds instead of 8. The normal celebration plays first, with this on top.
- It needs real dance moves with a clear beat: sway, spin, hop, pose. `face::dance()` does the steps and the paws.

### 6. Helper mandarins (`helpers`)
**Feeling:** tiny busy colleagues, proud to help him.
- One for each helper agent that is running, up to four. They walk in from the rim, bustle about, and walk out when finished. `shown` glides, so 1.5 means that the second is halfway in.
- They are about 20 pixels wide, so a round body, a leaf and two eyes is enough. Keep them off the timer, the eyes and the props.

### 7. Tidying up a long chat (`tidy`)
**Feeling:** happily sweeping the floor. Lasts from a few seconds to a few minutes, so it must loop well. He holds a long broom with both paws and his eyes follow it (`tidyPose`). Three sweeps push the scraps into a pile, the pile goes up in sparkles, he hops, and new scraps drop in: 5.25 seconds, then again.

## Limits of the board

- 240 x 240 pixels on a round 1.28" screen. Keep faces, text and numbers at least 12 pixels from the edge.
- One slow core. A frame should stay under 33 ms. Estimates on average: fireworks 36, time and weather 22, big dance 36, tidying 25 ms. While working: writing 34, searching 32, reading 29. Sweating adds about 1 ms and helpers about 5 ms.
- Expensive: large see-through shapes, big overlapping circles, shading per pixel. Cheap: small solid shapes and lines. A burst of 12 to 20 small dots costs little.
- No pictures, only drawing code. No `delay()`. Use whole-number time like `phase(now, period)`.
- Text can use Latin letters in two small sizes. The two large sizes only have digits.

## Looking at it

`python firmware/tools/preview.py OUT --moods` writes one GIF per moment: `new-year`, `time-and-weather`, `asleep-time`, `weather-*`, `sweating`, `limit-low`, `big-dance`, `helpers`, `tidying`. A preview doesn't show the real speed, so say what you could not measure.
