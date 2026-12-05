"""Moves the game to another commit of Nico HD Packs, whose lostworld/ folder is its art.

The commit is written in two places that must agree: third_party/deps.txt
(build.bat and CMakeLists.txt) and hub.toml (NicoLauncher), each with the URL
of that commit's archive and its SHA256.

    python tools/pin_pack.py <commit>     download that commit's archive and write both
    python tools/pin_pack.py --check      only check that the two agree (no download)

<commit>: the whole 40 characters, of a commit already on GitHub.
"""
import hashlib
import re
import sys
import tomllib
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEPS = ROOT / "third_party" / "deps.txt"
HUB = ROOT / "hub.toml"
REPO = "snicolast/nicohdpacks"
LINE = re.compile(r"^HDPack[ \t]+(\S+)[ \t]+(\S+)[ \t]+([0-9a-f]{64})[ \t]*$", re.M)
BLOCK = re.compile(r'(\[\[fetch\]\]\nname = "HD pack"\n)url = "[^"]*"\nsha256 = "[^"]*"\nto = "[^"]*"\n')


def check():
    m = LINE.search(DEPS.read_text(encoding="utf-8"))
    if not m:
        print("error: third_party/deps.txt has no HDPack line")
        return 1
    file, url, sha = m.groups()
    fetch = [f for f in tomllib.loads(HUB.read_text(encoding="utf-8")).get("fetch", []) if f.get("name") == "HD pack"]
    want = {"url": url, "sha256": sha, "to": f"third_party/downloads/{file}"}
    if len(fetch) != 1 or any(fetch[0].get(k) != v for k, v in want.items()):
        print("error: hub.toml's HD pack is not third_party/deps.txt's (python tools/pin_pack.py <commit> writes both)")
        return 1
    if sha == "0" * 64:
        print("error: the HD pack's SHA256 is not filled in (python tools/pin_pack.py <commit>)")
        return 1
    print(f"HD pack: {url}, the same in deps.txt and hub.toml")
    return 0


def pin(commit):
    if not re.fullmatch(r"[0-9a-f]{40}", commit):
        print("error: the commit's whole 40 characters, in lower case")
        return 1
    url = f"https://github.com/{REPO}/archive/{commit}.zip"
    with urllib.request.urlopen(url, timeout=120) as r:
        sha = hashlib.sha256(r.read()).hexdigest()
    file = f"nicohdpacks-{commit}.zip"
    deps = DEPS.read_text(encoding="utf-8")
    hub = HUB.read_text(encoding="utf-8")
    if not LINE.search(deps) or not BLOCK.search(hub):
        print("error: no HDPack line in third_party/deps.txt, or no such [[fetch]] in hub.toml")
        return 1
    DEPS.write_text(LINE.sub(f"HDPack {file} {url} {sha}", deps), encoding="utf-8", newline="\n")
    HUB.write_text(BLOCK.sub(rf'\g<1>url = "{url}"\nsha256 = "{sha}"\nto = "third_party/downloads/{file}"\n', hub),
                   encoding="utf-8", newline="\n")
    print(f"HD pack at {commit} (SHA256 {sha}): third_party/deps.txt and hub.toml written")
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(1)
    sys.exit(check() if sys.argv[1] == "--check" else pin(sys.argv[1]))
