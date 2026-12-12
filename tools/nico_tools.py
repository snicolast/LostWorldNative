"""Runs NicoEngine's Model 3 tools for this game.

This file is the same in every Model 3 game: it comes from NicoEngine's
tools/model3/in_game/ and is copied into the game's tools/ unchanged. The
game's tools/romtool.py, analyze.py and recomp.py are three lines each that
call run() here, so the commands a game's build runs (build.bat, hub.toml)
stay what they were.

The tools are those of the NicoEngine the game pins (third_party/deps.txt,
its NicoEngine line), read straight from the archive the build downloads
(third_party/downloads/), so they run before anything is unpacked or
configured. NICOENGINE_DIR, when set, names a NicoEngine folder to take them
from instead (working on the tools themselves).

What is the game's own (its ROM's chips, where its CROM is, its hooks) is its
tools/model3_game.py, which the tools are given first.
"""
import os
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
GAME_FILE = os.path.join(HERE, "model3_game.py")


def engine_tools():
    """The folder (or the folder inside the engine's archive) that holds
    NicoEngine's tools/model3."""
    own = os.environ.get("NICOENGINE_DIR")
    if own:
        path = os.path.join(own, "tools", "model3")
        if not os.path.exists(os.path.join(path, "recomp.py")):
            raise SystemExit(f"NICOENGINE_DIR is {own}, which has no tools/model3/recomp.py")
        return path
    deps = os.path.join(ROOT, "third_party", "deps.txt")
    name = None
    if os.path.exists(deps):
        for line in open(deps, encoding="utf-8"):
            parts = line.split()
            if len(parts) >= 2 and parts[0] == "NicoEngine":
                name = parts[1]
    if name is None:
        raise SystemExit(f"{deps} names no NicoEngine: the game's build has not said which engine it takes")
    archive = os.path.join(ROOT, "third_party", "downloads", name)
    if not os.path.exists(archive):
        raise SystemExit(f"{archive} is not there yet: the game's build downloads it "
                         "(tools\\get_deps.bat, or NicoLauncher) before these tools run")
    with zipfile.ZipFile(archive) as zf:
        top = zf.namelist()[0].split("/")[0]
        if f"{top}/tools/model3/recomp.py" not in zf.namelist():
            raise SystemExit(f"{archive} is a NicoEngine without tools/model3: pin a newer one")
    return os.path.join(archive, top, "tools", "model3")


def run(tool):
    """Runs NicoEngine's tools/model3/<tool>.py with this game's file and the
    arguments this script was given."""
    path = engine_tools()
    # The engine's tools import each other by name (analyze, ppc, game): this
    # folder's scripts of the same names must not answer for them
    sys.path[:] = [path] + [p for p in sys.path if os.path.abspath(p or ".") != HERE]
    module = __import__(tool)
    module.main([GAME_FILE] + sys.argv[1:])
