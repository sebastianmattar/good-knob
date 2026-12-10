#pragma once

#include "Glide.h"

// A bypass as a 20 ms crossfade (along Glide.h's curve) between a stage's processed signal and
// its unprocessed one (delayed by the stage's latency), so switching never clicks. The caller computes both
// signals all the time, which also keeps the stage's state current while it is bypassed.
// Fully on or fully off, the output is exactly one of the two signals.
class BypassFade
{
public:
    void prepare (double sampleRate, bool bypassed)
    {
        fade.reset (sampleRate, 0.02);
        jumpTo (bypassed);
    }

    // without the crossfade (after prepare / a transport reset)
    void jumpTo (bool bypassed) { fade.setCurrentAndTargetValue (bypassed ? 1.0 : 0.0); }

    void setTarget (bool bypassed) { fade.setTargetValue (bypassed ? 1.0 : 0.0); }
    bool target() const { return fade.getTargetValue() >= 0.5; }
    bool settled() const { return ! fade.isSmoothing(); }

    // out holds the processed signal; dry the unprocessed one, aligned with it
    void apply (float* outL, float* outR, const float* dryL, const float* dryR, int numSamples)
    {
        if (! fade.isSmoothing())
        {
            if (fade.getTargetValue() >= 0.5)
            {
                std::copy (dryL, dryL + numSamples, outL);
                std::copy (dryR, dryR + numSamples, outR);
            }
            return;
        }
        for (int i = 0; i < numSamples; ++i)
        {
            const auto b = (float) fade.getNextValue();
            outL[i] += b * (dryL[i] - outL[i]);
            outR[i] += b * (dryR[i] - outR[i]);
        }
    }

private:
    Glide fade { 0.0, 0.0, 1.0 };
};
