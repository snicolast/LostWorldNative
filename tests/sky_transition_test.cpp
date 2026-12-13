// Simulate a long session with multiple HD backdrops and changing sky palettes.
// Pictures come from synthetic tile RAM. No files or game data are needed.
#include <cstdio>
#include <cstdlib>
#include "fnv1a.h"
#include "sky_pack.h"
#include "text_hd.h"
#include "tilegen.h"

#define CHECK(x) do { if (!(x)) { std::printf("FAILED %d: %s\n", __LINE__, #x); return 1; } } while (0)

// Everything uses tile zero, which points to palette entry zero.
static std::vector<uint8_t> ram(TILEGEN_SIZE);
static const uint8_t* colour(int red) {
    ram[0x100000] = uint8_t(red);
    return ram.data();
}

void list_hashes(const std::string&, std::unordered_set<uint64_t>& hashes) {
    std::vector<uint32_t> plane;
    for (int i = 4; i < 12; ++i) {
        TileGen::layer_plane(colour(i), 0, false, plane);
        hashes.insert(fnv1a_words(plane.data(), plane.size()));
    }
}
std::vector<std::string> list_files(const std::string&, const char*) { return {}; }
bool png_load(const std::string&, int& w, int& h, std::vector<uint8_t>& rgba) {
    w = h = 1;
    rgba.assign(4, 255);
    return true;
}
bool png_save_bgra(const std::string&, int, int, const uint32_t*) { std::abort(); }
const TextHD::Glyph* TextHD::find(uint32_t, const uint8_t*) const { return nullptr; }

int main() {
    SkyPack pack;
    pack.init("sky", "");
    pack.set_procedural(true);
    // A first stage, then enough different HD screens to fill the other slots.
    auto first = pack.find(colour(12), 2, false);
    CHECK(first && first->procedural);
    pack.take_new_images();
    pack.frame_done();
    for (int i = 4; i < 11; ++i) {
        auto hd = pack.find(colour(i), 0, false);
        CHECK(hd && !hd->procedural);
        pack.take_new_images();
        pack.frame_done();
    }
    // Keep a backdrop visible while a new stage uses both sky layers.
    auto held = pack.find(colour(4), 0, false);
    CHECK(held && !held->procedural);
    const auto held_slot = held->slot;
    auto lower = pack.find(colour(13), 2, false);
    CHECK(lower && lower->procedural && !lower->upper);
    auto upper = pack.find(colour(13), 3, false);
    CHECK(upper && upper->procedural && upper->upper);
    CHECK(lower->slot != upper->slot && lower->slot != held_slot && upper->slot != held_slot);
    CHECK(held->slot == held_slot && !held->procedural && !lower->upper);
    auto uploads = pack.take_new_images();
    CHECK(uploads.size() == 1 && uploads[0].slot == lower->slot);
    pack.frame_done();
    CHECK(pack.find(colour(13), 2, false) == lower);
    CHECK(pack.find(colour(13), 3, false) == upper);
    CHECK(pack.take_new_images().empty());
    pack.frame_done();

    // No HD pack in this session. More than eight unique horizons must work,
    // then a backdrop must still be able to take a slot back.
    SkyPack skies;
    skies.set_procedural(true);
    for (int i = 12; i < 22; ++i) {
        auto sky = skies.find(colour(i), 2, false);
        CHECK(sky && sky->procedural && !sky->upper);
        CHECK(sky->slot >= SkyPack::FIRST_SLOT && sky->slot <= SkyPack::LAST_SLOT);
        auto images = skies.take_new_images();
        CHECK(images.size() == 1 && images[0].slot == sky->slot && images[0].rgba[0] == i * 255 / 31);
        skies.frame_done();
    }
    skies.set_procedural(false);
    CHECK(!skies.find(colour(12), 2, false));
    skies.frame_done();
    skies.set_procedural(true);
    auto again = skies.find(colour(12), 2, false);
    CHECK(again && again->procedural && skies.take_new_images().size() == 1);
    skies.frame_done();
    skies.init("sky", "");
    auto hd = skies.find(colour(4), 0, false);
    CHECK(hd && !hd->procedural && skies.take_new_images().size() == 1);
    return 0;
}
