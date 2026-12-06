<h1 align="center">Nico TLW</h1>

<p align="center">
  <b>An unofficial, fan-made recompilation of the 1997 arcade game The Lost World: Jurassic Park.</b><br>
  Not an emulator: the original program, recompiled to C++ on your own PC from your own copy, with a modern Vulkan renderer.
</p>

> [!IMPORTANT]
> **Unofficial fan project.** Not affiliated with, endorsed or sponsored by SEGA or the owners of
> The Lost World and Jurassic Park. Nothing from the original game is in this repository: no ROM,
> no code, no music or voices. To play you need your own copy of the arcade game (`lostwsga.zip`),
> and the game is built from it on your PC.

<p align="center">
  <a href="https://www.youtube.com/@snicolast"><img src="https://img.shields.io/badge/YouTube-@snicolast-red?logo=youtube&logoColor=white" alt="YouTube: snicolast"></a>
  <a href="https://buymeacoffee.com/snicolast8u"><img src="https://img.shields.io/badge/Buy_me_a_coffee-snicolast8u-FFDD00?logo=buymeacoffee&logoColor=black" alt="Buy me a coffee"></a>
</p>

<p align="center">
  <img src="docs/img/hero.jpg" alt="Raptors in true widescreen with ray-traced sun shadows" width="100%">
</p>

## What you get

- **True widescreen** (16:9, 21:9, 32:9 or AUTO, in Options > Display > Widescreen), not stretched. Any resolution.
- **Ray-traced sun shadows**, ambient occlusion, distance haze, bloom.
- **New weather**: dense rain, wet ground, lightning in the T-Rex storm.
- **Modern flashlight** in the night stages.
- **Sharp image**: MSAA, FXAA, NVIDIA DLAA or DLSS, HD text and HUD, texture packs.
- **Smooth motion** at 120 / 144 Hz and above.
- **Arcade sound**, with surround and headphone modes.
- **Mouse, gamepad (gyro too) or two mice** for 2 players.
- **New modes**: Random Spawns (the arcade game shuffled), Boss Fight, Survival, achievements and stats.
  The achievements are also written to `achievements/achievements.csv` for [PlayniteAchievements](https://github.com/justin-delano/PlayniteAchievements) (Editor, Spreadsheet Import).
- **ARCADE ORIGINAL** (Options > Experience): the cabinet as it was, attract mode, START and 4:3, with its own settings.
- **NEW:** Ultra-widescreen support.

<p align="center">
  <img src="docs/img/widescreen.jpg" alt="Arcade 4:3 next to native 16:9" width="100%">
</p>

<p align="center">
  <img src="docs/img/stage_select.jpg" alt="Stage select redrawn in HD" width="100%">
</p>

## ⚠️ ROM not included

You need your own copy of the arcade ROM. Nothing from it is in this repository.

Look for **`lostwsga.zip`**, the *Japan, Rev. A* set (Sega Model 3 Step 1.5).
Inside you should find files like `epr-19936.20` and `mpr-19918.1`. Other
versions of the game will not work.

## Install

<p align="center">
  <a href="https://github.com/snicolast/NicoLauncher-Hub"><img src="docs/img/nicolauncher.png" alt="NicoLauncher" width="480"></a>
</p>

You need Windows 10/11 (64-bit) and a GPU with a Vulkan 1.3 driver, or a 1.2 one
that offers `VK_KHR_dynamic_rendering` (most cards and integrated graphics from 2016 on,
with current drivers; started from a command prompt, the game's first `[vulkan]` line says what
yours offers). DLAA and DLSS need an NVIDIA RTX; on other cards they switch themselves off (FXAA instead), and the game builds
the same on any GPU.

Install it with **[NicoLauncher](https://github.com/snicolast/NicoLauncher-Hub)**, a free app that
downloads, builds, updates and starts the game for you. No Visual Studio, nothing to set up by hand.

1. Download NicoLauncher, either one:
   - **[NicoLauncher-setup.exe](https://github.com/snicolast/NicoLauncher-Hub/releases/latest/download/NicoLauncher-setup.exe)**, the installer: run it.
   - **[NicoLauncher-portable.zip](https://github.com/snicolast/NicoLauncher-Hub/releases/latest/download/NicoLauncher-portable.zip)**, everything in one folder: unzip it anywhere and run `NicoLauncher.exe`
     ([portable mode](https://github.com/snicolast/NicoLauncher-Hub/blob/main/docs/portable.md)).
2. In the launcher, open **Nico TLW**, press **Install** and choose your `lostwsga.zip` when it asks.
3. Press **Play**.

### Update

With NicoLauncher: it tells you when there is something new. Press **Update**.

Without it: run `update.bat`. It downloads the latest version from GitHub (no git needed), replaces only the
files that changed and rebuilds `LostWorld.exe`. Your ROM, settings, records, crosshairs and any
textures of your own are kept; a repository file you edited yourself is copied to
`out\update_backup\` before it is replaced. `update.bat -Check` only says whether there is
something new. In a folder cloned with git it runs `git pull` instead.

Got the game before the updater existed? Download the repository once more as a ZIP and copy
`update.bat` and `tools\update.ps1` into your folder.

## Controls

| | Mouse | Gamepad |
|---|---|---|
| Aim | Move | Sticks or gyro |
| Fire | Left click | R2 / R1 |
| Reload | Right or middle click | L2 / L1 |
| Coin + start | 5, then 1 | START |
| Player 2 coin + start | 6, then 2 | START (second pad) |
| Test / service | F2 / F3 | |
| Pause | Esc | BACK |

The keys are fixed (5 / 6 coin and 1 / 2 start, as in MAME); a light gun's or an encoder's buttons can
send them from its own software. The coin settings are in the arcade's own test menu: F2 opens it during a
game, F3 moves and F2 picks (COIN ASSIGNMENTS, then EXIT, which restarts the game). They are kept in
`save\eeprom.bin`.

F11 or Alt+Enter toggles fullscreen; **Options > Display** has window, borderless or exclusive
fullscreen and the resolution. Everything else is in **Options**.

Light guns that Windows sees as a mouse (Sinden, Gun4IR and the like) work as is; for a Sinden, keep
its software running for the white border. The guns aim over the whole widescreen picture, side
bands included, and shooting off the picture reloads, as does the right or the middle button (so a gun
that moves its reload to another button, like the RS3 Reaper, still reloads). **Options >
Game > Free play** turns on the arcade's own free play: 1 / 2 (a gun's start button) start and continue with no coins, and
**Controls > Hide idle crosshair** clears a crosshair whose gun has not been used for a few seconds.
**Guns > Gun test** shows every mouse and gun Windows sees and what each one does; fire player 1's
gun and then player 2's there to keep them as those players' guns from then on.
**Guns > Player 1 keys / Player 2 keys** give each player keys of their own to aim, shoot, reload, put a coin in
and start, or a light gun's buttons for them (a GUN4IR's START and SELECT in gamepad mode, or its middle, 4 or 5
button); they are kept in `save/controls.ini`.
**Guns > Gun outputs** sends the recoil and the hits to Hook Of The Reaper or QMamehook (MAME
network outputs on port 8000, game `lostwsga`), for a GUN4IR's, an OpenFIRE's or a Sinden's recoil and rumble.

Want your own crosshair? Drop a `crosshair.png` (with transparency) next to `LostWorld.exe`, and
`crosshair_p2.png` for player 2 if you want a different one. It is centred on the gun, and its size
is in pixels of a 1080p screen (it scales with the window).

## More

- [Full manual](docs/MANUAL.md): every option, the modes, texture packs, debugging.
- [How it works](docs/ARCHITECTURE.md): the PowerPC to C++ recompiler and the hardware.
- Other recompiled arcade games: [Star Wars Trilogy](https://github.com/snicolast/StarWarsTrilogyNative)
  and [Sega Rally 2](https://github.com/snicolast/SegaRally2Native).

## Support

If you enjoy the port and want to help with the time and tools behind it, you can buy me a coffee.
Entirely optional: it supports the work on this project, not the game, which belongs to Sega.

<a href="https://buymeacoffee.com/snicolast8u"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy Me a Coffee" height="50"></a>

## License

The code in this repository is under the [MIT License, with additional terms](LICENSE). The libraries and fonts in
`third_party/` keep their own licenses. The port's own art (HD textures, the menus' pictures, music and
sounds) is in [Nico HD Packs](https://github.com/snicolast/nicohdpacks), downloaded when the game is built; the menu
music (`res/menu/music.mp3`) was made with Suno for this port. The game itself (ROM, code and data) is not included
and stays the property of its owners: you need your own copy of `lostwsga.zip`.

DLAA and DLSS use the [NVIDIA DLSS SDK](https://github.com/NVIDIA/DLSS), under NVIDIA's own license.
NVIDIA's `nvngx_dlss.dll` is always downloaded from NVIDIA. The `dlss_bridge.dll` that NicoLauncher installs get
is built with MSVC and kept, with NVIDIA's license and notice, in
[NicoLauncher-Hub](https://github.com/snicolast/NicoLauncher-Hub/tree/main/dlss). NVIDIA, DLSS and RTX are
trademarks of NVIDIA Corporation.

**No prebuilt downloads.** The license does not allow anyone to share a compiled build of this
port, a ROM, or anything made from one. I have never published any of them: everyone builds the
game themselves from their own `lostwsga.zip`. Any ready-to-play download you find elsewhere is
not from me, breaks the license, and is at your own risk.

<sub>A fan project for personal use, not affiliated with or endorsed by SEGA.
The Lost World and Jurassic Park are trademarks of their respective owners.</sub>
