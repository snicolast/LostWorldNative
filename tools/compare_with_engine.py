"""Draws a snapshot with LostWorld.exe and with NicoEngine and says how far
apart the two pictures are, effect by effect.

The game's renderer is to give way to the engine's (the engine's
docs/SHARED_RENDERER.md, part 3): a player must see no change. This tells
where the two still differ. Each snapshot (F9 in the game: out/snap) is drawn
with every effect off (the case "plain"), then with one effect on at a time,
then with all of them as the game starts with ("full"), then with all but
one ("full_no_bloom", ...). A case that differs where "plain" does not names
the effect to look at; where "full" differs more than the effects do one by
one, the "full_no_" case that comes nearest names one of those at fault. Two cases more draw the
game against itself ("self_plain", "self_full"): how far apart two runs of
the same program are, which is as near as the engine can be asked to come.
The "_fronts" cases have the engine cast its shadows and trace its rays with
the game's casters alone, the polygons turned towards the camera (the engine
adds those turned away): nearer than the case without, that is the difference.

With --shared LostWorldShared.exe the other picture is not the engine's but
this game's own program built with the engine's renderer (build.bat with
LW_SHARED_RENDERER=1, docs/NICOENGINE.md): the same command line for both,
the same cases, no NicoEngine.exe needed.

Usage, from the game's folder:
    python tools/compare_with_engine.py --engine D:\\NicoEngine\\NicoEngine.exe out\\snap\\snap_1234.bin [more.bin ...]
    python tools/compare_with_engine.py --engine ... --cases plain,bloom,full out\\snap\\snap_1234.bin
    python tools/compare_with_engine.py --shared LostWorldShared.exe out\\snap\\snap_1234.bin

--engine may be left out where NICO_ENGINE names NicoEngine.exe. The pictures
(PNG: the game's, the engine's and their difference, eight times as bright)
go to out/compare/<snapshot>/, and the numbers to out/compare/report.txt:
the table, and under it a map of each case that says where in the picture
the two differ. The pictures hold data of the ROM: they are for your own
use. The report is numbers alone.

Needs nothing but Python. Each run opens a window for a second or two.
"""
import argparse
import itertools
import operator
import os
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from tilegen_view import write_png  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# What both are told whatever the case: MSAA 4x, 8 anisotropic taps, a 16:9
# picture at its full size, the game's frames as they are. (--aim: the gun
# held still, so that no crosshair is drawn where the mouse happens to be)
GAME_ALWAYS = ["--no-menu", "--aa", "msaa", "--msaa", "4", "--aniso", "8", "--aspect", "16:9", "--scale", "1",
               "--gamma", "1", "--light-gain", "1", "--no-interp", "--aim", "128,128"]
ENGINE_ALWAYS = ["--msaa", "4", "--aspect", "16:9", "--frames", "60"]
# (the engine's effects the game's renderer has not: always off)
ENGINE_SETS_ALWAYS = {"texture_filtering": 3, "render_scale": 100, "fx_gamma": 100, "fx_weather": 0, "fx_fxaa": 0,
                      "fx_car_probes": 0, "fx_car_shadows": 0, "fx_reflections": 0, "fx_bounced_light": 0}

# An effect: the game's options that turn it off (on is how the game starts),
# and the engine's settings off and on (--set, as its settings' file has them)
EFFECTS = {
    "bloom":      (["--no-bloom"],          {"fx_bloom": 0},                    {"fx_bloom": 2}),
    "ao":         (["--no-ao"],             {"fx_occlusion": 0},                {"fx_occlusion": 1}),
    "haze":       (["--no-haze"],           {"fx_haze": 0},                     {"fx_haze": 1}),
    "saturation": (["--saturation", "1"],   {"fx_saturation": 100},             {"fx_saturation": 80}),
    "sky":        (["--sky", "original"],   {"sky": 0, "fx_night_sky": 0},      {"sky": 1, "fx_night_sky": 1}),
    "sun":        (["--no-sun"],            {"fx_sun": 0},                      {"fx_sun": 1}),
    "shadows":    (["--no-shadows"],        {"fx_shadows": 0},                  {"fx_shadows": 1}),
    "shafts":     (["--no-shafts"],         {"fx_shafts": 0},                   {"fx_shafts": 1}),
    "soft":       (["--no-soft"],           {"fx_soft_particles": 0},           {"fx_soft_particles": 1}),
    "lightning":  (["--no-lightning"],      {"fx_lightning": 0},                {"fx_lightning": 1}),
    "rain":       (["--rain", "off"],       {"fx_rain": 0},                     {"fx_rain": 2}),
    "hdr":        (["--no-hdr"],            {"fx_hdr": 0},                      {"fx_hdr": 1}),
    "rim":        (["--no-rim"],            {"fx_rim": 0},                      {"fx_rim": 1}),
    "sharpen":    (["--no-sharpen"],        {"fx_sharpen": 0},                  {"fx_sharpen": 1}),
    "torch":      (["--torch", "original"], {"fx_torch": 0},                    {"fx_torch": 1}),
}
# Ray tracing is a level, not a switch: the game's option and the engine's value
RAY_TRACING = {0: ["--no-rt"], 1: ["--rt", "shadows"], 2: ["--rt", "ao"]}

# A case: the effects on in it, and the ray tracing's level. One effect at a
# time, with what it needs to be seen (the sun and the shafts want the drawn
# sky; traced shadows want shadows, traced occlusion wants both)
CASES = {
    "plain":      ([], 0),
    "bloom":      (["bloom"], 0),
    "ao":         (["ao"], 0),
    "haze":       (["haze"], 0),
    "saturation": (["saturation"], 0),
    "sky":        (["sky"], 0),
    "sun":        (["sky", "sun"], 0),
    "shadows":    (["shadows"], 0),
    "rt_shadows": (["shadows"], 1),
    "rt_ao":      (["shadows", "ao"], 2),
    "shafts":     (["sky", "sun", "shafts"], 0),
    "soft":       (["soft"], 0),
    "hdr":        (["hdr"], 0),
    "rim":        (["rim"], 0),
    "sharpen":    (["sharpen"], 0),
    "torch":      (["torch"], 0),
    "rain":       (["rain"], 0),
    "lightning":  (["lightning"], 0),
    "full":       (list(EFFECTS), 2),
}
# ... and "full" less one effect at a time ("full_no_bloom"): where effects
# only differ together, the case that comes nearest names one of them
for _effect in EFFECTS:
    CASES["full_no_" + _effect] = ([e for e in EFFECTS if e != _effect], 2)
CASES["full_no_rt"] = (list(EFFECTS), 0)
# (their drops and flashes fall where chance puts them: two runs of the same
# program differ too)
BY_CHANCE = {"rain", "lightning"} | {c for c in CASES if c.startswith("full")}
# The game against itself, drawn twice as the case named: no engine in them
SELF = {"self_plain": "plain", "self_full": "full"}
# The engine told to leave out the casters the game has not: the world's
# polygons turned away from the camera, in its shadow map and for its rays
# (its render/README.md). The case each is, and what the engine is run with
FRONTS = {"shadows_fronts": "shadows", "rt_shadows_fronts": "rt_shadows", "rt_ao_fronts": "rt_ao", "full_fronts": "full"}
FRONTS_ENV = {"NICO_SHADOWMAP_BACKS": "0", "NICO_RT_BACKS": "0"}
BY_CHANCE |= {"full_fronts"}
ALL_CASES = list(CASES) + list(FRONTS) + list(SELF)

# The map of a case in the report: the picture in MAP_W by MAP_H cells, each
# the share of its pixels with a colour more than 8 apart
MAP_W, MAP_H = 32, 18
OVER_8 = bytes(1 if v > 8 else 0 for v in range(256))


def read_bmp(path):
    """A 32-bit BMP as both programs write them: its width, height and BGRA rows from the top."""
    d = open(path, "rb").read()
    off = struct.unpack_from("<I", d, 10)[0]
    w, h = struct.unpack_from("<ii", d, 18)
    px = d[off:off + w * abs(h) * 4]
    if h > 0:   # (bottom row first)
        px = b"".join(px[y * w * 4:(y + 1) * w * 4] for y in range(h - 1, -1, -1))
    return w, abs(h), px


def to_rgba(bgra):
    out = bytearray(len(bgra))
    out[0::4], out[1::4], out[2::4] = bgra[2::4], bgra[1::4], bgra[0::4]
    out[3::4] = b"\xff" * (len(bgra) // 4)
    return out


def where(over, w, h):
    """The map of a difference (a 1 for each pixel over 8, row by row): MAP_H lines of MAP_W
    characters, a cell '.' where under 1% of its pixels are over, 1 to 9 for up to 10% to
    90% of them, '#' for more."""
    rows = []
    for cy in range(MAP_H):
        y0, y1 = cy * h // MAP_H, (cy + 1) * h // MAP_H
        row = ""
        for cx in range(MAP_W):
            x0, x1 = cx * w // MAP_W, (cx + 1) * w // MAP_W
            share = sum(sum(over[y * w + x0:y * w + x1]) for y in range(y0, y1)) / float(max(1, (x1 - x0) * (y1 - y0)))
            row += "." if share < 0.01 else "#" if share > 0.9 else str(min(9, int(share * 10) + 1))
        rows.append(row)
    return rows


def compare(a, b, w, h):
    """Two pictures of the same size: the mean difference of their colours (0 to 255), the share of
    pixels with a colour more than 8 apart, the largest difference, how bright the first is against
    the second in those pixels (1.50: half as bright again; 0 where none is over), the share of
    those pixels with the four beside them over too (low: outlines, a pixel or two wide; high:
    whole surfaces), the difference as a picture, and where it is (where())."""
    channels = [bytes(map(abs, map(operator.sub, a[c::4], b[c::4]))) for c in range(3)]   # B, G, R
    worst = bytes(map(max, *channels))
    n = len(worst)
    mean = sum(sum(c) for c in channels) / (3.0 * n)
    flags = worst.translate(OVER_8)
    over = sum(flags) / n
    light = [sum(sum(itertools.compress(p[c::4], flags)) for c in range(3)) for p in (a, b)]
    ratio = light[0] / float(light[1]) if light[1] else 0.0
    # (the flags as one long number, a byte a pixel: a neighbour is a shift away; the few that
    # wrap around the picture's sides do not count for much)
    bits = int.from_bytes(flags, "little")
    inside = bits & (bits >> 8) & (bits << 8) & (bits >> 8 * w) & (bits << 8 * w)
    solid = bin(inside).count("1") / float(sum(flags)) if over else 0.0
    picture = bytearray(n * 4)
    for c in range(3):
        picture[2 - c::4] = bytes(min(255, v * 8) for v in channels[c])
    picture[3::4] = b"\xff" * n
    return mean, over, max(worst), ratio, solid, picture, where(flags, w, h)


def run(command, cwd, env=None):
    """Runs a program to its end (env: variables of the environment it is given besides ours).
    What went wrong if it failed (what it said first of its errors, or else last in its
    console), else None."""
    try:
        r = subprocess.run(command, cwd=cwd, capture_output=True, text=True, errors="replace", timeout=180,
                           env=dict(os.environ, **env) if env else None)
    except subprocess.TimeoutExpired:
        return "it did not end within three minutes"
    except OSError as e:
        return str(e)
    if r.returncode == 0:
        return None
    said = r.stderr.strip().splitlines()[:3] or r.stdout.strip().splitlines()[-4:]
    return "it ended with %d\n    %s" % (r.returncode, "\n    ".join(said))


def knows_shot(engine):
    """Whether this NicoEngine.exe has --shot and --set: its --help says so, with no window.
    (A --help that says nothing at all tells nothing: the first case will)"""
    try:
        r = subprocess.run([engine, "--help"], capture_output=True, text=True, errors="replace", timeout=60)
    except (subprocess.TimeoutExpired, OSError):
        return True
    said = r.stdout + r.stderr
    return not said.strip() or ("--shot" in said and "--set" in said)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("snapshots", nargs="+", help="snapshots saved with F9 (out/snap/snap_<frame>.bin)")
    ap.add_argument("--engine", default=os.environ.get("NICO_ENGINE"), help="NicoEngine.exe (or NICO_ENGINE)")
    ap.add_argument("--game", default=os.path.join(ROOT, "LostWorld.exe"), help="LostWorld.exe (default: this folder's)")
    ap.add_argument("--shared", help="LostWorldShared.exe: the other picture is this program's, built with the engine's renderer")
    ap.add_argument("--cases", help="only these, with commas between them (default: all): " + ", ".join(ALL_CASES))
    args = ap.parse_args()
    if args.shared and not os.path.isfile(args.shared):
        sys.exit("%s not found: build it first (set LW_SHARED_RENDERER=1, then build.bat)" % args.shared)
    if not args.shared and (not args.engine or not os.path.isfile(args.engine)):
        sys.exit("NicoEngine.exe not found: give it with --engine or in NICO_ENGINE")
    if not os.path.isfile(args.game):
        sys.exit("%s not found: build the game first (build.bat) or give it with --game" % args.game)
    if not args.shared and not knows_shot(args.engine):
        sys.exit("%s has no --shot: it was built before the engine had it. Build the engine again "
                 "(build_engine.bat in its folder) and run this once more" % args.engine)
    cases = args.cases.split(",") if args.cases else ALL_CASES
    for c in cases:
        if c not in ALL_CASES:
            sys.exit("no case is called %s; there are: %s" % (c, ", ".join(ALL_CASES)))

    out_root = os.path.join(ROOT, "out", "compare")
    os.makedirs(out_root, exist_ok=True)
    capture = os.path.join(ROOT, "out", "capture.bmp")
    lines = ["%-22s %-18s %9s %9s %5s %7s %6s" % ("snapshot", "case", "mean", "over 8", "max", "ratio", "solid")]
    print(lines[0])
    maps = []         # each case's map, for the end of the report
    stopped = False   # a program failed: the cases after it would fail the same way
    for snapshot in args.snapshots:
        if stopped:
            break
        snapshot = os.path.abspath(snapshot)
        name = os.path.splitext(os.path.basename(snapshot))[0]
        folder = os.path.join(out_root, name)
        os.makedirs(folder, exist_ok=True)
        for case in cases:
            on, rays = CASES[SELF.get(case, FRONTS.get(case, case))]

            def say(text):
                line = "%-22s %-18s %s" % (name, case, text)
                lines.append(line)
                print(line, flush=True)

            # The game's own program: out/capture.bmp, once the snapshot was a second on screen
            game = [args.game] + GAME_ALWAYS + ["--replay", snapshot, "--shot", "1"] + RAY_TRACING[rays]
            sets = dict(ENGINE_SETS_ALWAYS, fx_ray_tracing=rays)
            for effect, (off, engine_off, engine_on) in EFFECTS.items():
                if effect not in on:
                    game += off
                sets.update(engine_on if effect in on else engine_off)

            def game_picture(exe=None, env=None):
                if os.path.exists(capture):
                    os.remove(capture)
                failed = run([exe] + game[1:] if exe else game, ROOT, env)
                if failed or not os.path.exists(capture):
                    say(os.path.basename(exe or args.game) + ": " + (failed or "no out/capture.bmp"))
                    return None
                return read_bmp(capture)

            first = game_picture()
            if not first:
                stopped = True
                break
            w, h, ours = first

            if case in SELF:   # the game once more
                second = game_picture()
                if not second:
                    stopped = True
                    break
                ew, eh, theirs = second
                other = "again"
            elif args.shared:  # the game's program with the engine's renderer
                second = game_picture(args.shared, FRONTS_ENV if case in FRONTS else None)
                if not second:
                    stopped = True
                    break
                ew, eh, theirs = second
                other = "shared"
            else:              # the engine, in a window the size of the game's picture
                shot = os.path.join(folder, case + "_engine.bmp")
                engine = [args.engine, snapshot, "--game", ROOT, "--shot", shot, "--size", "%dx%d" % (w, h)] + ENGINE_ALWAYS
                for setting, value in sets.items():
                    engine += ["--set", "%s=%d" % (setting, value)]
                failed = run(engine, os.path.dirname(os.path.abspath(args.engine)), FRONTS_ENV if case in FRONTS else None)
                if failed or not os.path.exists(shot):
                    say("NicoEngine.exe: " + (failed or "no picture"))
                    stopped = True
                    break
                ew, eh, theirs = read_bmp(shot)
                os.remove(shot)
                other = "engine"
            write_png(os.path.join(folder, case + "_game.png"), w, h, to_rgba(ours))
            write_png(os.path.join(folder, "%s_%s.png" % (case, other)), ew, eh, to_rgba(theirs))
            if (ew, eh) != (w, h):
                say("the pictures are not the same size: the game's %dx%d, the other %dx%d" % (w, h, ew, eh))
                continue
            mean, over, worst, ratio, solid, picture, cells = compare(ours, theirs, w, h)
            write_png(os.path.join(folder, case + "_diff.png"), w, h, picture)
            note = ("   (the game twice)" if case in SELF else "   (by chance in part)" if case in BY_CHANCE else
                    "   (the engine's casters as the game's)" if case in FRONTS else "")
            say("%8.2f%% %8.2f%% %5d %7.2f %5.0f%%%s" % (mean / 2.55, over * 100, worst, ratio, solid * 100, note))
            maps += ["", "%s %s" % (name, case)] + cells

    if stopped:
        lines += ["", "Stopped there: the cases after it would fail the same way."]
        print(lines[-1])
    lines += ["", "mean: how far apart the colours are on average, in % of black to white.",
              "over 8: the share of the picture's pixels with a colour more than 8 of 255 apart.",
              "max: the largest difference of a colour, of 255.",
              "ratio: how bright the game's picture is against the other's in the pixels over 8 (1.50: half as bright again).",
              "solid: the share of the pixels over 8 with the four beside them over too (low: outlines, a pixel or two wide; high: whole surfaces)."]
    if maps:
        lines += ["", "Where each case differs: the picture in %d by %d cells, each the share of its pixels with a" % (MAP_W, MAP_H),
                  "colour more than 8 apart ('.' under 1%, 1 to 9 up to 10% to 90%, '#' more)."] + maps
    report = os.path.join(out_root, "report.txt")
    with open(report, "w") as f:
        f.write("\n".join(lines) + "\n")
    print("\nPictures: %s\nReport:   %s" % (out_root, report))


if __name__ == "__main__":
    main()
