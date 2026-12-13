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
// painted twice and Shift/Alt-click solos exactly one range.
//
// The zones are band roles, not exclusive instrument maps. Instruments overlap
// by nature - a bass fundamental runs 41-294 Hz, which is where a kick's
// roundness lives too - so a partition cannot be "the snare" and "the bass" at
// the same time. The names say what usually has its weight in that band, and
// the cut points follow published ranges:
//
//   sub bass 20-60 Hz, bass 60-200 Hz ......... Mastering The Mix EQ cheat sheet
//   kick bottom 50-100, roundness 100-250,
//   snare body 150-250 Hz ...................... Gearspace mixing-frequencies
//   kick 60-100 fundamental, 100-250 body,
//   250-600 cardboard ......................... fadelabs frequency map (2024)
//   voice intelligibility 2.5-5 kHz,
//   vocal presence 2.5-4.5 kHz ................. iZotope; Guitar Center;
//                                                Sweetwater (2024)
//   bass fundamentals 41-294 Hz ................ MIT 21M.380; Focal Press ch.10
//   fundamental ranges per instrument .......... Sound On Sound, Dec 2012
//
// The 2012 chart is kept on purpose: it lists fundamental frequencies, which do
// not age (a bass string has not moved since). What does age is genre practice,
// and that is not taken from any chart - the four modern sets are measured.
//
// The four modern sets below (Drill, Phonk, Hyperpop, Slap House) are different
// in kind: their cut points come from the calibrated genre profiles, measured
// on 132 lossless masters, so they sit where those genres actually carry energy.
inline const std::vector<GuidePreset>& guidePresets()
{
    static const std::vector<GuidePreset> presets = {
        // General makes no instrument claims at all: it is the map you use
        // before you know what is in the track, so the names are the bands
        // themselves. The instrument hints live in the genre sets, where the
        // sources and the measurements actually support them.
        { "General", {
            { "SUB",     20.0f,    60.0f },
            { "BASS",    60.0f,   120.0f },
            { "LOW",    120.0f,   250.0f },
            { "LOWMID", 250.0f,   500.0f },
            { "MID",    500.0f,  1000.0f },
            { "UPMID", 1000.0f,  2500.0f },
            { "PRES",  2500.0f,  5000.0f },
            { "HIMID", 5000.0f, 10000.0f },
            { "AIR",  10000.0f, 20000.0f },
        } },
        { "EDM", {
            { "SUB",     20.0f,    50.0f },
            { "KICK",    50.0f,   110.0f },
            { "BASS",   110.0f,   250.0f },
            { "LOWMID", 250.0f,   600.0f },
            { "MID",    600.0f,  1500.0f },
            { "UPMID", 1500.0f,  3000.0f },
            { "LEAD",  3000.0f,  6000.0f },
            { "HATS",  6000.0f, 12000.0f },
            { "AIR",  12000.0f, 20000.0f },
        } },
        { "Hip-Hop", {
            { "SUB",     20.0f,    40.0f },
            { "808",     40.0f,   100.0f },
            { "KICK",   100.0f,   200.0f },
            { "SNARE",  200.0f,   400.0f },
            { "LOWMID", 400.0f,  1000.0f },
            { "VOX PRS",1000.0f, 2500.0f },
            { "PRES",  2500.0f,  6000.0f },
            { "HATS",  6000.0f, 12000.0f },
            { "AIR",  12000.0f, 20000.0f },
        } },
        { "Rock", {
            { "SUB",     20.0f,    50.0f },
            { "KICK",    50.0f,   100.0f },
            { "BASS",   100.0f,   250.0f },
            { "GTR",    250.0f,   600.0f },
            { "VOX PRS", 600.0f, 2000.0f },
            { "PRES",  2000.0f,  5000.0f },
            { "CYMB",  5000.0f, 10000.0f },
            { "AIR",  10000.0f, 20000.0f },
        } },
        { "Acoustic", {
            { "LOW",     20.0f,   100.0f },
            { "BODY",   100.0f,   300.0f },
            { "MID",    300.0f,  1200.0f },
            { "VOX PRS",1200.0f, 3000.0f },
            { "PRES",  3000.0f,  6000.0f },
            { "AIR",   6000.0f, 12000.0f },
            { "SPARK",12000.0f, 20000.0f },
        } },
        { "Pop", {
            { "SUB",     20.0f,    60.0f },
            { "KICK",    60.0f,   120.0f },
            { "BASS",   120.0f,   250.0f },
            { "LOWMID", 250.0f,   500.0f },
            { "VOX PRS", 500.0f, 1500.0f },
            { "PRES",  1500.0f,  4000.0f },
            { "HIMID", 4000.0f,  8000.0f },
            { "AIR",   8000.0f, 14000.0f },
            { "SPARK",14000.0f, 20000.0f },
        } },
        { "Metal", {
            { "SUB",     20.0f,    50.0f },
            { "KICK",    50.0f,   110.0f },
            { "BASS",   110.0f,   250.0f },
            { "GTR",    250.0f,   800.0f },
            { "GTR HI", 800.0f,  2500.0f },
            { "VOX PRS",2500.0f, 5000.0f },
            { "CYMB",  5000.0f, 10000.0f },
            { "AIR",  10000.0f, 20000.0f },
        } },
        { "Jazz", {
            { "LOW",     20.0f,    80.0f },
            { "BASS",    80.0f,   250.0f },
            { "KEYS",   250.0f,  1200.0f },
            { "BRASS", 1200.0f,  3000.0f },
            { "PRES",  3000.0f,  7000.0f },
            { "BRUSH", 7000.0f, 13000.0f },
            { "AIR",  13000.0f, 20000.0f },
        } },
        { "Orchestral", {
            { "LOW",     20.0f,    80.0f },
            { "CELLO",   80.0f,   300.0f },
            { "STRINGS",300.0f,  1200.0f },
            { "BRASS", 1200.0f,  4000.0f },
            { "PRES",  4000.0f,  9000.0f },
            { "AIR",   9000.0f, 15000.0f },
            { "SPARK",15000.0f, 20000.0f },
        } },
        { "Lo-Fi", {
            { "SUB",     20.0f,    60.0f },
            { "KICK",    60.0f,   150.0f },
            { "LOWMID", 150.0f,   350.0f },
            { "MID",    350.0f,  1200.0f },
            { "VOX PRS",1200.0f, 3000.0f },
            { "DUST",  3000.0f,  8000.0f },
            { "AIR",   8000.0f, 20000.0f },
        } },
        // The modern sets: boundaries follow the calibrated profiles rather
        // than a mixing chart, so the zones line up with what the sleeve shows.
        { "Drill", {
            { "808",     20.0f,    60.0f },
            { "KICK",    60.0f,   110.0f },
            { "BASS",   110.0f,   250.0f },
            { "LOWMID", 250.0f,   600.0f },
            { "VOX PRS", 600.0f, 2500.0f },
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
            { "SPARK",11000.0f, 20000.0f },
        } },
        { "Slap House", {
            { "SUB",     20.0f,    50.0f },
            { "KICK",    50.0f,   110.0f },
            { "BASS",   110.0f,   250.0f },
            { "LOWMID", 250.0f,   600.0f },
            { "MID",    600.0f,  1500.0f },
            { "LEAD",  1500.0f,  4000.0f },
            { "PRES",  4000.0f,  8000.0f },
            { "AIR",   8000.0f, 14000.0f },
            { "TOP",  14000.0f, 20000.0f },
        } },
        // Spoken word: the fundamentals sit at 87-392 Hz, intelligibility at
        // 1-4 kHz, sibilance above 5 kHz, and everything under 80 Hz is rumble
        // from the desk, the stand or the room rather than voice.
        { "Speech", {
            { "RUMBLE",  20.0f,    80.0f },
            { "VOICE",   80.0f,   300.0f },
            { "BODY",   300.0f,   800.0f },
            { "CLARITY", 800.0f,  2000.0f },
            { "PRES",  2000.0f,  5000.0f },
            { "SIBIL", 5000.0f,  9000.0f },
            { "AIR",   9000.0f, 14000.0f },
            { "HISS", 14000.0f, 20000.0f },
        } },
        { "Chillhop", {
            { "SUB",     20.0f,    60.0f },
            { "KICK",    60.0f,   120.0f },
            { "BASS",   120.0f,   250.0f },
            { "LOWMID", 250.0f,   800.0f },
            { "KEYS",   800.0f,  2500.0f },
            { "PRES",  2500.0f,  6000.0f },
            { "AIR",   6000.0f, 12000.0f },
            { "TOP",  12000.0f, 20000.0f },
        } },
        { "R&B", {
            { "SUB",     20.0f,    40.0f },
            { "808",     40.0f,   100.0f },
            { "KICK",   100.0f,   200.0f },
            { "SNARE",  200.0f,   500.0f },
            { "VOX PRS", 500.0f, 2000.0f },
            { "KEYS",  2000.0f,  6000.0f },
            { "AIR",   6000.0f, 13000.0f },
            { "SPARK",13000.0f, 20000.0f },
        } },
    };

    return presets;
}
