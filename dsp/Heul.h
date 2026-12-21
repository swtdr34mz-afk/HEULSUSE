/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
/* HEULSUSE's sound: every key a physically modelled instrument (a plucked or bowed string, a reed, a flute, a lip
 * buzzing in a horn, a struck bar or bell, a hammered piano string, a sung vowel) that plays like a strip of tape in a
 * tape-replay keyboard: it runs for a fixed time while the key is held, each key its own tape - a little out of tune,
 * wavering, hissing, saturated, its top end worn away. Mono, five notes at a time (the oldest gives way).
 * No samples: everything is computed. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace heul {

constexpr float PI = 3.14159265358979f, TAU = 6.28318530717959f;
constexpr int MAX_NOTES = 5;            /* one handful */
constexpr int SLOTS = 8;                /* stolen notes fade out in a slot of their own */

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }
/* a one-pole's coefficient for a time constant (s): exact, also for very long times */
inline float coef(float seconds, float sr)
{
    if (seconds <= 0.0f) return 1.0f;
    float x = 1.0f / (seconds * sr);
    return x < 1e-4f ? x - 0.5f * x * x : 1.0f - std::exp(-x);
}

struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed = 1) : s(seed ? seed : 1) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }
    float bi() { return uni() * 2.0f - 1.0f; }
};
inline uint32_t hash(uint32_t a, uint32_t b) { uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u); h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; return h; }

/* ------------------------------------------------------------------------------ building blocks --- */
struct Delay {
    std::vector<float> buf;
    int w = 0, mask = 0;
    void init(int maxLen)
    {
        int n = 1;
        while (n < maxLen + 4) n <<= 1;
        buf.assign((size_t)n, 0.0f); mask = n - 1; w = 0;
    }
    void clear() { std::fill(buf.begin(), buf.end(), 0.0f); }
    void push(float x) { buf[(size_t)w] = x; w = (w + 1) & mask; }
    /* d samples back (1 = the last one pushed), linear */
    float read(float d) const
    {
        d = clampf(d, 1.0f, (float)mask - 2.0f);
        int i = (int)d; float f = d - (float)i;
        float a = buf[(size_t)((w - i) & mask)], b = buf[(size_t)((w - i - 1) & mask)];
        return a + (b - a) * f;
    }
};
struct OnePole {            /* lowpass */
    float a = 1.0f, z = 0.0f;
    void setHz(float hz, float sr) { a = 1.0f - std::exp(-TAU * clampf(hz, 5.0f, sr * 0.49f) / sr); }
    float run(float x) { z += a * (x - z); return z; }
};
struct DcBlock {
    float x1 = 0, y1 = 0, r = 0.995f;
    float run(float x) { float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
};
/* a two-pole resonator (a mode, a formant, a body resonance) */
struct Reso {
    float b0 = 0, a1 = 0, a2 = 0, y1 = 0, y2 = 0;
    void set(float hz, float bwHz, float sr, float gain = 1.0f)
    {
        hz = clampf(hz, 10.0f, sr * 0.45f);
        float r = std::exp(-PI * std::max(0.5f, bwHz) / sr);
        a1 = -2.0f * r * std::cos(TAU * hz / sr); a2 = r * r;
        b0 = (1.0f - r * r) * 0.5f * gain;
    }
    /* for a struck mode: an impulse rings with the amplitude gain */
    void setImpulse(float hz, float bwHz, float sr, float gain)
    {
        hz = clampf(hz, 10.0f, sr * 0.45f);
        float r = std::exp(-PI * std::max(0.05f, bwHz) / sr), w = TAU * hz / sr;
        a1 = -2.0f * r * std::cos(w); a2 = r * r;
        b0 = gain * std::sin(w);
    }
    float run(float x) { float y = b0 * x - a1 * y1 - a2 * y2; y2 = y1; y1 = y; return y; }
    void clear() { y1 = y2 = 0; }
};
/* a state-variable filter (Simper's) for the panel's two filters */
struct Svf {
    float ic1 = 0, ic2 = 0, g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    void set(float hz, float q, float sr)
    {
        g = std::tan(PI * clampf(hz, 10.0f, sr * 0.45f) / sr); k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void run(float v0, float &lp, float &hp)
    {
        float v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        lp = v2; hp = v0 - k * v1 - v2;
    }
};

/* ------------------------------------------------------------------------------ the presets --- */
enum Model { PLUCK, BOW, REED, FLUTE, HORN, BAR, PIANO, VOICE, NMODELS };
/* each model's level, so that the presets start out alike (dB) */
inline const float MODEL_DB[NMODELS] = { 16.0f, -18.0f, 0.0f, -10.0f, -16.0f, 8.0f, 6.0f, -21.0f };

struct Preset {
    const char *name, *family;
    int kind;                       /* the kind of melancholy (see KINDS) */
    Model model;
    /* the instrument */
    float bright, decay, shape, pressure, extra;   /* the model's own: see each model */
    /* the tape */
    float length;                   /* the strip's length (s) */
    float attack, release;          /* the tape's own swell and fade (s), under WAITING / LINGER */
    float wow, flutter;             /* cents */
    float detune;                   /* each key off by up to this (cents) */
    float hiss, sat, tone;          /* hiss (dB under the note), saturation 0..1, the worn top (Hz) */
    float room;                     /* 0..1 */
    int low, high;                  /* the keys that have a tape (MIDI) */
    float gain;                     /* dB */
    int restart;                    /* 1: the tape runs backwards (a struck sound swelling up to its strike) */
};

/* the kinds of melancholy, the order of the presets */
inline const char *const KINDS[] = { "Someone gone", "Something lost", "Nature fading", "Time passing", "Longing", "Static" };

/*            name                family     kind model  bright decay shape press extra   len  att   rel   wow  flut det  hiss  sat  tone   room  lo  hi  gain restart */
inline const Preset PRESETS[] = {
    { "Empty Chair",      "Strings",   0, BOW,   0.45f, 0.0f, 0.13f, 0.62f, 0.0f,  9.0f, 1.6f, 1.8f, 14, 4, 9,  -30, 0.35f, 3200, 0.30f, 41, 72, 0, 0 },
    { "Cello Letter",     "Strings",   0, BOW,   0.35f, 0.0f, 0.10f, 0.70f, 0.0f, 11.0f, 0.9f, 2.4f, 10, 3, 6,  -32, 0.30f, 2400, 0.25f, 36, 64, 0, 0 },
    { "Mother's Organ",   "Organs",    0, REED,  0.55f, 0.0f, 0.62f, 0.55f, 0.3f, 12.0f, 0.5f, 1.2f, 18, 5, 12, -28, 0.40f, 2600, 0.25f, 41, 72, -1, 0 },
    { "Choir of Ghosts",  "Voices",    0, VOICE, 0.40f, 0.0f, 0.30f, 0.50f, 0.0f, 10.0f, 2.4f, 2.6f, 16, 4, 14, -26, 0.30f, 3000, 0.40f, 43, 74, 0, 0 },
    { "Broken Upright",   "Pianos",    1, PIANO, 0.55f, 7.0f, 0.55f, 0.50f, 0.6f,  8.0f, 0.0f, 0.9f, 12, 3, 16, -30, 0.35f, 3600, 0.20f, 36, 72, 0, 0 },
    { "Reversed Piano",   "Pianos",    1, PIANO, 0.45f, 6.0f, 0.50f, 0.50f, 0.4f,  6.0f, 3.2f, 0.6f, 12, 3, 10, -28, 0.35f, 3000, 0.25f, 41, 72, 0, 1 },
    { "Music Box Attic",  "Bells",     1, BAR,   0.65f, 3.5f, 0.20f, 0.60f, 0.0f,  6.0f, 0.0f, 1.5f, 20, 6, 18, -28, 0.30f, 3200, 0.30f, 55, 84, -2, 0 },
    { "Mandolin at Dusk", "Plucked",   1, PLUCK, 0.55f, 3.0f, 0.18f, 0.40f, 0.6f,  5.0f, 0.0f, 0.7f, 10, 4, 10, -30, 0.30f, 3000, 0.20f, 48, 79, 0, 0 },
    { "Rain Reeds",       "Reeds",     2, REED,  0.35f, 0.0f, 0.35f, 0.72f, 0.0f,  9.0f, 0.8f, 1.5f, 12, 3, 8,  -30, 0.30f, 2800, 0.30f, 46, 77, 0, 0 },
    { "Last Birdsong",    "Woodwinds", 2, FLUTE, 0.40f, 0.0f, 0.45f, 0.62f, 0.2f,  8.0f, 1.0f, 1.6f, 16, 5, 10, -26, 0.20f, 3200, 0.35f, 55, 86, -1, 0 },
    { "Glacier Bells",    "Bells",     2, BAR,   0.40f, 7.0f, 0.70f, 0.40f, 0.0f, 12.0f, 0.0f, 3.0f, 10, 3, 8,  -32, 0.25f, 3000, 0.40f, 41, 72, -1, 0 },
    { "Fog Horn",         "Brass",     2, HORN,  0.35f, 0.0f, 0.40f, 0.60f, 0.0f,  9.0f, 1.4f, 2.0f, 10, 3, 6,  -30, 0.40f, 1800, 0.35f, 29, 60, 0, 0 },
    { "Trumpet in Fog",   "Brass",     3, HORN,  0.55f, 0.0f, 0.55f, 0.66f, 0.0f,  7.0f, 0.4f, 1.2f, 14, 4, 10, -28, 0.45f, 2600, 0.30f, 46, 74, -1, 0 },
    { "Old Guitar",       "Plucked",   3, PLUCK, 0.40f, 6.0f, 0.25f, 0.50f, 0.9f,  8.0f, 0.0f, 1.2f, 12, 3, 12, -30, 0.30f, 3000, 0.25f, 40, 71, 0, 0 },
    { "Faded Photograph", "Voices",    3, VOICE, 0.30f, 0.0f, 0.75f, 0.45f, 0.0f, 12.0f, 3.0f, 3.0f, 20, 5, 18, -24, 0.25f, 2200, 0.40f, 41, 72, 0, 0 },
    { "Vibes Remembered", "Bells",     3, BAR,   0.50f, 5.0f, 0.45f, 0.45f, 0.0f,  8.0f, 0.0f, 2.0f, 14, 5, 6,  -30, 0.30f, 3400, 0.30f, 48, 79, 0, 0 },
    { "Letter Unsent",    "Strings",   4, BOW,   0.55f, 0.0f, 0.16f, 0.55f, 0.0f, 10.0f, 2.8f, 3.0f, 18, 5, 12, -28, 0.30f, 3600, 0.40f, 48, 79, -1, 0 },
    { "Harmonium Hymn",   "Organs",    4, REED,  0.70f, 0.0f, 0.80f, 0.50f, 0.6f, 11.0f, 0.6f, 1.6f, 14, 4, 10, -28, 0.45f, 3000, 0.30f, 41, 72, -2, 0 },
    { "Bass of Regret",   "Bass",      4, PLUCK, 0.30f, 5.0f, 0.30f, 0.50f, 0.0f,  7.0f, 0.0f, 0.8f, 10, 3, 6,  -32, 0.45f, 1600, 0.10f, 28, 55, 2, 0 },
    { "Lullaby Flute",    "Woodwinds", 4, FLUTE, 0.55f, 0.0f, 0.30f, 0.70f, 0.4f,  7.0f, 0.4f, 1.4f, 14, 5, 8,  -28, 0.25f, 3600, 0.30f, 55, 84, -1, 0 },
    { "Cathedral Ahh",    "Voices",    5, VOICE, 0.55f, 0.0f, 0.05f, 0.55f, 0.0f, 12.0f, 1.8f, 2.5f, 12, 3, 10, -28, 0.30f, 3800, 0.50f, 48, 79, -2, 0 },
    { "Tape Ending",      "Misc",      5, BOW,   0.30f, 0.0f, 0.10f, 0.80f, 1.0f,  6.0f, 0.3f, 1.0f, 40, 9, 20, -22, 0.55f, 2000, 0.30f, 36, 67, 0, 0 },
};
constexpr int NPRESETS = (int)(sizeof(PRESETS) / sizeof(PRESETS[0]));

/* ------------------------------------------------------------------------------ the controls --- */
struct Controls {
    float darkness = 0;     /* 0..1: down to -3 octaves */
    float context = 0;      /* 0..1: the tape's spin-up and how unsteady it runs */
    float waiting = 0;      /* 0..1: the swell (attack) */
    float linger = 0.3f;    /* 0..1: the fade (release); 1: the tape replays, the note stays */
    float clouding = 0;     /* 0..1: the lowpass closes */
    float stress = 0;       /* 0..1: its resonance */
    float weight = 0;       /* 0..1: the highpass opens */
    float focus = 0;        /* 0..1: its resonance */
    float looming = 0.8f;   /* 0..1: the level (1: pulled all the way towards you) */
    int altitude = 0;       /* octaves -3..+3 */
    float bend = 0;         /* -1..1 */
    int preset = 0;
};

inline float waitingSeconds(float v) { return 0.002f + 7.0f * v * v * v; }
inline float lingerSeconds(float v) { return 0.03f + 14.0f * v * v * v; }
constexpr float LINGER_LOOP = 0.985f;     /* from here on the tape replays */

/* ------------------------------------------------------------------------------ one tape --- */
struct Voice {
    float sr = 48000;
    bool active = false, held = false, stolen = false;
    int note = -1;
    uint64_t age = 0;
    const Preset *p = nullptr;
    float baseHz = 220;        /* with the key's own detune */
    float t = 0;               /* time on the tape (s) */
    float amp = 0;             /* the swell / fade */
    float relCoef = 0;
    float exc = 0;             /* the player's breath / bow / voice (sustained models) */
    float spin = 1;            /* the tape's spin-up (a speed factor) */
    float radio = 0;           /* 0..1: off the tape's end (the radio between stations) */
    Rng rng{ 1 };
    /* the tape's waver */
    float wowPh = 0, wowRate = 0.5f, wowWalk = 0, flutPh = 0, wowSeed = 0;
    /* models */
    Delay d1, d2;
    OnePole lp1, lp2;
    DcBlock dc;
    Reso body[3];
    static constexpr int NMODE = 24;
    Reso mode[NMODE];
    float modeHz[NMODE], modeGain[NMODE];
    int nModes = 0;
    float excPos = 0;          /* the strike's pulse position (s) */
    float glot[3] = {}, vib = 0;   /* the voices' glottis phases, vibrato phase */
    float curHz = 0;           /* the pitch the struck modes were set for */
    Reso formant[5];
    float vowelPh = 0;
    float lipZ1 = 0, lipZ2 = 0, lipX1 = 0, lipX2 = 0;
    /* after the model: tape colour */
    OnePole toneLp, toneLp2, hissLp, hissLp2;
    float gate = 0;            /* the tape is running (the hiss)*/
    float hissHp = 0;
    float radioPh = 0, radioSweep = 0, radioZ = 0;
    Reso radioBp;
    float lpZ = 0, modelGain = 1, subPh = 0, subEnv = 0;

    void prepare(float rate)
    {
        sr = rate;
        int maxLen = (int)(sr / 8.0f) + 8;      /* down to 8 Hz (DARKNESS takes A0 three octaves down) */
        d1.init(maxLen); d2.init(maxLen);
    }

    void start(int n, const Preset &pr, uint64_t when, uint32_t seed)
    {
        p = &pr; note = n; age = when; active = true; held = true; stolen = false;
        t = 0; amp = 0; exc = 0; spin = 1; excPos = 0; glot[0] = glot[1] = glot[2] = 0; vowelPh = 0; vib = 0;
        rng = Rng(seed);
        uint32_t kh = hash((uint32_t)n, (uint32_t)(&pr - PRESETS) + 77u);
        float det = ((float)(kh & 0xffff) / 65535.0f * 2.0f - 1.0f) * pr.detune * 0.25f;
        baseHz = 440.0f * std::pow(2.0f, ((float)n - 69.0f + det / 100.0f) / 12.0f);
        wowPh = rng.uni() * TAU; wowRate = 0.35f + 0.5f * rng.uni(); flutPh = rng.uni() * TAU; wowWalk = 0;
        wowSeed = rng.uni();
        d1.clear(); d2.clear(); lp1.z = lp2.z = 0; lpZ = 0; subPh = 0; subEnv = 0; dc = DcBlock();
        lipZ1 = lipZ2 = lipX1 = lipX2 = 0;
        for (auto &b : body) b.clear();
        for (auto &m : mode) m.clear();
        for (auto &f : formant) f.clear();
        toneLp.z = toneLp2.z = 0; hissLp.z = hissLp2.z = 0; gate = 0; hissHp = 0; radioZ = 0; radioBp.clear();
        radioPh = rng.uni() * TAU; radioSweep = rng.uni();
        /* off the strip: the keys beyond the tapes */
        int dist = n < pr.low ? pr.low - n : (n > pr.high ? n - pr.high : 0);
        radio = dist <= 0 ? 0.0f : clampf(0.45f + 0.3f * (float)(dist - 1), 0.0f, 1.0f);
        curHz = baseHz;
        modelGain = dbToGain(MODEL_DB[pr.model]);
        setupModel(baseHz);
    }
    void release() { held = false; }
    void steal() { held = false; stolen = true; }

    /* the parts that depend on the pitch: rebuilt now and then while it wavers */
    void setupModel(float f)
    {
        const Preset &P = *p;
        if (P.model == BAR) {
            /* a struck bar or bell: inharmonic modes. shape 0: a bar (vibraphone/marimba), 1: a bell (with the hum and the
               minor third that makes bells sad) */
            static const float barR[] = { 1.0f, 3.99f, 9.85f, 15.3f, 22.0f, 2.76f, 5.40f, 8.93f };
            static const float bellR[] = { 0.5f, 1.0f, 1.19f, 1.5f, 2.0f, 2.51f, 2.66f, 3.01f, 4.1f, 5.4f };
            nModes = 0;
            float sh = P.shape;
            int nb = sh < 0.5f ? 5 : 8;
            for (int i = 0; i < (sh < 0.5f ? nb : 10) && nModes < NMODE; i++) {
                float r = sh < 0.5f ? barR[i] : bellR[i];
                if (sh >= 0.5f && sh < 0.8f && i == 0) r = 0.5f;
                modeHz[nModes] = f * r;
                modeGain[nModes] = (sh < 0.5f ? 1.0f / (1.0f + (float)i * 1.4f) : (i == 1 ? 1.0f : 0.55f / (1.0f + 0.25f * (float)i))) * (r * f > sr * 0.42f ? 0.0f : 1.0f);
                nModes++;
            }
            for (int i = 0; i < nModes; i++) {
                float dec = P.decay * (1.0f / (0.6f + 0.25f * modeHz[i] / f)) * (i == 0 && sh >= 0.5f ? 1.6f : 1.0f);
                float bw = 1.0f / (PI * std::max(0.05f, dec / 6.9f));
                mode[i].setImpulse(modeHz[i], bw, sr, modeGain[i]);
            }
        } else if (P.model == PIANO) {
            /* a hammered string: stiff (inharmonic) partials, two strings a key a hair apart (the beating) */
            nModes = 0;
            float B = 0.00012f + 0.0004f * P.extra * (f / 400.0f);
            for (int k = 1; k <= 11 && nModes + 1 < NMODE; k++) {
                float fk = f * (float)k * std::sqrt(1.0f + B * (float)(k * k));
                if (fk > sr * 0.42f) break;
                float g = 1.0f / std::pow((float)k, 0.9f + 0.6f * (1.0f - P.bright));
                for (int s = 0; s < 2; s++) {
                    float cents = (s ? 1.0f : -1.0f) * (0.8f + 2.0f * P.extra);
                    modeHz[nModes] = fk * std::pow(2.0f, cents / 1200.0f);
                    modeGain[nModes] = g * 0.5f;
                    float dec = P.decay * (1.6f / (1.0f + 0.35f * (float)k)) * (f < 200 ? 1.4f : 1.0f);
                    float bw = 1.0f / (PI * std::max(0.05f, dec / 6.9f));
                    mode[nModes].setImpulse(modeHz[nModes], bw, sr, modeGain[nModes]);
                    nModes++;
                }
            }
        } else if (P.model == VOICE) {
            /* the vowel: shape 0 "oo", 0.5 "oh", 1 "ah" */
            setVowel(P.shape);
        } else {
            /* a body for the strings and the plucked ones: a few broad wooden resonances */
            float bodyHz[3] = { 110.0f, 280.0f, 520.0f };
            if (P.model == BOW && f < 160.0f) { bodyHz[0] = 80; bodyHz[1] = 200; bodyHz[2] = 420; }
            for (int i = 0; i < 3; i++) body[i].set(bodyHz[i] * (P.model == PLUCK ? 1.6f : 1.0f), bodyHz[i] * 0.45f, sr, 1.0f);
            if (P.model == HORN) body[0].set(1100.0f + 600.0f * P.bright, 900.0f, sr, 1.0f);
        }
    }
    void setVowel(float v)
    {
        /* oo, oh, ah (formants of a choir voice) */
        static const float F[3][5] = { { 325, 700, 2530, 3500, 4950 }, { 400, 750, 2400, 2600, 2900 }, { 650, 1080, 2650, 2900, 3250 } };
        static const float A[3][5] = { { 1, 0.16f, 0.04f, 0.02f, 0.01f }, { 1, 0.28f, 0.08f, 0.1f, 0.01f }, { 1, 0.5f, 0.45f, 0.4f, 0.08f } };
        float x = clampf(v, 0.0f, 1.0f) * 2.0f;
        int i = std::min(1, (int)x); float fr = x - (float)i;
        for (int k = 0; k < 5; k++) {
            float hz = F[i][k] + (F[i + 1][k] - F[i][k]) * fr, a = A[i][k] + (A[i + 1][k] - A[i][k]) * fr;
            formant[k].set(hz, 60.0f + hz * 0.06f, sr, a * 3.0f);
        }
    }

    /* one sample of the instrument at frequency f (with the tape's speed in it) */
    float model(float f, float breath)
    {
        const Preset &P = *p;
        switch (P.model) {
        case PLUCK: {
            /* Karplus-Strong with a plucked (not struck) start: a soft noise burst, combed at the plucking point */
            float L = sr / f;
            float in = 0;
            if (excPos < L) {
                float x = rng.bi();
                in = x * (1.0f - P.shape * 0.6f);
                excPos += 1.0f;
            }
            float y = d1.read(L - 0.5f);
            float loss = std::pow(0.001f, 1.0f / (f * std::max(0.2f, P.decay)));
            float damp = 0.5f * (1.0f - P.bright);          /* 0: bright, 0.5: the plain average */
            float fb = ((1.0f - damp) * y + damp * lpZ) * loss;
            lpZ = y;
            d1.push(fb + in * 0.5f);
            float o = y;
            float b = body[0].run(o) * 0.5f + body[1].run(o) * 0.35f + body[2].run(o) * 0.2f;
            return o * 0.7f + b * (0.4f + 0.6f * P.extra);
        }
        case BOW: {
            /* a bowed string (two delay lines meeting at the bow, the bow's stick-slip friction) */
            float L = sr / f - 3.0f;
            float beta = P.shape;
            float bridgeRefl = -lp1.run(d2.read(L * beta)) * 0.995f;
            float nutRefl = -d1.read(L * (1.0f - beta));
            float sv = bridgeRefl + nutRefl;
            float bowV = 0.03f + 0.22f * P.pressure * breath;
            float dv = bowV - sv;
            float slope = 5.0f - 4.0f * P.pressure;
            float s = (dv + 0.001f) * slope;
            float tbl = std::pow(std::abs(s) + 0.75f, -4.0f); if (tbl > 1.0f) tbl = 1.0f;
            float nv = dv * tbl * breath;
            d1.push(bridgeRefl + nv);
            d2.push(nutRefl + nv);
            lp1.setHz(1800.0f + 5000.0f * P.bright, sr);
            float o = d2.read(1.0f);
            if (P.extra > 0.5f) o += rng.bi() * 0.02f * breath;          /* (worn: the bow's hair scratches) */
            float b = body[0].run(o) + body[1].run(o) * 0.7f + body[2].run(o) * 0.4f;
            return o * 0.6f + b * 0.9f;
        }
        case REED: {
            /* a reed on a bore: the clarinet's; extra: the free reed of a harmonium (brighter, a wider bore) */
            float L = sr / f * 0.5f - 1.5f;
            float br = breath * (0.62f + 0.4f * P.pressure) + rng.bi() * 0.012f * breath;
            float bore = d1.read(L);
            lp1.setHz(900.0f + 4500.0f * P.bright, sr);
            float refl = -0.95f * lp1.run(bore);
            float pd = refl - br;
            float rt = clampf(0.7f - (0.24f + 0.12f * P.shape) * pd, -1.0f, 1.0f);
            d1.push(br + pd * rt);
            return dc.run(bore) * 0.9f;
        }
        case FLUTE: {
            /* a jet over a bore (STK's flute) */
            float L = sr / f - 2.0f;
            float pole = 0.7f - 0.1f * 22050.0f / sr - 0.15f * (P.bright - 0.5f);
            lpZ = (1.0f - pole) * d2.read(L) + pole * lpZ;
            float temp = dc.run(lpZ);
            float br = breath * (0.9f + 0.25f * P.pressure) * (1.0f + rng.bi() * (0.04f + 0.06f * P.extra))
                     * (1.0f + 0.02f * std::sin(vib));
            vib += TAU * 4.8f / sr;
            float pd = br - 0.5f * temp;
            d1.push(pd);
            float jet = d1.read(L * (0.30f + 0.08f * P.shape));
            jet = clampf(jet * (jet * jet - 1.0f), -1.0f, 1.0f);
            float o = jet + 0.5f * temp;
            d2.push(o);
            return d2.read(1.0f) * 0.9f;
        }
        case HORN: {
            /* lips on a mouthpiece, a bore, the bell: a valve that opens with the pressure (blown harder, brighter) */
            float L = sr / f * 0.5f - 1.5f;
            float br = breath * (0.7f + 0.45f * P.pressure) * (1.0f + rng.bi() * 0.01f);
            float bore = d1.read(L);
            lp1.setHz(500.0f + 3500.0f * P.bright * breath, sr);
            float refl = -0.96f * lp1.run(bore);
            float pd = refl - br;
            float lip = clampf(0.6f - 0.42f * pd, -1.0f, 1.0f);
            lip = lip * lip * (lip > 0 ? 1.0f : -1.0f);
            d1.push(br + pd * lip);
            float o = dc.run(bore);
            return o * 0.8f + body[0].run(o) * 0.6f;
        }
        case BAR:
        case PIANO: {
            /* the strike: a raised-cosine pulse (a soft mallet or felt hammer), a little noise */
            float in = 0;
            float width = (P.model == PIANO ? 0.0012f + 0.003f * (1.0f - P.bright) : 0.0008f + 0.004f * (1.0f - P.bright)) * sr;
            if (P.restart) {
                /* the tape played backwards: the strings' ring swells up to where the hammer was */
                float u = clampf(t / std::max(0.2f, P.length), 0.0f, 1.0f);
                in = rng.bi() * 0.06f * u * u * u * width * 0.5f;
            } else if (excPos < width) {
                in = 0.5f - 0.5f * std::cos(TAU * excPos / width);
                in += rng.bi() * 0.15f * P.bright;
                excPos += 1.0f;
            }
            float o = 0;
            for (int i = 0; i < nModes; i++) o += mode[i].run(in);
            return o * (2.0f / std::max(1.0f, width)) * (P.model == PIANO ? 0.9f : 0.8f);
        }
        case VOICE: {
            /* a voice: a glottal pulse with its tiny unsteadiness, breath noise, the vowel's formants; three singers */
            float o = 0;
            for (int k = 0; k < 3; k++) {
                float det = (k == 0 ? 0.0f : (k == 1 ? 1.0f : -1.0f)) * (6.0f + 6.0f * P.extra);
                float fk = f * std::pow(2.0f, det / 1200.0f) * (1.0f + 0.004f * std::sin(vib * (1.0f + 0.13f * (float)k) + (float)k));
                float &ph = glot[k];
                ph += fk / sr; if (ph >= 1.0f) ph -= 1.0f;
                float g = ph < 0.6f ? 0.5f - 0.5f * std::cos(PI * ph / 0.6f) : std::cos(PI * (ph - 0.6f) / 0.8f);
                if (ph >= 1.0f) g = 0;
                o += (g - 0.4f) * (1.0f / 3.0f);
            }
            vib += TAU * 5.1f / sr;
            o = o * breath + rng.bi() * 0.06f * breath * (0.5f + P.bright);
            float out = 0;
            for (int k = 0; k < 5; k++) out += formant[k].run(o);
            return out * 1.6f;
        }
        default: return 0;
        }
    }

    float process(const Controls &c, float tapeSpeed, float globalWow)
    {
        if (!active) return 0;
        const Preset &P = *p;
        const float dt = 1.0f / sr;
        /* the swell (WAITING on top of the tape's own) and the fade */
        float att = std::max(P.attack, waitingSeconds(c.waiting));
        bool loop = c.linger >= LINGER_LOOP;
        float relS = stolen ? 0.02f : std::max(0.4f * P.release, lingerSeconds(c.linger));
        bool sustained = P.model == BOW || P.model == REED || P.model == FLUTE || P.model == HORN || P.model == VOICE;
        float tail = std::min(2.0f, P.length * 0.25f);
        if (held || (loop && !stolen)) {
            amp += (1.0f - amp) * coef(att * 0.4f, sr);
            if (amp > 0.9995f) amp = 1.0f;
        } else {
            amp *= 1.0f - coef(relS * 0.25f, sr);
        }
        /* the tape: once it has run out, it is over - unless LINGER is all the way up: then it replays */
        float endFade = 1.0f;
        if (t > P.length - tail) endFade = clampf((P.length - t) / tail, 0.0f, 1.0f);
        float cut = P.restart ? 0.04f : 0.3f;
        if (!sustained && t > P.length - cut) endFade = clampf((P.length - t) / cut, 0.0f, 1.0f);
        if (t >= P.length) {
            if (loop && !stolen) { t = 0; excPos = 0; amp = std::min(amp, 1.0f); }
            else { active = false; return 0; }
        }
        if (amp < 1e-5f && !held && t > 0.05f && !(loop && !stolen)) { active = false; return 0; }
        /* the player: breath / bow; a sustained tape swells in, and so does a reversed one */
        float breath = 0;
        if (sustained) {
            float target = endFade;
            exc += (target - exc) * coef(0.12f + 0.4f * P.attack, sr);
            breath = exc;
        }
        /* the tape's speed: spin-up (CONTEXT), its waver, DARKNESS, the bend's tape stop */
        float ctx = c.context;
        spin += (1.0f - spin) * coef(0.05f + 2.5f * ctx * ctx, sr);
        float startSpin = 1.0f - 0.35f * ctx;
        if (t == 0.0f) spin = startSpin;
        wowPh += TAU * wowRate * dt; if (wowPh > TAU) wowPh -= TAU;
        flutPh += TAU * (7.3f + 2.0f * wowSeed) * dt; if (flutPh > TAU) flutPh -= TAU;
        wowWalk += (rng.bi() * 0.02f - wowWalk * 0.0005f);
        wowWalk = clampf(wowWalk, -1.0f, 1.0f);
        float wowC = P.wow * (0.25f + 2.0f * ctx) * (0.7f * std::sin(wowPh) + 0.3f * wowWalk * 0.05f) + P.flutter * 0.4f * std::sin(flutPh) + globalWow * P.wow;
        float dark = std::pow(2.0f, -3.0f * c.darkness);
        float speed = spin * dark * tapeSpeed * std::pow(2.0f, (wowC / 100.0f + c.bend * 2.0f) / 12.0f);
        float f = baseHz * std::pow(2.0f, (float)c.altitude) * speed;
        f = clampf(f, 8.0f, sr * 0.3f);
        if ((P.model == BAR || P.model == PIANO) && (((int)(t * sr)) & 127) == 0 && std::abs(f / curHz - 1.0f) > 0.0004f) {
            curHz = f; setupModel(f);           /* the struck ones follow the waver now and then (they ring on) */
        }
        float x = model(f, breath) * modelGain * (sustained ? 1.0f : endFade);
        /* the weight under it: a soft sine an octave down, following the note's own level */
        subPh += TAU * 0.5f * f / sr; if (subPh > TAU) subPh -= TAU;
        float lvl = std::abs(x); subEnv += (lvl - subEnv) * (lvl > subEnv ? 0.01f : 0.0004f);
        x += std::sin(subPh) * subEnv * 0.9f;
        /* the reversed tape: the sound swells towards its end */
        /* the tape's colour: its worn top (lower when it runs slow), saturation, hiss */
        float th = 1.4f * P.tone * std::sqrt(std::max(0.05f, speed));
        toneLp.setHz(th, sr); toneLp2.setHz(th * 1.3f, sr);
        float y = toneLp2.run(toneLp.run(x));
        float drive = 1.0f + 3.0f * P.sat;
        y = std::tanh(y * drive) / drive * (1.0f + 0.3f * P.sat);
        /* hiss: as long as the tape runs (also under a slow swell), dark and soft */
        float gt = (held || (loop && !stolen)) ? 1.0f : std::min(1.0f, amp * 3.0f);
        gate += (gt * endFade - gate) * coef(0.03f, sr);
        float hh = 2200.0f * std::sqrt(std::max(0.05f, speed));
        hissLp.setHz(hh, sr); hissLp2.setHz(hh, sr);
        float hb = hissLp2.run(hissLp.run(rng.bi()));
        y += (hb - hissHp) * dbToGain(P.hiss) * 0.15f * gate / std::max(0.05f, amp);
        hissHp += (hb - hissHp) * 0.01f;
        /* between the stations: off the tape's range */
        if (radio > 0.0f) {
            radioSweep += dt * (0.05f + 0.3f * wowSeed);
            radioPh += TAU * (900.0f + 700.0f * std::sin(radioSweep * 2.3f + wowSeed * 6.0f)) * dt;
            radioBp.set(1200.0f + 1000.0f * std::sin(radioSweep * 1.7f), 500.0f, sr, 1.0f);
            float hiss = radioBp.run(rng.bi()) * 3.0f;
            float whistle = std::sin(radioPh) * 0.15f * (0.5f + 0.5f * std::sin(radioSweep * 9.0f));
            float crackle = rng.uni() > 0.998f ? rng.bi() * 0.6f : 0.0f;
            float r = (hiss + whistle + crackle) * 0.35f;
            y = y * (1.0f - radio) + r * radio;
        }
        t += dt * clampf(spin * dark * tapeSpeed, 0.05f, 1.0f);
        return y * amp * dbToGain(P.gain);
    }
};

/* ------------------------------------------------------------------------------ the carpet --- */
/* a dark, slowly moving hall: eight lines, Hadamard-mixed, their lengths drifting a little (no metallic ring) */
struct Carpet {
    Delay d[8];
    float z[8] = {}, len[8] = {}, ph[8] = {}, sr = 48000;
    void prepare(float rate)
    {
        sr = rate;
        const float ms[8] = { 43.7f, 51.3f, 59.9f, 67.1f, 73.3f, 83.9f, 91.1f, 101.7f };
        for (int i = 0; i < 8; i++) { len[i] = ms[i] * sr / 1000.0f; d[i].init((int)len[i] + 64); z[i] = 0; ph[i] = (float)i * 0.79f; }
    }
    void clear() { for (auto &x : d) x.clear(); for (auto &v : z) v = 0; }
    void run(float inL, float inR, float decay, float &oL, float &oR)
    {
        float o[8];
        for (int i = 0; i < 8; i++) {
            ph[i] += TAU * (0.07f + 0.013f * (float)i) / sr; if (ph[i] > TAU) ph[i] -= TAU;
            o[i] = d[i].read(len[i] + 12.0f * std::sin(ph[i]));
        }
        /* Hadamard 8 */
        float a[8];
        for (int i = 0; i < 8; i++) a[i] = o[i];
        for (int h = 1; h < 8; h <<= 1)
            for (int i = 0; i < 8; i += h << 1)
                for (int j = i; j < i + h; j++) { float x = a[j], y = a[j + h]; a[j] = x + y; a[j + h] = x - y; }
        const float norm = 0.35355339f;
        for (int i = 0; i < 8; i++) {
            float v = a[i] * norm * decay;
            z[i] += (v - z[i]) * 0.28f;                     /* dark: the highs die first */
            d[i].push((i & 1 ? inR : inL) * 0.5f + z[i]);
        }
        oL = (o[0] + o[2] + o[4] + o[6]) * 0.5f;
        oR = (o[1] + o[3] + o[5] + o[7]) * 0.5f;
    }
};

/* ------------------------------------------------------------------------------ the ensemble --- */
/* the width: three slowly swept delays a side (a string-machine's ensemble), the low end stays in the middle */
struct Ensemble {
    Delay d;
    float sr = 48000, ph = 0, lowL = 0;
    void prepare(float rate) { sr = rate; d.init((int)(0.05f * sr)); }
    void clear() { d.clear(); lowL = 0; }
    void run(float x, float &l, float &r)
    {
        d.push(x);
        ph += TAU * 0.53f / sr; if (ph > TAU) ph -= TAU;
        float base = 0.0105f * sr, dep = 0.0032f * sr;
        float t[6];
        for (int k = 0; k < 6; k++) {
            float p = ph * (k < 3 ? 1.0f : 1.37f) + (float)(k % 3) * (TAU / 3.0f) + (k < 3 ? 0.0f : 0.5f);
            t[k] = d.read(base + dep * (0.5f + 0.5f * std::sin(p)));
        }
        float wl = (t[0] + t[1] + t[2]) * (1.0f / 3.0f), wr = (t[3] + t[4] + t[5]) * (1.0f / 3.0f);
        /* below ~150 Hz: mono */
        lowL += (x - lowL) * (TAU * 150.0f / sr);
        float hiL = wl - lowL * 0.0f, hiR = wr;
        l = x * 0.62f + (hiL - hiR) * 0.0f + wl * 0.55f;
        r = x * 0.62f + wr * 0.55f;
        (void)hiL; (void)hiR;
    }
};

/* ------------------------------------------------------------------------------ the instrument --- */
struct Engine {
    float sr = 48000;
    Voice v[SLOTS];
    Carpet carpet;
    Ensemble ens;
    Svf lpfL, hpfL, lpfR, hpfR;
    float level = 0.8f, tapeSpeed = 1.0f, envPeak = 0, guard = 1.0f, glue = 1.0f, glueEnv = 0;
    uint64_t clock = 0;
    uint32_t seed = 12345;
    Controls c;
    bool active = false;        /* anything sounding? (nothing to compute when not) */
    float roomTail = 0;
    float lpHz = -1, lpQ = -1, hpHz = -1, hpQ = -1;
    float wowA = 0, wowB = 0;   /* the one tape transport all the keys share: they waver together */
    OnePole warmL, warmR;
    std::vector<float> tmpR;

    void prepare(float rate)
    {
        sr = rate;
        for (auto &x : v) { x.prepare(rate); x.active = false; }
        carpet.prepare(rate); ens.prepare(rate);
        lpfL = lpfR = hpfL = hpfR = Svf(); lpHz = -1;
    }
    void reset()
    {
        for (auto &x : v) x.active = false;
        carpet.clear(); ens.clear(); lpfL = lpfR = hpfL = hpfR = Svf(); envPeak = 0; guard = 1.0f; roomTail = 0; glue = 1.0f; glueEnv = 0;
    }
    int sounding() const { int n = 0; for (auto &x : v) n += x.active && !x.stolen ? 1 : 0; return n; }

    void noteOn(int note)
    {
        const Preset &P = PRESETS[std::clamp(c.preset, 0, NPRESETS - 1)];
        /* the same key again: its tape starts over */
        for (auto &x : v)
            if (x.active && !x.stolen && x.note == note) x.steal();
        /* a sixth note: the oldest gives way */
        int live = 0; Voice *oldest = nullptr;
        for (auto &x : v)
            if (x.active && !x.stolen) { live++; if (!oldest || x.age < oldest->age) oldest = &x; }
        if (live >= MAX_NOTES && oldest) oldest->steal();
        Voice *slot = nullptr;
        for (auto &x : v) if (!x.active) { slot = &x; break; }
        if (!slot) {        /* all slots busy with fading notes: take the quietest */
            for (auto &x : v) if (x.stolen && (!slot || x.amp < slot->amp)) slot = &x;
            if (!slot) slot = &v[0];
        }
        seed = seed * 1664525u + 1013904223u;
        slot->start(note, P, ++clock, seed);
        active = true;
    }
    void noteOff(int note)
    {
        for (auto &x : v)
            if (x.active && x.held && x.note == note) x.release();
    }
    void allOff() { for (auto &x : v) x.release(); }

    /* stereo out (the instrument is mono; the ensemble and the carpet spread it) */
    void render(float *outL, float *outR, int n)
    {
        bool any = false;
        for (auto &x : v) any |= x.active;
        if (!any && roomTail <= 0.0f) {
            std::memset(outL, 0, sizeof(float) * (size_t)n);
            std::memset(outR, 0, sizeof(float) * (size_t)n);
            active = false;
            return;
        }
        active = true;
        const Preset &P = PRESETS[std::clamp(c.preset, 0, NPRESETS - 1)];
        /* the panel's filters: CLOUDING closes the lowpass (STRESS: its resonance), WEIGHT opens the highpass (FOCUS) */
        float lh = 18000.0f * std::pow(120.0f / 18000.0f, c.clouding), lq = 0.6f + 9.0f * c.stress * c.stress;
        float hh = 18.0f * std::pow(2500.0f / 18.0f, c.weight), hq = 0.6f + 9.0f * c.focus * c.focus;
        if (std::abs(lh - lpHz) > 0.01f || lq != lpQ) { lpfL.set(lh, lq, sr); lpfR.set(lh, lq, sr); lpHz = lh; lpQ = lq; }
        if (std::abs(hh - hpHz) > 0.01f || hq != hpQ) { hpfL.set(hh, hq, sr); hpfR.set(hh, hq, sr); hpHz = hh; hpQ = hq; }
        /* the bend's far end: the tape stops (pulled down) */
        float stopTarget = c.bend < -0.92f ? 0.06f : 1.0f;
        float stopC = coef(stopTarget < 1.0f ? 0.35f : 0.15f, sr);
        float lvlTarget = c.looming * c.looming * 1.4f;
        float lvlC = coef(0.02f, sr);
        Controls cc = c;
        if (cc.bend < -0.92f) cc.bend = -0.92f;
        warmL.setHz(9000.0f, sr); warmR.setHz(9000.0f, sr);
        const float decay = 0.80f + 0.17f * P.room;
        for (int i = 0; i < n; i++) {
            tapeSpeed += (stopTarget - tapeSpeed) * stopC;
            /* the shared waver: one slow swing, one slower drift (in units of each preset's wow) */
            wowA += TAU * 0.31f / sr; if (wowA > TAU) wowA -= TAU;
            wowB += TAU * 0.067f / sr; if (wowB > TAU) wowB -= TAU;
            float gw = (0.65f * std::sin(wowA) + 0.35f * std::sin(wowB)) * (0.4f + 1.6f * c.context);
            float s = 0;
            for (auto &x : v) s += x.process(cc, tapeSpeed, gw);
            s *= std::sqrt(tapeSpeed);
            /* the glue: a slow, soft compressor that lets the notes melt into one (and makes it thick) */
            float a = std::abs(s);
            glueEnv += (a - glueEnv) * (a > glueEnv ? 0.002f : 0.00005f);
            float over = glueEnv > 0.12f ? glueEnv / 0.12f : 1.0f;
            float target = std::pow(over, -0.6f);          /* about 2.5 : 1 */
            glue += (target - glue) * 0.001f;
            s *= glue * 1.35f;
            /* warm: a touch of tube on the sum */
            s = std::tanh(s * 1.2f) / 1.2f;
            /* wide */
            float l, r;
            ens.run(s, l, r);
            /* the carpet */
            float cl, cr;
            carpet.run(l, r, decay, cl, cr);
            float wet = 0.18f + 0.55f * P.room;
            l += cl * wet; r += cr * wet;
            /* the panel's filters */
            float lp, hp, lp2, hp2;
            lpfL.run(l, lp, hp); hpfL.run(lp, lp2, hp2); l = hp2;
            lpfR.run(r, lp, hp); hpfR.run(lp, lp2, hp2); r = hp2;
            level += (lvlTarget - level) * lvlC;
            l *= level * 1.15f; r *= level * 1.15f;
            /* the guard: no broken numbers, no more than -3 dBFS */
            if (!std::isfinite(l) || !std::isfinite(r)) { reset(); l = r = 0; }
            float pk = std::max(std::abs(l), std::abs(r));
            const float ceil = 0.708f;
            if (pk * guard > ceil) guard = ceil / pk;
            else guard += (1.0f - guard) * 0.0002f;
            outL[i] = l * guard; outR[i] = r * guard;
            envPeak = std::max(envPeak * 0.9999f, pk);
        }
        bool still = false;
        for (auto &x : v) still |= x.active;
        roomTail = still ? 1.0f : roomTail - (float)n / (sr * 6.0f);
    }
    /* mono, for the tests */
    void render(float *out, int n)
    {
        if ((int)tmpR.size() < n) tmpR.assign((size_t)n, 0.0f);
        render(out, tmpR.data(), n);
        for (int i = 0; i < n; i++) out[i] = 0.5f * (out[i] + tmpR[(size_t)i]);
    }
};

} // namespace heul
