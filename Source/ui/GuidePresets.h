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
        // The three modern ones follow the calibrated profiles rather than a
        // mixing chart: the boundaries sit where the measured medians for those
        // genres have their edges, so the zones line up with what the sleeve
        // actually shows (drill and phonk put their 808 around 30-90 Hz, and
        // hyperpop lifts everything above 5 kHz).
        { "Drill", {
            { "808",     20.0f,    60.0f },
            { "KICK",    60.0f,   110.0f },
            { "BASS",   110.0f,   250.0f },
            { "SNARE",  250.0f,   600.0f },
            { "VOX",    600.0f,  2500.0f },
            { "HATS",  2500.0f,  9000.0f },
            { "AIR",   9000.0f, 20000.0f },
        } },
        { "Phonk", {
            { "SUB",     20.0f,    45.0f },
            { "808",     45.0f,    90.0f },
            { "KICK",    90.0f,   160.0f },
            { "SNARE",  160.0f,   400.0f },
            { "VOX",    400.0f,  1800.0f },
            { "LEAD",  1800.0f,  6000.0f },
            { "HATS",  6000.0f, 12000.0f },
            { "AIR",  12000.0f, 20000.0f },
        } },
        { "Hyperpop", {
            { "SUB",     20.0f,    50.0f },
            { "KICK",    50.0f,   120.0f },
            { "BASS",   120.0f,   300.0f },
            { "VOX",    300.0f,  1500.0f },
            { "PRES",  1500.0f,  5000.0f },
            { "AIR",   5000.0f, 11000.0f },
            { "SPARK", 11000.0f, 20000.0f },
        } },
        { "Slap House", {
            { "SUB",     20.0f,    50.0f },
            { "KICK",    50.0f,   110.0f },
            { "BASS",   110.0f,   250.0f },
            { "SNARE",  250.0f,   600.0f },
            { "VOX",    600.0f,  2000.0f },
            { "PRES",  2000.0f,  6000.0f },
            { "AIR",   6000.0f, 20000.0f },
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
