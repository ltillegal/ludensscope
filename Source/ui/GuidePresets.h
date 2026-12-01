#pragma once

#include <vector>

struct GuideZone
{
    const char* name;
    float low;
    float high;
};

struct GuidePreset
{
    const char* name;
    std::vector<GuideZone> zones;
};

// A guide set is a contiguous partition of 20 Hz - 20 kHz: each band starts
// where the previous one ends, so the spectrum is fully covered, nothing is
// painted twice and Shift/Alt-click solos exactly one range. Boundaries follow
// the usual mixing ranges (sub 20-60, kick 30-150, bass guitar 41-250, snare
// body 120-200, vocal presence 2-5k) rather than one published chart; the
// genre-specific splits are a product decision.
inline const std::vector<GuidePreset>& guidePresets()
{
    static const std::vector<GuidePreset> presets = {
        { "General", {
            { "SUB",     20.0f,    60.0f },
            { "KICK",    60.0f,   120.0f },
            { "BASS",   120.0f,   250.0f },
            { "SNARE",  250.0f,   500.0f },
            { "VOX",    500.0f,  2000.0f },
            { "PRES",  2000.0f,  6000.0f },
            { "AIR",   6000.0f, 20000.0f },
        } },
        { "EDM", {
            { "SUB",     20.0f,    50.0f },
            { "KICK",    50.0f,   110.0f },
            { "BASS",   110.0f,   250.0f },
            { "LOWMID", 250.0f,   600.0f },
            { "LEAD",   600.0f,  3000.0f },
            { "HATS",  3000.0f, 12000.0f },
            { "AIR",  12000.0f, 20000.0f },
        } },
        { "Hip-Hop", {
            { "SUB",     20.0f,    50.0f },
            { "808",     50.0f,   100.0f },
            { "KICK",   100.0f,   180.0f },
            { "SNARE",  180.0f,   500.0f },
            { "VOX",    500.0f,  3000.0f },
            { "HATS",  3000.0f, 12000.0f },
            { "AIR",  12000.0f, 20000.0f },
        } },
        { "Rock", {
            { "SUB",     20.0f,    50.0f },
            { "KICK",    50.0f,   100.0f },
            { "BASS",   100.0f,   250.0f },
            { "GTR",    250.0f,  2000.0f },
            { "VOX",   2000.0f,  5000.0f },
            { "CYMB",  5000.0f, 12000.0f },
            { "AIR",  12000.0f, 20000.0f },
        } },
        { "Acoustic", {
            { "LOW",     20.0f,   120.0f },
            { "BODY",   120.0f,   400.0f },
            { "MID",    400.0f,  2000.0f },
            { "PRES",  2000.0f,  6000.0f },
            { "AIR",   6000.0f, 20000.0f },
        } },
        { "Pop", {
            { "SUB",     20.0f,    60.0f },
            { "KICK",    60.0f,   120.0f },
            { "BASS",   120.0f,   260.0f },
            { "SNARE",  260.0f,   600.0f },
            { "VOX",    600.0f,  3000.0f },
            { "PRES",  3000.0f,  8000.0f },
            { "AIR",   8000.0f, 20000.0f },
        } },
        { "Metal", {
            { "SUB",     20.0f,    50.0f },
            { "KICK",    50.0f,   110.0f },
            { "BASS",   110.0f,   250.0f },
            { "GTR",    250.0f,  1200.0f },
            { "VOX",   1200.0f,  4000.0f },
            { "CYMB",  4000.0f, 12000.0f },
            { "AIR",  12000.0f, 20000.0f },
        } },
        { "Jazz", {
            { "LOW",     20.0f,    80.0f },
            { "BASS",    80.0f,   250.0f },
            { "PIANO",  250.0f,  1500.0f },
            { "HORN",  1500.0f,  4000.0f },
            { "BRUSH", 4000.0f, 10000.0f },
            { "AIR",  10000.0f, 20000.0f },
        } },
        { "Orchestral", {
            { "LOW",     20.0f,    80.0f },
            { "CELLO",   80.0f,   250.0f },
            { "STRINGS",250.0f,  2000.0f },
            { "BRASS", 2000.0f,  6000.0f },
            { "AIR",   6000.0f, 20000.0f },
        } },
        { "Lo-Fi", {
            { "SUB",     20.0f,    60.0f },
            { "KICK",    60.0f,   120.0f },
            { "BASS",   120.0f,   250.0f },
            { "MID",    250.0f,  1000.0f },
            { "VOX",   1000.0f,  3000.0f },
            { "DUST",  3000.0f,  8000.0f },
            { "AIR",   8000.0f, 20000.0f },
        } },
        { "R&B", {
            { "SUB",     20.0f,    50.0f },
            { "808",     50.0f,   100.0f },
            { "KICK",   100.0f,   180.0f },
            { "SNARE",  180.0f,   500.0f },
            { "VOX",    500.0f,  2000.0f },
            { "KEYS",  2000.0f,  6000.0f },
            { "AIR",   6000.0f, 20000.0f },
        } },
    };

    return presets;
}
