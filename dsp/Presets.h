/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
/* The presets: how each one's tapes are made, how it is played and what machine it runs on. The body curves
 * (Curves.inc) are fitted by tools/fit (dB at 45 frequencies from 50 Hz to 8 kHz). */
#pragma once
#include "Tapes.h"

namespace heul {
struct Preset {
    const char *name, *family;
    int kind;               /* the kind of melancholy (see KINDS) */
    Recipe tape;
    float attack, release;  /* s (the least; ARRIVE and STAY change to them) */
    float shut;             /* Hz: how dark a note begins before it opens with its swell (0: open at once) */
    float wow, wowHz;       /* cents, Hz: the machine's waver, all the notes together */
    float trem, tremHz;     /* dB, Hz */
    float breath;           /* dB: how far the slow breathing swells */
    float drive, top;       /* dB: how hard every key's tape is driven; Hz: where its top is worn off */
    float room, gain;       /* 0..1; dB */
    bool stops;             /* the tape runs out: with the last key let go it slows down and dies */
};
inline const char *const KINDS[] = { "Someone gone", "Something lost", "Nature fading", "Time passing", "Longing", "Static" };

inline const Preset PRESETS[] = {
/*    name                 family       kind   tape: kind   cloud  spread beat  even  low   decay damp stiff knock chime  attack  rel   shut  wow  Hz    trem Hz    breath drive top   room   gain stops */
    { "Platform Nine",     "Reeds",      0, { SUSTAINED, 0.30f,  5,  8,   0,  -5,  0, 0, 0, -60, -60 },   0.35f, 0.30f,  500,  4, 0.55f, 2.0f, 5.6f, 2.0f,  3, 4500, 0.45f, 2.0f, false },
    { "Valley Church",     "Organs",     0, { SUSTAINED, 0.12f,  6,  0,  -8,   0,  0, 0, 0, -60, -60 },   0.30f, 0.60f,    0,  7, 1.70f, 0.8f, 4.2f, 1.5f,  0, 3000, 0.85f, 2.2f, false },
    { "Eight Cellos",      "Strings",    0, { SUSTAINED, 0.55f,  6,  0,   0,   0,  0, 0, 0, -60, -60 },   0.09f, 0.25f,  350, 14, 0.42f, 0,    5,    1.5f,  5, 1900, 0.25f, 2.3f, false },
    { "It Breathes",       "Voices",     1, { SUSTAINED, 0.95f, 24,  0,   0,   0,  0, 0, 0, -60, -60 },   1.05f, 0.10f,  220,  4, 0.60f, 0,    5,    0,     4, 3300, 0.12f, 3.6f, false },
    { "Everyone Left",     "Strings",    4, { SUSTAINED, 0.80f,  9,  0,   0,  -2,  0, 0, 0, -60, -60 },   0.55f, 0.45f,  420,  6, 0.50f, 0,    5,    3.5f,  9, 7500, 0.40f, 3.3f, false },
    { "Sunday Organ",      "Organs",     3, { SUSTAINED, 0.08f,  5,  4,   3,   0,  0, 0, 0, -60, -60 },   0.04f, 0.35f,    0,  2, 0.40f, 0.6f, 5.0f, 0.5f,  1, 5000, 0.50f, 1.8f, false },
    { "The Tape Runs Out", "Everything", 5, { SUSTAINED, 0.80f, 10,  0,   0,   0,  0, 0, 0, -60, -60 },   0.12f, 0.45f,  600,  9, 0.80f, 0,    5,    2.0f, 13, 6500, 0.35f, 4.2f, true },
    { "Snow Bells",        "Bells",      2, { STRUCK,    0.75f,  9,  0,   0,   0, 12, 0.35f, 1, -30, -60 }, 0.003f, 2.2f,  0,  8, 0.95f, 0,    5,    0,     2, 6500, 0.95f, 3.4f, false },
    { "Harp Upstairs",     "Plucked",    3, { STRUCK,    0.12f,  4,  0,  -2,   0,  4.5f, 0.45f, 0, -14, -60 }, 0.002f, 0.5f, 0, 5, 1.40f, 0,   5,    0,     3, 3500, 0.55f, 9.9f, false },
    { "Long Goodbye",      "Strings",    4, { SUSTAINED, 0.65f,  8,  9,   0,   2,  0, 0, 0, -60, -60 },   0.22f, 0.70f,  600,  6, 2.00f, 0,    5,    1.5f,  6, 4000, 0.55f, 2.2f, false },
    { "Bad Nerves",        "Reeds",      5, { SUSTAINED, 0.20f,  5, 11,  -9,  -8,  0, 0, 0, -60, -60 },   0.012f, 0.12f,   0, 16, 0.90f, 4.0f, 7.5f, 0,     8, 5500, 0.20f, 3.2f, false },
    { "Frozen Zither",     "Plucked",    2, { STRUCK,    0.30f,  7,  0,   0, -14, 11, 0.10f, 0, -18, -60 }, 0.003f, 0.6f,  0, 11, 0.50f, 0,    5,    0,     4, 4500, 0.45f, 3.8f, false },
    { "Campfire, Later",   "Plucked",    1, { STRUCK,    0.45f, 13,  0,   0,   2, 10, 0.10f, 0,  -6, -60 }, 0.003f, 0.8f,  0,  8, 0.35f, 0,    5,    0,     8, 6000, 0.65f, 4.6f, false },
    { "Night Shift",       "Bass",       3, { STRUCK,    0.10f,  3,  0,   0,   0, 16, 0.10f, 0, -20, -60 }, 0.012f, 0.18f, 0,  5, 0.60f, 2.2f, 4.6f, 0,     5, 1400, 0.20f, 5.0f, false },
    { "Closing Time",      "Bells",      3, { STRUCK,    0.10f,  3,  0,  -4,   0,  5, 0.60f, 0, -16, -60 }, 0.003f, 0.9f,  0,  3, 0.50f, 3.0f, 3.4f, 0,     2, 2200, 0.60f, 12.2f, false },
    { "Piano Downstairs",  "Pianos",     0, { STRUCK,    0.10f,  2.5f, 0,  0,   0,  5, 0.45f, 0,   4, -60 }, 0.003f, 0.35f, 0,  7, 0.55f, 0,    5,    0,     9, 3000, 0.45f, 8.2f, false },
    { "Drunk Mandolin",    "Plucked",    1, { STRUCK,    0.25f, 11,  0,   0,   0,  9, 0.12f, 0, -10, -60 }, 0.002f, 0.5f,  0, 27, 0.62f, 0,    5,    0,     5, 6500, 0.40f, 3.8f, false },
    { "Clockwork Heart",   "Bells",      5, { STRUCK,    0.15f,  5,  0,   0,   0,  3.2f, 0.25f, 0, -9, -15 }, 0.004f, 0.25f, 0, 6, 1.80f, 0,   5,    0,     3, 4000, 0.35f, 8.8f, false },
    { "Thousand Voices",   "Voices",     4, { SUSTAINED, 0.95f, 20,  0,   0,   0,  0, 0, 0, -60, -60 },   0.16f, 0.50f,  700,  7, 3.00f, 0,    5,    2.0f,  7, 1750, 0.45f, 1.9f, false },
};
constexpr int NPRESETS = (int)(sizeof(PRESETS) / sizeof(PRESETS[0]));
inline const float CURVES[NPRESETS][GRID] = {
#include "Curves.inc"
};
} // namespace heul
