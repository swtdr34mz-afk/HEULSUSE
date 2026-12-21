/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
/* HEULSUSE's sound: a tape-replay keyboard without the tapes. Every note is built from its partials - three players a
 * hair apart, each with the partials of a bowed, blown, sung, plucked or struck instrument, shaped by that instrument's
 * body - so every key is in tune, sounds like its neighbours and starts the same each time. All the notes hang on ONE
 * transport (one waver, one vibrato, one slow breath), then melt in a glue, an ensemble and a dark hall.
 * There is no noise source anywhere in here, on purpose: no hiss, no radio, no breath. */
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
constexpr int CHUNK = 32;               /* the control rate: everything slow moves every 32 samples, ramped between */

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }
inline float smooth01(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
/* a one-pole's coefficient for a time constant (s): exact, also for very long times */
inline float coef(float seconds, float rate)
{
    if (seconds <= 0.0f) return 1.0f;
    return -std::expm1(-1.0f / (seconds * rate));
}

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
    float read(float d) const
    {
        d = clampf(d, 1.0f, (float)mask - 2.0f);
        int i = (int)d; float f = d - (float)i;
        float a = buf[(size_t)((w - i) & mask)], b = buf[(size_t)((w - i - 1) & mask)];
        return a + (b - a) * f;
    }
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
enum Play { HELD, STRUCK, BACKWARDS };      /* bowed / blown / sung - plucked / hit - the tape turned round */

struct Formant { float hz, octaves, db; };  /* a resonance of the body (its width in octaves) */

struct Preset {
    const char *name, *family;
    int kind;               /* the kind of melancholy (see KINDS) */
    Play play;
    float roll;             /* the partials fall by this per octave (dB) */
    float even;             /* the even partials against the odd ones (dB; a clarinet's are weak) */
    float dark;             /* the worn tape's top (Hz) */
    Formant body[3];
    float sub;              /* the octave below (dB; under -60: none) */
    float attack;           /* s: the swell */
    float decay;            /* s: struck ones, to -60 dB, the first partial of the middle C */
    float release;          /* s: the least there is, LINGER adds to it */
    float width;            /* cents: the three players apart */
    float vibrato;          /* cents */
    float breath;           /* dB: how far the slow breathing swells */
    float room;             /* 0..1 */
    float gain;             /* dB */
};

inline const char *const KINDS[] = { "Someone gone", "Something lost", "Nature fading", "Time passing", "Longing", "Static" };

inline const Preset PRESETS[] = {
/*    name                family     kind  play      roll   even   dark   the body                                                       sub    att    dec    rel   wid  vib  bre  room   gain */
    { "Empty Chair",      "Strings",   0, HELD,      6.0f,  0.0f, 1500, { { 300, 0.7f, 5 }, { 560, 0.5f, 4 }, { 1150, 0.5f, 3 } },     -14,  0.70f, 0,    0.9f, 5.0f, 5, 1.5f, 0.55f, 0 },
    { "Cello Letter",     "Strings",   0, HELD,      5.0f, -1.0f, 1100, { { 220, 0.7f, 6 }, { 430, 0.5f, 4 }, { 800, 0.5f, 3 } },      -10,  0.45f, 0,    0.8f, 3.5f, 6, 1.5f, 0.45f, 0 },
    { "Mother's Organ",   "Organs",    0, HELD,      9.0f, -4.0f, 1800, { { 400, 0.9f, 3 }, { 1000, 0.6f, 4 }, { 0, 1, 0 } },          -8,   0.18f, 0,    0.5f, 4.0f, 3, 1.0f, 0.45f, 0 },
    { "Choir of Ghosts",  "Voices",    0, HELD,      9.0f,  0.0f, 1500, { { 380, 0.45f, 9 }, { 780, 0.35f, 8 }, { 2400, 0.3f, 6 } },   -16,  1.00f, 0,    1.4f, 7.0f, 7, 2.0f, 0.75f, 0 },
    { "Drowned Piano",    "Pianos",    1, STRUCK,    7.0f,  0.0f, 1300, { { 260, 0.9f, 3 }, { 620, 0.6f, 2 }, { 0, 1, 0 } },          -14,  0.006f, 13,  0.5f, 1.5f, 0, 0.0f, 0.55f, 0 },
    { "Backwards Piano",  "Pianos",    1, BACKWARDS, 7.0f,  0.0f, 1400, { { 300, 0.9f, 3 }, { 700, 0.6f, 3 }, { 0, 1, 0 } },          -14,  2.60f, 0,    0.8f, 2.5f, 0, 1.0f, 0.48f, 0 },
    { "Music Box Attic",  "Bells",     1, STRUCK,   13.0f, -6.0f, 2200, { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 1, 0 } },                    -12,  0.004f, 9,   1.2f, 2.0f, 0, 0.0f, 0.55f, 0 },
    { "Guitar at Dusk",   "Plucked",   1, STRUCK,    6.0f, -2.0f, 1500, { { 210, 0.6f, 4 }, { 480, 0.5f, 3 }, { 0, 1, 0 } },          -18,  0.005f, 9,   0.5f, 2.0f, 0, 0.0f, 0.50f, 0 },
    { "Rain Clarinet",    "Reeds",     2, HELD,      6.0f, -14.0f, 1500, { { 450, 0.8f, 4 }, { 1300, 0.5f, 4 }, { 0, 1, 0 } },        -14,  0.30f, 0,    0.6f, 3.0f, 4, 1.5f, 0.55f, 0 },
    { "Last Flute",       "Woodwinds", 2, HELD,     14.0f,  0.0f, 1800, { { 600, 0.8f, 4 }, { 0, 1, 0 }, { 0, 1, 0 } },               -10,  0.35f, 0,    0.7f, 4.5f, 8, 1.5f, 0.65f, 0 },
    { "Glacier",          "Bells",     2, STRUCK,   10.0f, -3.0f, 1500, { { 330, 0.9f, 4 }, { 0, 1, 0 }, { 0, 1, 0 } },               -8,   0.090f, 20,  2.0f, 4.0f, 0, 1.0f, 0.85f, 0 },
    { "Fog Horns",        "Brass",     2, HELD,      6.0f,  0.0f,  850, { { 260, 0.8f, 5 }, { 520, 0.6f, 4 }, { 0, 1, 0 } },          -9,   0.80f, 0,    1.0f, 4.0f, 2, 2.0f, 0.65f, 0 },
    { "Funeral Brass",    "Brass",     3, HELD,      4.5f,  0.0f, 1200, { { 420, 0.7f, 5 }, { 900, 0.6f, 5 }, { 0, 1, 0 } },          -12,  0.35f, 0,    0.7f, 4.0f, 4, 1.5f, 0.55f, 0 },
    { "Tine by the Lake", "Pianos",    3, STRUCK,   16.0f, -3.0f, 1600, { { 280, 0.9f, 2 }, { 0, 1, 0 }, { 0, 1, 0 } },               -12,  0.005f, 14,  0.6f, 3.0f, 0, 1.0f, 0.60f, 0 },
    { "Faded Photograph", "Voices",    3, HELD,     10.0f,  0.0f, 1000, { { 330, 0.5f, 8 }, { 640, 0.4f, 6 }, { 0, 1, 0 } },          -10,  1.60f, 0,    2.0f, 8.0f, 5, 2.5f, 0.85f, 0 },
    { "Letter Unsent",    "Strings",   4, HELD,      5.5f,  0.0f, 1900, { { 380, 0.7f, 4 }, { 850, 0.6f, 5 }, { 1900, 0.5f, 3 } },    -16,  1.20f, 0,    1.4f, 7.0f, 6, 2.0f, 0.75f, 0 },
    { "Harmonium Hymn",   "Organs",    4, HELD,      4.5f, -2.0f, 1300, { { 500, 0.6f, 4 }, { 950, 0.5f, 4 }, { 0, 1, 0 } },          -8,   0.25f, 0,    0.6f, 5.0f, 3, 2.0f, 0.45f, 0 },
    { "Bass of Regret",   "Bass",      4, HELD,      6.0f,  0.0f,  520, { { 110, 0.8f, 4 }, { 260, 0.6f, 4 }, { 0, 1, 0 } },          -10,  0.05f, 0,    0.4f, 2.5f, 0, 1.0f, 0.25f, 0 },
    { "Cathedral",        "Voices",    5, HELD,      8.0f,  0.0f, 2000, { { 600, 0.45f, 9 }, { 1050, 0.35f, 9 }, { 2600, 0.3f, 7 } }, -14,  1.10f, 0,    1.8f, 7.0f, 7, 1.5f, 0.95f, 0 },
    { "Carpet",           "Everything", 5, HELD,     5.5f,  0.0f, 1200, { { 240, 0.8f, 5 }, { 480, 0.6f, 5 }, { 950, 0.5f, 4 } },     -7,   1.30f, 0,    1.8f, 9.0f, 4, 2.0f, 0.80f, 0 },
};
constexpr int NPRESETS = (int)(sizeof(PRESETS) / sizeof(PRESETS[0]));

/* ------------------------------------------------------------------------------ the controls --- */
struct Controls {
    float darkness = 0;     /* 0..1: down to -3 octaves */
    float context = 0;      /* 0..1: the tape's spin-up and how unsteady it runs (0: steady) */
    float waiting = 0;      /* 0..1: the swell (attack) */
    float linger = 0.35f;   /* 0..1: the fade (release); 1: the note stays */
    float clouding = 0;     /* 0..1: the lowpass closes */
    float stress = 0;       /* 0..1: its resonance */
    float weight = 0;       /* 0..1: the highpass opens */
    float focus = 0;        /* 0..1: its resonance */
    float looming = 0.8f;   /* 0..1: the level (1: pulled all the way towards you) */
    float bend = 0;         /* -1..1 */
    int preset = 0;
};
inline float waitingSeconds(float v) { return 8.0f * v * v * v; }
inline float lingerSeconds(float v) { return 0.03f + 14.0f * v * v * v; }
constexpr float LINGER_LOOP = 0.985f;     /* from here on the notes stay */

/* what all the notes share: one transport */
struct Transport {
    float cents = 0;        /* the tape's waver and DARKNESS, the bend, the stop */
    float speed = 1;        /* the same without the vibrato: struck notes ring longer on a slow tape */
    float vib = 0;          /* -1..1 */
    float breath = 0;       /* -1..1 */
};

/* ------------------------------------------------------------------------------ one note --- */
struct Voice {
    static constexpr int LANES = 8, NP = 72;    /* up to 24 partials (one of them the octave below), three players */
    alignas(32) float re[NP], im[NP], c[NP], s[NP], amp[NP], step[NP], panL[NP], panR[NP];
    float ratio[NP], level[NP], rate[NP], late[NP];
    int n = 0;
    float sr = 48000;
    bool active = false, held = false, stolen = false;
    int note = -1;
    uint64_t age = 0;
    const Preset *p = nullptr;
    float baseHz = 220, t = 0, fade = 1, spin = 0;

    void prepare(float r) { sr = r; active = false; }

    void start(int nt, const Preset &pr, uint64_t when, float context)
    {
        p = &pr; note = nt; age = when; active = held = true; stolen = false;
        t = 0; fade = 1;
        spin = -500.0f * context * context;         /* CONTEXT: the tape comes up to speed (cents) */
        baseHz = 440.0f * std::pow(2.0f, ((float)nt - 69.0f) / 12.0f);
        build();
    }
    void release() { held = false; }
    void steal() { held = false; stolen = true; }

    /* the instrument's partials at this key */
    float colour(float h, float hz) const
    {
        const Preset &P = *p;
        float db = -P.roll * std::log2(std::max(1.0f, h));
        if (((int)h & 1) == 0) db += P.even;
        for (auto &f : P.body)
            if (f.hz > 0) { float o = std::log2(hz / f.hz) / f.octaves; db += f.db * std::exp(-o * o); }
        float x = hz / P.dark;
        db -= 10.0f * std::log10(1.0f + x * x * x * x);             /* the worn top: 12 dB an octave ... */
        float y = hz / 4500.0f;
        db -= 10.0f * std::log10(1.0f + y * y * y * y * y * y);     /* ... and nothing sharp above, on any key */
        return dbToGain(db);
    }
    void build()
    {
        const Preset &P = *p;
        static const float PAN[3] = { 0.0f, -0.75f, 0.75f };
        float hs[NP / 3], as[NP / 3];
        int m = 0;
        float loud = 0;
        /* the octave below: only where it is a tone and not a rumble, and not under the high keys */
        float subG = dbToGain(P.sub) * smooth01((baseHz - 60.0f) / 50.0f) * (1.0f - 0.7f * smooth01((baseHz - 300.0f) / 500.0f));
        if (P.sub > -60.0f && subG > 1e-3f) { hs[m] = 0.5f; as[m] = subG * colour(1, baseHz); m++; }
        for (int h = 1; h <= 23 && m < NP / 3; h++) {
            float hz = baseHz * (float)h;
            if (hz > 7000.0f) break;
            float a = colour((float)h, hz);
            if (h > 1 && a < 3e-5f) continue;
            hs[m] = (float)h; as[m] = a; m++;
        }
        /* every key as loud as the next: the partials weighed as the ear does, roughly (less below, a little more at
           2 to 4 kHz) */
        for (int i = 0; i < m; i++) {
            float hz = baseHz * hs[i], lo = hz * hz / (hz * hz + 170.0f * 170.0f);
            float mid = 1.0f + 0.6f * std::exp(-std::pow(std::log2(hz / 3000.0f), 2.0f));
            float w = as[i] * lo * mid;
            loud += w * w;
        }
        float norm = 0.115f / std::sqrt(loud + 1e-12f);
        norm = std::min(norm, 0.5f);
        norm *= dbToGain(P.gain - 5.0f * smooth01(((float)note - 76.0f) / 24.0f));   /* the highest keys step back */
        n = 0;
        for (int k = 0; k < 3; k++)
            for (int i = 0; i < m; i++, n++) {
                float cents = (k == 0 ? 0.0f : (k == 1 ? -P.width : P.width * 0.87f));
                ratio[n] = hs[i] * std::pow(2.0f, cents / 1200.0f);
                /* the side players hardly touch the lowest partials: two equal tones a hair apart beat (the key's level
                   would swim); from the third partial on they are as strong as the middle one: that is the width */
                float side = hs[i] < 2 ? 0.055f : hs[i] < 3 ? 0.12f : std::min(0.42f, 0.10f * hs[i]);
                level[n] = as[i] * norm * (k ? side : std::sqrt(1.0f - 2.0f * side * side));
                /* struck: the higher partials die first, the higher keys too */
                rate[n] = 6.9f / std::max(0.2f, P.decay) * std::pow(baseHz / 261.6f, 0.45f) * (0.75f + 0.25f * hs[i]);
                late[n] = 1.0f + 0.07f * hs[i];                         /* the higher partials arrive a little later */
                /* the bass stays in the middle */
                float pan = PAN[k] * smooth01((baseHz * hs[i] - 90.0f) / 200.0f);
                panL[n] = std::sqrt(0.5f * (1.0f - pan)); panR[n] = std::sqrt(0.5f * (1.0f + pan));
                /* fixed starting phases: a key sounds the same each time it is pressed */
                float ph = TAU * std::fmod(0.61803f * (float)(i * i + 1) + 0.37f * (float)k * hs[i], 1.0f);
                re[n] = std::cos(ph); im[n] = std::sin(ph); amp[n] = 0; step[n] = 0;
            }
        while (n % LANES) { ratio[n] = 1; level[n] = 0; rate[n] = 1; late[n] = 1; panL[n] = panR[n] = 0; re[n] = 1; im[n] = 0; amp[n] = step[n] = 0; n++; }
    }

    /* adds k (<= CHUNK) samples */
    void render(float *L, float *R, int k, const Controls &cc, const Transport &tr)
    {
        if (!active) return;
        const Preset &P = *p;
        const float dt = (float)k / sr;
        const bool stays = cc.linger >= LINGER_LOOP && !stolen;
        const float att = P.attack + waitingSeconds(cc.waiting);
        if (!held && !stays) {
            float rel = stolen ? 0.012f : std::max(P.release * 0.35f, lingerSeconds(cc.linger)) * 0.4f;
            fade *= std::exp(-dt / rel);
        }
        if (fade < 2e-5f) { active = false; return; }
        spin *= std::exp(-dt / (0.08f + 1.2f * cc.context));
        float vibIn = smooth01((t - 0.5f) / 1.2f);
        float f = baseHz * std::pow(2.0f, (tr.cents + spin + tr.vib * P.vibrato * vibIn) / 1200.0f);
        float whole = fade * dbToGain(P.breath * 0.5f * tr.breath);
        float strike = 1.0f;
        if (P.play == BACKWARDS) {
            /* swells up to where the hammer was, then hangs there, softer */
            float T = att;
            strike = t < T ? std::exp(-3.6f * (1.0f - t / T)) * smooth01(t / 0.15f) : 0.42f + 0.58f * std::exp(-(t - T) / 0.35f);
        }
        float loudest = 0;
        const float inv = 1.0f / (float)k;
        for (int i = 0; i < n; i++) {
            float e = strike;
            if (P.play == HELD) e = smooth01(t / (att * late[i]));
            else if (P.play == STRUCK) e = smooth01(t / att) * std::exp(-t * rate[i]);
            float a = level[i] * e * whole;
            loudest = std::max(loudest, a);
            step[i] = (a - amp[i]) * inv;
            float w = TAU * std::min(f * ratio[i], sr * 0.45f) / sr;
            c[i] = std::cos(w); s[i] = std::sin(w);
            float g = 1.5f - 0.5f * (re[i] * re[i] + im[i] * im[i]);        /* keep the turning vectors at length 1 */
            re[i] *= g; im[i] *= g;
        }
        for (int j = 0; j < k; j++) {
            float l[LANES] = {}, r[LANES] = {};
            for (int i = 0; i < n; i += LANES)
                for (int q = 0; q < LANES; q++) {
                    int o = i + q;
                    float a = re[o] * c[o] - im[o] * s[o], b = re[o] * s[o] + im[o] * c[o];
                    re[o] = a; im[o] = b;
                    amp[o] += step[o];
                    float x = b * amp[o];
                    l[q] += x * panL[o]; r[q] += x * panR[o];
                }
            float sl = 0, sr2 = 0;
            for (int q = 0; q < LANES; q++) { sl += l[q]; sr2 += r[q]; }
            L[j] += sl; R[j] += sr2;
        }
        t += dt * (P.play == STRUCK ? clampf(tr.speed, 0.15f, 1.0f) : 1.0f);
        if (P.play == STRUCK && t > att + 0.1f) {
            if (stays && loudest < 0.0016f) t = 0;              /* LINGER all the way: struck again as it dies */
            else if (!stays && loudest < 1e-6f) active = false;
        }
    }
};

/* ------------------------------------------------------------------------------ the hall --- */
/* dark, slowly moving: eight lines, Hadamard-mixed, their lengths drifting a little (no metallic ring) */
struct Carpet {
    Delay d[8];
    float z[8] = {}, len[8] = {}, ph[8] = {}, off[8] = {}, sr = 48000, damp = 0.25f, hpL = 0, hpR = 0, hpC = 0.01f;
    int tick = 0;
    void prepare(float rate)
    {
        sr = rate;
        const float ms[8] = { 43.7f, 51.3f, 59.9f, 67.1f, 73.3f, 83.9f, 91.1f, 101.7f };
        for (int i = 0; i < 8; i++) { len[i] = ms[i] * sr / 1000.0f; d[i].init((int)(len[i] + 0.002f * sr) + 64); ph[i] = (float)i * 0.79f; }
        damp = coef(1.0f / (TAU * 2100.0f), sr); hpC = coef(1.0f / (TAU * 110.0f), sr);
        for (int i = 0; i < 8; i++) cur[i] = len[i];
        clear();
    }
    void clear() { for (auto &x : d) x.clear(); for (auto &v : z) v = 0; hpL = hpR = 0; }
    void run(float inL, float inR, float decay, float &oL, float &oR)
    {
        /* the bass stays out of the hall: it would only boom */
        hpL += (inL - hpL) * hpC; hpR += (inR - hpR) * hpC; inL -= hpL; inR -= hpR;
        if ((tick++ & 15) == 0)
            for (int i = 0; i < 8; i++) {
                ph[i] += 16.0f * TAU * (0.07f + 0.013f * (float)i) / sr; if (ph[i] > TAU) ph[i] -= TAU;
                off[i] = 0.0012f * sr * std::sin(ph[i]);
            }
        float a[8], o[8];
        for (int i = 0; i < 8; i++) { cur[i] += (len[i] + off[i] - cur[i]) * 0.01f; a[i] = o[i] = d[i].read(cur[i]); }
        for (int h = 1; h < 8; h <<= 1)
            for (int i = 0; i < 8; i += h << 1)
                for (int j = i; j < i + h; j++) { float x = a[j], y = a[j + h]; a[j] = x + y; a[j + h] = x - y; }
        for (int i = 0; i < 8; i++) {
            z[i] += (a[i] * 0.35355339f * decay - z[i]) * damp;
            d[i].push((i & 1 ? inR : inL) * 0.5f + z[i]);
        }
        /* around the notes, not on them: mostly opposite left and right. (Added to both sides alike, a hall lifts some
           keys and swallows others; like this the two sides make up for each other, and in mono the notes stay.) */
        float side = (o[0] + o[2] + o[4] + o[6]) * 0.5f, mid = (o[1] + o[3] + o[5] + o[7]) * 0.5f * 0.28f;
        oL = mid + side; oR = mid - side;
    }
    float cur[8] = { 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000 };
};

/* ------------------------------------------------------------------------------ the ensemble --- */
/* a string machine's, for the upper partials only: slowly swept delays, other ones left and right (on the lowest
 * partials they would be a comb: some keys loud, some thin) */
struct Ensemble {
    Delay d;
    float sr = 48000, ph = 0, low = 0, low2 = 0, c = 0.02f, t[4] = {};
    int tick = 0;
    void prepare(float rate) { sr = rate; d.init((int)(0.05f * sr)); c = coef(1.0f / (TAU * 900.0f), sr); clear(); }
    void clear() { d.clear(); low = low2 = 0; }
    void run(float &l, float &r)
    {
        float m = 0.5f * (l + r);
        float h = m - low; low += h * c;            /* two gentle highpasses */
        float h2 = h - low2; low2 += h2 * c;
        d.push(h2);
        if ((tick++ & 7) == 0) {
            ph += 8.0f * TAU * 0.31f / sr; if (ph > TAU) ph -= TAU;
            for (int k = 0; k < 4; k++) t[k] = (0.0115f + 0.0019f * std::sin(ph + (float)k * TAU * 0.25f)) * sr;
        }
        for (int k = 0; k < 4; k++) now[k] += (t[k] - now[k]) * 0.02f;
        l += 0.25f * (d.read(now[0]) + d.read(now[1]));
        r += 0.25f * (d.read(now[2]) + d.read(now[3]));
    }
    float now[4] = { 550, 550, 550, 550 };
};

/* ------------------------------------------------------------------------------ the instrument --- */
struct Engine {
    float sr = 48000;
    Voice v[SLOTS];
    Carpet carpet;
    Ensemble ens;
    Svf lpL, hpL, lpR, hpR;
    Controls c;                 /* where the panel stands */
    Controls now;               /* ... and where the sound is: it glides there (no zipper) */
    float wowA = 0, wowB = 1.3f, vibA = 0, breathA = 0, breathB = 2, stop = 1, glueEnv = 0, guard = 1, room = 0.5f, tail = 0;
    uint64_t clock = 0;
    bool active = false, fresh = true;
    std::vector<float> tmpR;

    void prepare(float rate)
    {
        sr = rate;
        for (auto &x : v) x.prepare(rate);
        carpet.prepare(rate); ens.prepare(rate);
        lpL = lpR = hpL = hpR = Svf(); glueEnv = 0; guard = 1; tail = 0; active = false; fresh = true;
    }
    void reset()
    {
        for (auto &x : v) x.active = false;
        carpet.clear(); ens.clear(); lpL = lpR = hpL = hpR = Svf(); glueEnv = 0; guard = 1; tail = 0; fresh = true;
    }
    int sounding() const { int k = 0; for (auto &x : v) k += x.active && !x.stolen ? 1 : 0; return k; }

    void noteOn(int note)
    {
        const Preset &P = PRESETS[std::clamp(c.preset, 0, NPRESETS - 1)];
        for (auto &x : v)                           /* the same key again: it starts over */
            if (x.active && !x.stolen && x.note == note) x.steal();
        int live = 0; Voice *oldest = nullptr;      /* a sixth note: the oldest gives way (a fading one first) */
        for (auto &x : v)
            if (x.active && !x.stolen) {
                live++;
                if (!oldest || (oldest->held && !x.held) || (oldest->held == x.held && x.age < oldest->age)) oldest = &x;
            }
        if (live >= MAX_NOTES && oldest) oldest->steal();
        Voice *slot = nullptr;
        for (auto &x : v) if (!x.active) { slot = &x; break; }
        if (!slot) for (auto &x : v) if (x.stolen && (!slot || x.fade < slot->fade)) slot = &x;
        if (!slot) slot = &v[0];
        slot->start(note, P, ++clock, c.context);
        active = true;
    }
    void noteOff(int note) { for (auto &x : v) if (x.active && x.held && x.note == note) x.release(); }
    void allOff() { for (auto &x : v) x.release(); }

    void render(float *outL, float *outR, int count)
    {
        bool any = false;
        for (auto &x : v) any |= x.active;
        if (!any && tail <= 0.0f) {
            std::memset(outL, 0, sizeof(float) * (size_t)count);
            std::memset(outR, 0, sizeof(float) * (size_t)count);
            active = false; fresh = true;
            return;
        }
        active = true;
        for (int at = 0; at < count; at += CHUNK) chunk(outL + at, outR + at, std::min(CHUNK, count - at));
    }
    void chunk(float *outL, float *outR, int k)
    {
        const float rate = sr / (float)k, dt = 1.0f / rate;
        const Preset &P = PRESETS[std::clamp(c.preset, 0, NPRESETS - 1)];
        const float g = fresh ? 1.0f : coef(0.02f, rate);
        auto glide = [g](float &a, float b) { a += (b - a) * g; };
        glide(now.darkness, c.darkness); glide(now.context, c.context); glide(now.clouding, c.clouding); glide(now.stress, c.stress);
        glide(now.weight, c.weight); glide(now.focus, c.focus); glide(now.bend, c.bend);
        const float loom0 = fresh ? c.looming : now.looming; glide(now.looming, c.looming);
        now.waiting = c.waiting; now.linger = c.linger;
        glide(room, P.room);
        fresh = false;
        /* the one transport */
        auto turn = [dt](float &a, float hz) { a += TAU * hz * dt; if (a > TAU) a -= TAU; };
        turn(wowA, 0.41f); turn(wowB, 0.13f); turn(vibA, 4.7f); turn(breathA, 0.11f); turn(breathB, 0.067f);
        const float target = c.bend < -0.92f ? 0.05f : 1.0f;            /* the bend's far end: the tape stops */
        stop += (target - stop) * coef(target < 1.0f ? 0.4f : 0.12f, rate);
        Transport tr;
        float waver = (0.6f * std::sin(wowA) + 0.4f * std::sin(wowB)) * (3.0f + 45.0f * now.context * now.context);
        float down = -3600.0f * now.darkness + 200.0f * std::max(-0.92f, now.bend) + 1200.0f * std::log2(stop);
        tr.cents = waver + down;
        tr.speed = std::pow(2.0f, down / 1200.0f);
        tr.vib = std::sin(vibA);
        tr.breath = 0.6f * std::sin(breathA) + 0.4f * std::sin(breathB);

        float L[CHUNK] = {}, R[CHUNK] = {};
        for (auto &x : v) x.render(L, R, k, now, tr);

        float lh = 18000.0f * std::pow(120.0f / 18000.0f, now.clouding), lq = 0.6f + 6.0f * now.stress * now.stress;
        float hh = 18.0f * std::pow(2500.0f / 18.0f, now.weight), hq = 0.6f + 6.0f * now.focus * now.focus;
        lpL.set(lh, lq, sr); lpR.set(lh, lq, sr); hpL.set(hh, hq, sr); hpR.set(hh, hq, sr);
        const float decay = 0.80f + 0.14f * room, wet = 0.08f + 0.24f * room;
        const float up = coef(0.012f, sr), dn = coef(0.5f, sr), back = coef(0.25f, sr);
        for (int i = 0; i < k; i++) {
            float l = L[i] * std::sqrt(stop), r = R[i] * std::sqrt(stop);
            /* the glue: slow and soft - a chord sits as one thing and hardly louder than a note */
            float a = l * l + r * r;
            glueEnv += (a - glueEnv) * (a > glueEnv ? up : dn);
            float gl = 1.0f / std::sqrt(std::sqrt(1.0f + glueEnv * 60.0f));
            l *= gl * 1.7f; r *= gl * 1.7f;
            ens.run(l, r);
            float cl, cr;
            carpet.run(l, r, decay, cl, cr);
            l += cl * wet; r += cr * wet;
            float x, y;
            lpL.run(l, x, y); hpL.run(x, y, l);
            lpR.run(r, x, y); hpR.run(x, y, r);
            float loom = loom0 + (now.looming - loom0) * (float)(i + 1) / (float)k;
            l *= loom * loom * OUT; r *= loom * loom * OUT;
            /* the guard: no broken numbers, never over -3 dBFS */
            if (!std::isfinite(l) || !std::isfinite(r)) { reset(); l = r = 0; }
            float pk = std::max(std::abs(l), std::abs(r));
            guard += (1.0f - guard) * back;
            if (pk * guard > 0.707f) guard = 0.707f / pk;
            outL[i] = l * guard; outR[i] = r * guard;
        }
        bool still = false;
        for (auto &x : v) still |= x.active;
        tail = still ? 8.0f : tail - dt;                /* (the hall's end) */
    }
    static constexpr float OUT = 1.1f;
    /* mono, for the tests */
    void render(float *out, int count)
    {
        if ((int)tmpR.size() < count) tmpR.assign((size_t)count, 0.0f);
        render(out, tmpR.data(), count);
        for (int i = 0; i < count; i++) out[i] = 0.5f * (out[i] + tmpR[(size_t)i]);
    }
};

} // namespace heul
