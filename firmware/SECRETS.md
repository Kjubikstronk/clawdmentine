# His secrets

Very rare moments. Spoilers below!

| Name | What happens | When |
|---|---|---|
| `high-tide` | The full moon pulls his juice up into a hill, until it gives the moon a kiss | Once in the evening of a real full moon, 18:00 to midnight |
| `moon-firefly` | A firefly lands on his leaf, and three friends come | Up to three times in the same night, after the tide. From 22:00, or in quiet hours, also without it |
| `back-of-head` | He turns round, and there is somebody else on the back | Halloween, up to twice |
| `pocket` | A ghost lives in a pocket in his peel | Halloween, up to twice |
| `glass-check` | He knocks on the glass: "Still there?" | One day in 45, by day |

## The rules

- `secret_plan.cpp` decides. It only needs the date, so nothing is saved. Without the time from the WiFi nothing plays.
- **The moon is the real one.** The time of the full moon is worked out with the biggest corrections from Meeus, *Astronomical Algorithms*. Against an astronomy library it was never more than 7 minutes off in 300 full moons. A full moon belongs to the one night whose midnight is within 12 hours of it. If the sunset is known, the moon ones wait for it, because a full moon rises when the sun goes down.
- On Halloween the pocket and the back of his head take turns, from 15:00, with 45 minutes in between.
- He has to be left alone for 45 seconds first. After a secret there are at least 45 minutes until the next one.
- "Needs you!" is there in the very first picture. Work gets his face back within 0.3 s. A secret that was cut off can come again after 5 minutes, but after three cuts it stays away for that day.
- In quiet hours only the fireflies come, dimmed. They may also wake him up for a moment. All the others need him awake.

## Trying them

- On him: `/api/mood?m=high-tide` at his address, or any other name from the table.
- On a computer: `python firmware/tools/preview.py OUT --secrets`

## Drawing

`secrets::pose` runs before `face::draw` and `secrets::draw` after it. `env` is 1 all the way through and falls to 0 when work cuts in. `secrets.cpp` has the tide and the back of his head, `secrets_glass.cpp` the glass check and the fireflies, `secrets_pocket.cpp` the pocket. A secret starts and ends with his normal face: `{108, 1, M_NEUTRAL}`.
