"""The Lost World as NicoEngine's Model 3 tools read it (the engine's
tools/model3/game.py says what each name means): its ROM's chips and how
they interleave, where its program is, and its hooks.

build.bat and NicoLauncher run tools/romtool.py, analyze.py and recomp.py,
which run the engine's (tools/nico_tools.py) with this file. What the hooks
call is the runtime's: src/runtime/game_hooks.h."""

NAME = "The Lost World"
SET = "lostwsga"

# (chip, crc32, offset) per region, interleaved as stride/chunk/byte_swap say
REGIONS = {
    "crom": dict(stride=8, chunk=2, swap=True, files=[
        ("epr-19936.20", 0x2F1CA664, 0), ("epr-19937.19", 0x9DBF5712, 2),
        ("epr-19938.18", 0x38AFE27A, 4), ("epr-19939.17", 0x8788B939, 6)]),
    "banked_crom": dict(stride=8, chunk=2, swap=True, files=[
        ("mpr-19921.4", 0x9AF3227F, 0x0000000), ("mpr-19920.3", 0x8DF33574, 0x0000002),
        ("mpr-19919.2", 0xFF119949, 0x0000004), ("mpr-19918.1", 0x95B690E9, 0x0000006),
        ("mpr-19925.8", 0xCFA4BB49, 0x1000000), ("mpr-19924.7", 0x4EE3DDC5, 0x1000002),
        ("mpr-19923.6", 0xED515CB2, 0x1000004), ("mpr-19922.5", 0x4DFD7FC6, 0x1000006),
        ("mpr-19929.12", 0x16491F63, 0x2000000), ("mpr-19928.11", 0x9AFD5D4A, 0x2000002),
        ("mpr-19927.10", 0x0C96EF11, 0x2000004), ("mpr-19926.9", 0x05A232E0, 0x2000006),
        ("mpr-19933.16", 0x8E2ACD3B, 0x3000000), ("mpr-19932.15", 0x04389385, 0x3000002),
        ("mpr-19931.14", 0x448A5007, 0x3000004), ("mpr-19930.13", 0xB598C2F2, 0x3000006)]),
    "vrom": dict(stride=32, chunk=2, swap=False, files=[
        (f"mpr-{19902 + i}.{26 + i}", crc, i * 2) for i, crc in enumerate([
            0x178BD471, 0xFE575871, 0x57971D7D, 0x6FA122EE, 0xA5B16DD9, 0x84A425CD,
            0x7702AA7C, 0x8FCA65F9, 0x1EF585E2, 0xCA26A48D, 0xFFE000E0, 0xC003049E,
            0x3C21A953, 0xFD0F2A2B, 0x10B0C52E, 0x3035833B])]),
    "sound_program": dict(stride=1, chunk=1, swap=True, files=[
        ("epr-19940.21", 0xB06FFE5F, 0)]),
    "sound_samples": dict(stride=1, chunk=1, swap=True, files=[
        ("mpr-19934.22", 0xC7D8E194, 0x000000), ("mpr-19935.24", 0x91C1B618, 0x400000)]),
}

# Step 1.5: a 2 MB CROM at the top of the address space; the boot code copies
# with a table (src-4, dst-4, word count, bank), then "lis r0,0; mtlr r0;
# blr": the game starts at RAM 0
CROM_BASE = 0xFFE00000
BOOT_COPY_TABLE = 0xFFF00058
RAM_ENTRY = 0x00000000
JUMP_TABLE_REACH = 20
DATA_POINTERS = False

# Vblank waits: 0x1182A0 calls an empty hook until the IRQ counts down (boot
# screens), 0x11837C waits for the frame counter the IRQ bumps (main loop)
IDLE_LOOPS = {0x001182A0, 0x0011837C}

AFTER = {
    # Load of the cabinet's country setting (EEPROM byte 0x1226) when the game
    # picks the language of its text images: the runtime can answer USA
    0x0002EAB4: lambda i: f"c.r[{i.d}] = rt_text_region(c.r[{i.d}]);",
}
BEFORE = {
    # fn_0000CBF0 turns a gun's ADC values into its aim in a stage: the runtime
    # can put it where the gun points, beyond the 4:3 screen (rt_gun_aimed)
    0x0000D49C: "{ uint32_t obj = rd32(c.r[31] + 8); rt_gun_aimed(obj + 0x34, rd8(rd32(obj) + 0xC)); }",
}
ON_ENTRY = {
    # Shows the subtitle of a voice line; every caller ignores what it returns
    0x00048B44: "if (rt_subtitles_off()) return;",
}
WRAP = {
    # Projects a world point to the screen: the runtime sees the result
    # (rt_projected) for the gamepads' aim assist
    0x0003BE44: ("uint32_t lr = c.lr, vec = c.r[3], px = c.r[5], py = c.r[6];",
                 "rt_projected(lr, vec, px, py);"),
}
