"""Checks that hub.toml gives launcher builds a DLSS bridge that fits the renderer.

Games built by NicoLauncher (llvm-mingw) reach DLSS only through
dlss_bridge.dll, built with MSVC in NicoLauncher-Hub (dlss/<game>/) and named
dlss_bridge-abi<N>-<commit>.dll. Without it, or with one of another ABI, DLSS
quietly falls back to another antialiasing, so this check stands in for a
player with an RTX card. The game's side of the bridge is the renderer's,
NicoEngine's (its render/dlss_bridge.h), at the commit third_party/deps.txt
fixes:

- error: hub.toml has no [[fetch]] for dlss_bridge.dll or nvngx_dlss.dll
- error: the DLL's ABI is not DLSS_BRIDGE_ABI in that header

    python tools/check_dlss_bridge.py

The header is read from NICO_ENGINE_DIR when that is set (a NicoEngine
checkout), and from GitHub at that commit otherwise.
"""
import os
import re
import sys
import tomllib
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NAME = re.compile(r"/dlss_bridge-abi(\d+)-([0-9a-f]{12})\.dll$")
ENGINE = re.compile(r"^NicoEngine\s+\S+\s+https://github\.com/([^/\s]+/[^/\s]+)/archive/([0-9a-f]{40})\.zip\s", re.M)


def bridge_header():
    """render/dlss_bridge.h of the NicoEngine the game is built with, and where it was read from."""
    folder = os.environ.get("NICO_ENGINE_DIR")
    if folder:
        path = Path(folder) / "render" / "dlss_bridge.h"
        return path.read_text(encoding="utf-8"), str(path)
    m = ENGINE.search((ROOT / "third_party/deps.txt").read_text(encoding="utf-8"))
    if not m:
        raise RuntimeError("third_party/deps.txt: no NicoEngine line with a commit's archive")
    url = f"https://raw.githubusercontent.com/{m.group(1)}/{m.group(2)}/render/dlss_bridge.h"
    with urllib.request.urlopen(url, timeout=60) as r:
        return r.read().decode("utf-8"), url


def main():
    errors = []
    fetches = tomllib.loads((ROOT / "hub.toml").read_text(encoding="utf-8")).get("fetch", [])
    by_dest = {f.get("to"): f for f in fetches}
    if "nvngx_dlss.dll" not in by_dest:
        errors.append('hub.toml: no [[fetch]] with to = "nvngx_dlss.dll"')
    bridge = by_dest.get("dlss_bridge.dll")
    abi = None
    try:
        header, source = bridge_header()
        abi = int(re.search(r"^#define DLSS_BRIDGE_ABI (\d+)", header, re.M).group(1))
    except Exception as e:   # (no network, a private repository, a header without the line)
        errors.append(f"the renderer's render/dlss_bridge.h could not be read: {e}")
    if bridge is None:
        errors.append('hub.toml: no [[fetch]] with to = "dlss_bridge.dll"')
    elif not (m := NAME.search(bridge["url"])):
        errors.append(f"hub.toml: {bridge['url']} is not named dlss_bridge-abi<N>-<commit>.dll")
    elif abi is not None and int(m.group(1)) != abi:
        errors.append(f"hub.toml: the DLSS bridge is ABI {m.group(1)}, the renderer's is ABI {abi} "
                      f"({source}): the game would refuse it")
    ci = "GITHUB_ACTIONS" in os.environ
    for text in errors:
        print(f"::error::{text}".replace("\n", "%0A") if ci else f"error: {text}")
    if not errors:
        print(f"DLSS bridge in hub.toml: ABI {abi}, as the renderer's")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
