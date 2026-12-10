#pragma once

#include "Parameters.h"

#include <utility>
#include <vector>

// Factory presets: starting points for the sound. A preset sets every setting a compare slot
// holds; the ones it doesn't list go back to their defaults. Oversampling, Match Loudness and
// Bypass stay as they are, as they do when you switch A | B. Hosts see the presets as the
// plugin's programs, the window lists them in its PRESET menu.
namespace presets
{
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;   // plain values (dB, 0-1 for Character)
};

inline const std::vector<Preset>& all()
{
    using namespace params;
    static const std::vector<Preset> list {
        // Character 100 %, the Fitted limiter at 5 dB with its ceiling
        { "Default", {} },
        // a little of everything, for the mix bus while you mix
        { "Gentle glue", { { character, 0.25f }, { limiterDrive, 2.0f } } },
        // more low end, softer top, more Character
        { "Warm", { { eqLow, 1.5f }, { eqHigh, -1.0f }, { character, 0.625f }, { limiterDrive, 4.0f } } },
        // a lifted top and a leaner middle, lighter Character
        { "Bright", { { eqMid, -1.0f }, { eqHigh, 2.0f }, { character, 0.375f }, { limiterDrive, 4.0f } } },
        // Character 125 % into the Fitted limiter, driven hard
        { "Loud master", { { character, 0.625f }, { limiterDrive, 9.0f } } },
        // lighter Character into the Clean limiter: steady bass, no pumping
        { "Clean master", { { character, 0.375f }, { limiterMode, 1.0f }, { limiterDrive, 6.0f } } },
        // as Clean master, with true peaks at or below -1 dBTP, as streaming services ask
        { "Streaming master", { { character, 0.375f }, { limiterMode, 1.0f }, { limiterDrive, 6.0f }, { outputGain, -0.9f } } },
        // Character alone, for a limiter of your own after Good Knob
        { "Character only", { { limiterBypass, 1.0f } } },
    };
    return list;
}
} // namespace presets
