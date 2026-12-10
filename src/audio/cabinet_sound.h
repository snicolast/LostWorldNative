// The cabinet's sound: the engine's Model 3 sound board (NicoEngine's
// model3/sound/sound_board.h: its 68000 and two SCSPs, the four speakers)
// with what this game adds to it: the rain and thunder of its weather, mixed
// over the game's sound at the game's volume.
#pragma once
#include "sound_board.h"
#include "weather_sound.h"

class CabinetSound : public SoundBoard {
public:
    CabinetSound() {
        // (at the game's volume: 5 by default)
        mix_over = [this](float* buffer, int samples, float gain) { weather_.mix(buffer, samples, gain / 5.0f); };
    }
    CabinetSound(const CabinetSound&) = delete;
    CabinetSound& operator=(const CabinetSound&) = delete;
    // The rain and thunder of our weather, mixed over the game's sound
    WeatherSound& weather() { return weather_; }

private:
    WeatherSound weather_;
};
