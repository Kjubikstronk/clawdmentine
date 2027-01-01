"""Compiles the graphics code for this PC and saves a contact sheet and a GIF.

Usage: python preview.py OUTPUT_FOLDER [--moods] [--scout] [--moments] [--nights] [--day] [--secrets] [--all]   (needs g++, gcc and Pillow)
"""
import os, shutil, subprocess, sys, tempfile
from PIL import Image, ImageDraw

here = os.path.dirname(os.path.abspath(__file__))
fw = os.path.join(here, "../clawdmentine")
out = sys.argv[1]
os.makedirs(out, exist_ok=True)
scratch = tempfile.TemporaryDirectory()
tmp = scratch.name
exe, qr = os.path.join(tmp, "preview.exe" if os.name == "nt" else "preview"), os.path.join(tmp, "qr.o")
cc  = ["gcc"] if shutil.which("gcc") else [sys.executable, "-m", "ziglang", "cc"]
cxx = ["g++"] if shutil.which("g++") else [sys.executable, "-m", "ziglang", "c++"]
subprocess.check_call(cc + ["-O2", "-c", f"{fw}/qrcodegen.c", "-o", qr])
subprocess.check_call(cxx + ["-std=c++17", "-O2", "-Wall", "-Wextra", *([] if os.name == "nt" else ["-fsanitize=address,undefined"]), "-o", exe,
                       f"{here}/preview.cpp", qr] + [f"{fw}/{f}.cpp" for f in ("gfx", "font_data", "face", "screens", "extras", "startup", "digits_data", "nights", "nights_sky", "nights_close", "days", "days_play", "party", "night_plan", "secrets", "secrets_glass", "secrets_pocket", "secret_plan", "scout", "state")])

mask = Image.new("L", (960, 960), 0)
ImageDraw.Draw(mask).ellipse((0, 0, 959, 959), fill=255)
mask = mask.resize((240, 240), Image.LANCZOS)

def render(*modes):
    raw = subprocess.check_output([exe, *modes])
    n = 240 * 240 * 3
    assert len(raw) == n * sum(int(m.split(":")[1]) for m in modes)
    for i in range(0, len(raw), n):
        im = Image.new("RGB", (240, 240), (40, 40, 44))
        im.paste(Image.frombytes("RGB", (240, 240), raw[i:i + n]), (0, 0), mask)
        yield im

SHEET = ["idle:1:40", "prompt:1:60", "read:1:70", "ask:1:30", "done:1:45", "error:1:40", "sleep:1:40",
         "love:1:30", "wink:1:30", "angry:1:40", "surprised:1:30", "squish:1:30", "sad:1:40", "smug:1:40",
         "compact:1:60", "say:1:30", "usage:1:15", "chat:1:15", "old:1:15", "high:1:15", "nousage:1:15", "clock:1:15",
         "newyear:1:60", "newyear:1:250", "rain:1:650", "snow:1:650", "chill:1:650", "sweat:1:60", "low:1:60", "usedidle:1:60", "usedup:1:60", "usederror:1:40", "usedclock:1:15", "night-idle:1:150", "night-read:1:150", "night-ask:1:100", "night-sleep:1:250", "nowifi:1:60", "nowifisleep:1:60", "big:1:60", "helpers:1:140",
         "qr:1", "guest:1", "creds:1", "failed:1", "joining:1:30", "online:1:30", "unlinked:1:30", "update:1", "updatefailed:1", "address:1:15", "moved:1:30", "warm:1:60"]
cols = 7
rows = -(-len(SHEET) // cols)
sheet = Image.new("RGB", (cols * 256 + 16, rows * 280 + 16), (40, 40, 44))
d = ImageDraw.Draw(sheet)
for i, mode in enumerate(SHEET):
    im = next(render(mode))
    x, y = 16 + i % cols * 256, 16 + i // cols * 280
    sheet.paste(im, (x, y))
    d.text((x + 120, y + 252), mode.split(":")[0], fill=(220, 220, 220), anchor="mm")
sheet.save(f"{out}/screens.png")

def animate(name, *modes, colours=96):
    frames = [f.quantize(colours, dither=Image.Dither.NONE) for f in render(*modes)]
    frames[0].save(f"{out}/{name}.gif", save_all=True, append_images=frames[1:], duration=40, loop=0)

animate("demo", "idle:75", "prompt:65", "read:50", "edit:50", "ask:60", "tooldone:25", "done:75", "usage:40")

if "--moods" in sys.argv:
    # One GIF per mood, always the same length, so versions can be put side by side.
    animate("startup", "freed:310")
    animate("startup-short", "start:105")
    animate("idle", "idle:200:50")
    for name, mode in (("thinking", "prompt"), ("working", "tool"), ("reading", "read"), ("editing", "edit"),
                       ("running", "run"), ("searching", "search"), ("needs-you", "ask"), ("done", "done"),
                       ("error", "error"), ("asleep", "sleep"), ("tidying", "compact")):
        animate(name, "idle:10:50", f"{mode}:140")
    # The special moments. "chill" glides to the time and weather and back.
    animate("new-year", "newyear:300:25")
    animate("time-and-weather", "chill:530:480")
    for sky in ("sun", "moon", "partly", "partly-night", "cloudy", "fog", "rain", "snow", "storm"):
        animate(f"weather-{sky}", f"{sky}:75:590")
    animate("asleep-time", "chillsleep:530:480")
    # A question that waits: the minutes come after one minute, then two chats, then the reminder after an hour.
    animate("needs-you-minutes", "waited:110")
    animate("needs-you-two", "idle:10:50", "waited2:110")
    animate("still-needs-you", "still:75", "stillsleep:75")
    animate("no-news", "read:40", "silent:110")
    animate("sweating", "idle:5:50", "sweat:140")
    animate("limit-low", "low:150:20")
    animate("big-party", "idle:10:50", "big:375", colours=192)
    animate("helpers", "helpers:220")
    animate("transitions", "idle:20:50", "prompt:35", "read:35", "edit:35", "run:35", "search:35", "ask:40",
            "done:50", "error:45", "sleep:45", "idle:35")

if "--moments" in sys.argv:
    animate("needs-you", "idle:8:40", "ask:113")
    animate("needs-you-minute", "wait-58:135:25")
    animate("needs-you-twenty", "wait-1196:183:25")
    animate("needs-you-quiet", "night-idle:8:130", "night-ask:110")
    for i in range(3):
        animate(f"small-{i + 1}", "idle:6:40", f"tiny{i}:68")
    animate("normal", "idle:6:40", "regular:205")
    animate("huge", "idle:6:40", "big:375", colours=192)

if "--scout" in sys.argv:
    # The Little Scout. The end of each shows the way back to his normal face.
    for name, seconds in (("pebble", 12), ("cloud", 12), ("blossom", 12), ("umbrella", 12), ("hourglass", 12),
                          ("snail", 14), ("tea", 17), ("quick-pebble", 6), ("rain-soon", 6.5), ("snowing", 6.5),
                          ("hot", 6.5), ("cold", 6.5), ("windy", 6.5), ("first-sun", 6.5)):
        animate(f"scout-{name}", f"{name}:{int(seconds * 25)}")
    # Work cuts in: while he hops out, while he is away, and while he holds his find.
    animate("scout-cut-hop", "umbrella:15", "prompt:50")
    animate("scout-cut-away", "umbrella:75", "prompt:50")
    animate("scout-cut-find", "umbrella:200", "ask:50")

if "--nights" in sys.argv:
    # Each scene begins and ends with his normal face.
    animate("boot", "start:115", colours=192)
    for name, seconds in (("candle", 9.6), ("sheep", 14), ("flock", 12.2), ("tuckin", 10), ("wish", 14), ("stargaze", 11.5),
                          ("starfall", 11.7), ("boat", 6.4), ("stayup", 12), ("cookie", 13), ("fridge", 14.5), ("moonswing", 20),
                          ("dream", 13), ("bubble", 6.4), ("roll", 5.4), ("dawn", 11.5)):
        animate(f"night-{name}", f"{name}:{int(seconds * 25) + 25}", colours=192)

if "--day" in sys.argv:
    for name, seconds in (("phone", 13.6), ("dandelion", 14.8), ("bath", 13.8), ("toast", 11.8), ("cola", 12.6), ("loop", 13.2)):
        animate(f"day-{name}", f"{name}:{int(seconds * 25) + 25}", colours=192)

if "--secrets" in sys.argv:
    for name, seconds in (("high-tide", 15.4), ("moon-firefly", 15), ("back-of-head", 15.6), ("pocket", 13.9), ("glass-check", 14)):
        animate(f"secret-{name}", "idle:10:50", f"{name}:{int(seconds * 25) + 15}", colours=256)
    animate("secret-firefly-quiet", "night-idle:10:130", "night-moon-firefly:390", colours=192)
    # Work and a question cut in.
    animate("secret-cut", "back-of-head:20:150", "ask:45", "high-tide:20:195", "prompt:45", "pocket:20:190", "ask:45",
            "glass-check:20:160", "prompt:45", "moon-firefly:20:150", "ask:45", colours=192)

if "--all" in sys.argv:
    animate("startup", "joining:45", "online:55", "idle:44")
    animate("idle", "idle:325")
    for mode in ("prompt", "tool", "read", "edit", "run", "search", "ask", "done", "sleep", "error",
                 "love", "wink", "angry", "surprised", "squish", "sad", "smug"):
        length = 210 if mode == "done" else 115 if mode == "sleep" else 80
        animate(mode, "idle:12:28", f"{mode}:{length}", "idle:20")
    animate("pages", "idle:25", "usage:24", "clock:28", "address:26", "idle:26")
    animate("extras", "startup", "say:50", "unlinked:45", "moved:40", "idle:30")
    animate("setup", "qr:35", "guest:35", "creds:35", "failed:35")
    animate("limits", "usage:35", "high:35", "nousage:35")
    animate("transitions", "idle:20", "prompt:35", "read:35", "edit:35", "run:35", "search:35",
            "ask:40", "done:50", "error:45", "sleep:45", "idle:35")

    animate("surprise", "idle:115:450")
    animate("interrupt", "usage:24", "ask:30", "say:30", "done:50")
