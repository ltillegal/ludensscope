#pragma once

#include <array>
#include <cmath>

#include <juce_core/juce_core.h>

#include "GenreProfiles.h"

// Geometry and shaping for the static genre sleeve.
//
// The genre profiles are calibrated shapes, not absolute levels: each median
// curve is normalised across the measured set. The sleeve is anchored the same
// way for every genre - its 100 Hz - 10 kHz median sits at anchorTargetDb on
// the plot - so the shape can be compared against the live curve without the
// sleeve drifting with the mix. RANGE shifts that anchor, SLOPE tilts the
// sleeve around 1 kHz.
namespace genresleeve
{
    inline constexpr float minFrequency = 20.0f;
    inline constexpr float maxFrequency = 20000.0f;
    inline constexpr float anchorTargetDb = -20.0f;
    inline constexpr float anchorLowHz = 100.0f;
    inline constexpr float anchorHighHz = 10000.0f;
    inline constexpr float tiltPivotHz = 1000.0f;

    // 0 dB is index 2, the calibrated placement.
    inline constexpr std::array<int, 5> rangeSteps { -12, -6, 0, 6, 12 };
    inline constexpr std::array<float, 5> slopeSteps { 0.0f, 1.5f, 3.0f, 4.5f, 6.0f };

    inline constexpr int defaultRangeIndex = 2;
    inline constexpr int defaultSlopeIndex = 0;

    inline float binFrequency (int bin, int bins = 512) noexcept
    {
        const float t = (float) bin / (float) (bins - 1);
        return minFrequency * std::pow (maxFrequency / minFrequency, t);
    }

    // Vertical offset that puts the profile's 100 Hz - 10 kHz average on the
    // fixed target line. Independent of the live spectrum on purpose.
    inline float anchorDb (const GenreProfile& profile, int bins = 512) noexcept
    {
        double sum = 0.0;
        int count = 0;

        for (int i = 0; i < bins; ++i)
        {
            const float hz = binFrequency (i, bins);

            if (hz < anchorLowHz || hz > anchorHighHz)
                continue;

            sum += profile.median[(size_t) i];
            ++count;
        }

        if (count == 0)
            return 0.0f;

        return anchorTargetDb - (float) (sum / (double) count);
    }

    inline int clampRange (int index) noexcept
    {
        return index < 0 ? defaultRangeIndex
                         : (index >= (int) rangeSteps.size() ? (int) rangeSteps.size() - 1 : index);
    }

    inline int clampSlope (int index) noexcept
    {
        return index < 0 ? defaultSlopeIndex
                         : (index >= (int) slopeSteps.size() ? (int) slopeSteps.size() - 1 : index);
    }

    // RANGE shift plus the SLOPE tilt at one frequency.
    inline float gainDb (int rangeIndex, int slopeIndex, float hz) noexcept
    {
        const float shift = (float) rangeSteps[(size_t) clampRange (rangeIndex)];
        const float slope = slopeSteps[(size_t) clampSlope (slopeIndex)];

        if (slope <= 0.0f || hz <= 0.0f)
            return shift;

        return shift - slope * std::log2 (hz / tiltPivotHz);
    }

    inline juce::String rangeLabel (int index)
    {
        const int value = rangeSteps[(size_t) clampRange (index)];
        return value > 0 ? "+" + juce::String (value) : juce::String (value);
    }

    inline juce::String slopeLabel (int index)
    {
        const float value = slopeSteps[(size_t) clampSlope (index)];

        if (value <= 0.0f)
            return "0";

        return value == std::floor (value) ? juce::String ((int) value)
                                           : juce::String (value, 1);
    }
}
