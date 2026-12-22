/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
/* The instruments. Few, and each with a mechanism of its own: who plays, on what, how the note begins, what it does while it
 * is held, and the machine it was recorded on. The body curves (Curves.inc): dB at 45 frequencies from 50 Hz to 8 kHz. */
#pragma once
#include "Tapes.h"

namespace heul {
struct Preset {
    const char *name, *family;
    int kind;               /* the kind of melancholy (see KINDS) */
    Recipe tape;
    float attack, release;  /* s (the least; ARRIVE and STAY change to them) */
    float wow, wowHz;       /* cents, Hz: the machine's waver, all the notes together */
    float trem, tremHz;     /* dB, Hz */
    float breath;           /* dB: how far the slow breathing swells */
    float drive, top;       /* dB: how hard every key's tape is driven; Hz: where its top is worn off */
    float room, gain;       /* 0..1; dB */
    bool stops;             /* the tape runs out: with the last key let go it slows down and dies */
};
inline const char *const KINDS[] = { "Someone gone", "Something lost", "Nature fading", "Time passing", "Longing", "Static" };

inline const Preset PRESETS[] = {
    /* a harmonium in a waiting room: three reeds a key that never quite agree, and tired bellows */
    { "Platform Nine", "Reeds", 0,
      { { REED, 3, 0, 0, 0.21f, 11, 0, 5, 0.03f, 0.10f, 14, 0.75f, 0 }, { REED, 1, -9, 1, 0.33f, 0, 0, 5, 0, 0.14f, 0, 0.5f, 0 }, {}, 1.4f, 5, 0, 0 },
      0.006f, 0.22f,  3, 0.55f,  1.2f, 5.6f,  1.5f,  3, 4500,  0.40f, 2.9f, false },
    /* pipes: the octave speaks first, then the note under it; a second rank far behind */
    { "Valley Church", "Organs", 0,
      { { PIPE, 2, 0, 0, 0, 2.5f, 0, 5, 0.02f, 0.16f, 22, 0.15f, 0 }, { PIPE, 2, -7, 1, 0, 3, 0, 5, 0.01f, 0.035f, 0, 0.1f, 0 }, {}, 1.4f, 3, 0, 0 },
      0.008f, 0.60f,  5, 1.70f,  0.8f, 4.2f,  1.0f,  0, 3000,  0.85f, 3.7f, false },
    /* eight players: every one enters when he can, finds the pitch from below, and only then dares a vibrato */
    { "Eight Cellos", "Strings", 0,
      { { BOW, 8, 0, 0, 0.13f, 7, 13, 5.1f, 0.09f, 0.16f, 38, 0.80f, 0 }, {}, {}, 1.6f, 7, 0, 0 },
      0.004f, 0.28f,  5, 0.42f,  0, 5,  1.5f,  4, 2600,  0.30f, 3.4f, false },
    /* one singing blade: hardly a partial above the note, the hand shakes, the pitch is searched for */
    { "Everyone Left", "Voices", 4,
      { { BLADE, 1, 0, 0, 0, 0, 34, 5.6f, 0, 0.20f, 130, 0.65f, 0 }, { BLADE, 2, -15, 1, 0, 5, 22, 4.8f, 0.1f, 0.5f, 60, 0.5f, 0.6f }, {}, 1.7f, 3, 0, 0 },
      0.010f, 0.55f,  7, 0.50f,  0, 5,  2.5f,  2, 5200,  0.75f, 4.1f, false },
    /* a choir that begins with closed lips and opens to an ah it does not quite reach */
    { "Thousand Voices", "Voices", 4,
      { { THROAT, 9, 0, 0, 0, 10, 21, 5.3f, 0.12f, 0.30f, 45, 0.55f, 0 }, { THROAT, 3, -8, -1, 0, 6, 12, 4.7f, 0.10f, 0.45f, 30, 0.4f, 0 }, {}, 1.8f, 3, 1.0f, 3.7f },
      0.010f, 0.50f,  4, 0.40f,  0, 5,  1.5f,  2, 5200,  0.60f, 2.4f, false },
    /* the whole orchestra on the end of a reel */
    { "The Tape Runs Out", "Everything", 5,
      { { BOW, 6, 0, 0, 0.21f, 9, 15, 5.4f, 0.05f, 0.08f, 25, 0.7f, 0 }, { REED, 4, -3, -1, 0.40f, 6, 5, 4.6f, 0.05f, 0.09f, 20, 0.5f, 0 }, {}, 1.5f, 6, 0, 0 },
      0.004f, 0.45f,  11, 0.80f,  0, 5,  2.0f,  11, 5000,  0.35f, 5.1f, true },
    /* felt, three strings, the wood of the house in between */
    { "Piano Downstairs", "Pianos", 0,
      { {}, {}, { 0, 0, 3, false, 0.12f, 900, 9, 0.30f, -11, 1.8f, 1, -6 }, 0, 6, 0, 0 },
      0, 0.22f,  5, 0.55f,  0, 5,  0,  5, 3400,  0.40f, 6.4f, false },
    /* one struck note, and someone bows the string on when it should be over */
    { "Nobody Home", "Pianos", 1,
      { { BOW, 4, 0, 0, 0.45f, 5, 7, 4.4f, 0.2f, 0.4f, 0, 0.6f, 1.9f }, { BLADE, 2, -10, 1, 0, 4, 12, 4.9f, 0.2f, 0.4f, 0, 0.6f, 2.2f }, { 9, 0, 3, false, 0.10f, 1400, 3.6f, 0.25f, -9, 2.2f, 1, -12 }, 2.6f, 6, 0, 0 },
      0, 0.90f,  6, 0.35f,  0, 5,  1.0f,  3, 3600,  0.60f, 2.9f, false },
    /* glass and frost: tuned to octaves and fifths, beating slowly */
    { "Snow Bells", "Bells", 2,
      { {}, {}, { 0, 0, 2, true, 0.12f, 5200, 13, 0.34f, -7, 5, 1, -40 }, 0, 2, 0, 0 },
      0, 2.20f,  5, 0.95f,  0, 5,  0,  1, 6000,  0.90f, 5.9f, false },
    /* nylon, a thumb, a warm box */
    { "Campfire, Later", "Plucked", 1,
      { {}, {}, { 0, 0, 2, false, 0.21f, 1900, 5.5f, 0.42f, -15, 1.2f, 0.4f, -14 }, 0, 7, 0, 0 },
      0, 0.35f,  6, 0.35f,  0, 5,  0,  4, 4200,  0.45f, 8.2f, false },
    /* a string plucked low, and a bow that takes it over: the note leans in */
    { "Night Shift", "Bass", 3,
      { { BOW, 2, 0, 0, 0.30f, 3, 5, 4.2f, 0.05f, 0.25f, 0, 0.7f, 0.7f }, { PIPE, 1, -2, 0, 0, 0, 0, 5, 0, 0.05f, 0, 0.2f, 0 }, { 9, 0, 2, false, 0.18f, 700, 2.6f, 0.35f, -12, 1.5f, 1, -8 }, 1.6f, 4, 0, 0 },
      0, 0.16f,  4, 0.60f,  0, 5,  0.5f,  6, 1500,  0.18f, 3.2f, false },
    /* a music box with a bent comb, wound up once too often */
    { "Clockwork Heart", "Bells", 5,
      { {}, {}, { 0, 1, 2, true, 0.12f, 2600, 5.2f, 0.42f, -2, 9, 1, -9 }, 0, 8, 0, 0 },
      0, 0.45f,  13, 1.80f,  0, 5,  0,  0, 4200,  0.40f, 7.0f, false },
};
constexpr int NPRESETS = (int)(sizeof(PRESETS) / sizeof(PRESETS[0]));
/* where the 19 presets of version 1.0 went (projects saved with it open with the nearest one) */
inline int presetOf10(int old)
{
    static const int TO[19] = { 0, 1, 2, 4, 3, 1, 5, 8, 9, 2, 0, 9, 9, 10, 8, 6, 9, 11, 4 };
    return old >= 0 && old < 19 ? TO[old] : 0;
}
inline const float CURVES[NPRESETS][GRID] = {
#include "Curves.inc"
};
} // namespace heul
