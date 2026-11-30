// Сгенерировано Tools/make_loudness_header.py — не править руками.
// Источник: 315 мастеринг-треков из калибровочного набора.
#pragma once

struct GenreLoudness
{
    const char* name;
    const char* label;
    int measured;
    float lufsMedian;
    float lufsLow;
    float lufsHigh;
    float lraMedian;
};

namespace genreLoudness
{
    inline const GenreLoudness pop {
        "POP", "pop", 39,
        -7.48f, -10.34f, -6.37f,
        5.70f
    };

    inline const GenreLoudness country {
        "COUNTRY", "country", 26,
        -7.54f, -9.68f, -6.51f,
        4.65f
    };

    inline const GenreLoudness rock {
        "ROCK", "rock", 38,
        -9.43f, -15.08f, -6.09f,
        5.55f
    };

    inline const GenreLoudness hip_hop {
        "HIP-HOP", "hip-hop", 23,
        -7.60f, -9.17f, -6.55f,
        4.00f
    };

    inline const GenreLoudness r_b {
        "R&B", "r&b", 13,
        -8.62f, -11.37f, -6.89f,
        5.30f
    };

    inline const GenreLoudness latin {
        "LATIN", "latin", 13,
        -15.12f, -17.51f, -7.69f,
        6.20f
    };

    inline const GenreLoudness dance {
        "DANCE", "house", 23,
        -7.93f, -9.76f, -6.95f,
        6.00f
    };

    inline const GenreLoudness jazz {
        "JAZZ", "jazz", 28,
        -12.32f, -16.11f, -9.48f,
        5.40f
    };

    inline const GenreLoudness avant_prog {
        "AVANT/PROG", "prog", 17,
        -13.07f, -16.58f, -10.80f,
        6.80f
    };

    inline const GenreLoudness classical {
        "CLASSICAL", "classical", 25,
        -23.03f, -29.57f, -18.35f,
        11.00f
    };

    inline const GenreLoudness thrash {
        "THRASH", "thrash", 20,
        -9.98f, -14.48f, -6.66f,
        3.05f
    };

    inline const GenreLoudness heavy {
        "HEAVY", "heavy", 2,
        -9.04f, -9.26f, -8.83f,
        2.95f
    };

    inline const GenreLoudness death {
        "DEATH", "death", 10,
        -6.79f, -7.11f, -4.24f,
        1.85f
    };

    inline const GenreLoudness doom_sludge {
        "DOOM/SLUDGE", "doom", 15,
        -8.40f, -9.79f, -6.26f,
        3.30f
    };

    inline const GenreLoudness core {
        "CORE", "core", 8,
        -8.50f, -10.41f, -5.88f,
        5.95f
    };

    inline const GenreLoudness black {
        "BLACK", "black", 8,
        -6.32f, -17.29f, -5.06f,
        2.60f
    };

    inline const GenreLoudness noise_ind {
        "NOISE/IND", "noise", 6,
        -9.30f, -11.24f, -7.24f,
        5.00f
    };

    inline const GenreLoudness afro_dancehall {
        "AFRO/DANCEHALL", "afro", 1,
        -9.15f, -9.15f, -9.15f,
        5.80f
    };

    inline const GenreLoudness* const all[] = {
        &pop,
        &country,
        &rock,
        &hip_hop,
        &r_b,
        &latin,
        &dance,
        &jazz,
        &avant_prog,
        &classical,
        &thrash,
        &heavy,
        &death,
        &doom_sludge,
        &core,
        &black,
        &noise_ind,
        &afro_dancehall,
    };

    inline int count() noexcept { return (int) (sizeof (all) / sizeof (all[0])); }
}  // namespace genreLoudness
