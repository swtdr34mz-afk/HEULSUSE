/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
/* The recording session. Before a preset plays, a strip of tape is recorded for every fourth key - by players who do not
 * exist, on instruments that do not exist. Nothing is sampled, nothing is noise; everything is calculated:
 *
 *   PLAYERS  each with a source of its own (a reed, a pipe, a bow, a voice, a blade), a place in the room, an entry a
 *            little late, a pitch that is found from below, a vibrato that only comes once the note is held, an effort
 *            that rises and falls and makes the tone brighter, not only louder;
 *   HANDS    that strike or pluck: the place on the string, the softness of the felt, two or three strings a key that beat,
 *            a fast first sound and a slow one behind it;
 *   A BODY   everything goes through it: its curve (45 points) and its own resonances. Because the pitch moves and the body
 *            does not, every partial swells and shrinks at its own time - that is what makes it sound like a thing;
 *   voices sing vowels: the body itself changes shape while the note stands.
 *
 * A strip is stereo. It runs from the first moment of the note into a loop of 4.5 s without a seam: every movement in it
 * goes round a whole number of times. All of this costs nothing while playing: it is on the tape. */
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include <chrono>

namespace heul {
constexpr float PI = 3.14159265358979f, TAU = 6.28318530717959f;
constexpr int GRID = 45;
constexpr float TAPE_SR = 24000.0f;
constexpr int FFT = 4096, LOOP = 108000, LONGEST = 168000;      /* 4.5 s; 7 s */
constexpr int FIRST_KEY = 23, KEY_STEP = 4, NTAPES = 23;     /* keys 23, 27 ... 111 */

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }
inline float smooth01(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
inline float keyHz(float n) { return 440.0f * std::pow(2.0f, (n - 69.0f) / 12.0f); }

enum Source { NOBODY, REED, PIPE, BOW, THROAT, BLADE };
/* a group of players who hold a note */
struct Players {
    Source src = NOBODY; int n = 0;
    float level = 0;        /* dB */
    int octave = 0;
    float place = 0.13f;    /* reed: the pulse's width; bow: how far from the bridge (0..0.5) */
    float detune = 0;       /* cents: how far the players are apart */
    float vib = 0, vibHz = 5;   /* cents, Hz: the vibrato of a held note */
    float late = 0;         /* s: the last one comes in this much later */
    float rise = 0.1f;      /* s: how a player starts */
    float scoop = 0;        /* cents: from how far below the pitch is found */
    float effort = 0;       /* 0..1: how much the effort comes and goes */
    float bloom = 0;        /* s: the group comes up slowly behind something else (0: at once) */
};
/* a hand that strikes or plucks */
struct Hand {
    float level = -99;      /* dB (-99: none) */
    int octave = 0, strings = 2;
    bool bell = false;      /* partials of a bell, tuned to octaves, fifths and fourths - or of a string */
    float place = 0.12f;    /* where on the string (0..0.5) */
    float hard = 2500;      /* Hz: a felt lets less through than a nail */
    float decay = 6, damp = 0.4f;   /* s to -60 dB of a middle C; how much faster the higher partials die */
    float after = -14;      /* dB: the slow sound behind the first one */
    float beat = 2;         /* cents between the strings */
    float stiff = 1;        /* how far a string's partials are stretched */
    float thump = -30;      /* dB: the blow itself, heard through the body */
};
/* how a preset's tapes are recorded */
struct Recipe {
    Players a, b; Hand hand;
    float start = 1.6f;     /* s: the way into the loop */
    float ripple = 5;       /* dB: how strong the body's own resonances are */
    float from = 0, to = 0; /* the vowels: 0: none, 1: mm, 2: oo, 3: oh, 4: ah */
    bool holds() const { return a.src != NOBODY; }
};

constexpr float LIFT_HZ[5] = { 80, 120, 175, 240, 330 };
struct Tape { std::vector<int16_t> pcm; float lift[5] = { 1, 1, 1, 1, 1 }; float gain = 0, hz = 0; int start = 0, frames = 0; };      /* (left, right, left ...) */
struct TapeSet { bool holds = true; Tape tape[NTAPES]; };

struct Dice {
    uint32_t s; explicit Dice(uint32_t seed) : s(seed * 2654435761u | 1u) { next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float)(next() >> 8) / 16777216.0f; }
    float gauss() { float a = 0; for (int i = 0; i < 6; i++) a += uni(); return (a - 3.0f) * 1.414f; }
};

inline float bodyDb(const float *curve, float hz)
{
    float x = std::log(clampf(hz, 50.0f, 8000.0f) / 50.0f) / std::log(160.0f) * (float)(GRID - 1);
    int i = std::min(GRID - 2, (int)x); float f = x - (float)i;
    return curve[i] + (curve[i + 1] - curve[i]) * f;
}
class TapeMaker
{
public:
    TapeMaker() : tw((size_t)FFT / 2) { for (int i = 0; i < FFT / 2; i++) tw[(size_t)i] = std::polar(1.0f, TAU * (float)i / (float)FFT); }

    void make(const Recipe &r, const float *curve, float top, uint32_t seed, int index, Tape &out) const
    {
        const float want = keyHz((float)(FIRST_KEY + KEY_STEP * index));
        const double turns = 2.0 * std::round((double)want * LOOP / (double)TAPE_SR / 2.0);     /* a whole (even: DST's octave below) number a loop */
        const float hz = (float)(turns * (double)TAPE_SR / LOOP);
        out.hz = hz; out.start = r.holds() ? ((int)(r.start * TAPE_SR) & ~15) : 0; out.frames = r.holds() ? out.start + LOOP : LONGEST;
        const size_t n = (size_t)out.frames;
        std::vector<Cx> x(n);           /* left + i right */
        if (r.a.src != NOBODY) play(r.a, turns, hz, top, seed * 31u + 1u, out, x);
        if (r.b.src != NOBODY) play(r.b, turns, hz, top, seed * 31u + 2u, out, x);
        if (r.hand.level > -98) strike(r.hand, hz, seed * 31u + 3u, r.holds() ? out.start : out.frames, x);
        through(r, curve, top, seed, hz, x);
        /* every strip as loud as the next to the ear: its first two and a half seconds, or a struck note's first half */
        const size_t from = r.holds() ? 2400 : 0, to = r.holds() ? 60000 : 12000;
        double e = 1e-14; Cx z1, z2; const float c = 1.0f - std::exp(-TAU * 170.0f / TAPE_SR), b = 1.0f - std::exp(-TAU * 5200.0f / TAPE_SR);
        for (size_t i = from; i < to; i++) { z1 += (x[i] - z1) * c; z2 += (x[i] - z1 - z2) * b; e += (double)std::norm(z2); }
        /* DEEP: how much is missing to the ear when everything below a frequency is taken away */
        for (int q = 0; q < 5; q++) {
            Cx w1, w2, y1, y2; double all = 1e-14, rest = 1e-14; const float h = 1.0f - std::exp(-TAU * LIFT_HZ[q] / TAPE_SR);
            for (size_t i = from; i < std::min(to, from + 24000); i++) {
                y1 += (x[i] - y1) * c; const Cx heard = x[i] - y1; all += (double)std::norm(heard);
                w1 += (heard - w1) * h; const Cx p = heard - w1; w2 += (p - w2) * h; rest += (double)std::norm(p - w2);
            }
            out.lift[q] = std::min(2.6f, (float)std::sqrt(all / rest));
        }
        const float even = (r.holds() ? 0.085f : 0.05f) * dbToGain(-6.0f * smooth01((std::log2(hz / 440.0f) - 0.6f) / 2.2f)) / (float)std::sqrt(e / (double)(to - from) / 2);
        float pk = 1e-9f; for (auto &v : x) pk = std::max({ pk, std::abs(v.real()), std::abs(v.imag()) });
        out.gain = pk * even / 32767.0f; out.pcm.resize(2 * n);
        for (size_t i = 0; i < n; i++) { out.pcm[2 * i] = (int16_t)std::lround(x[i].real() / pk * 32767.0f); out.pcm[2 * i + 1] = (int16_t)std::lround(x[i].imag() / pk * 32767.0f); }
    }

private:
    typedef std::complex<float> Cx;
    std::vector<Cx> tw;
    static Cx mul(Cx a, Cx b) { return { a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real() }; }

    void fft(Cx *a, bool back) const
    {
        for (size_t i = 1, j = 0; i < FFT; i++) { size_t b = FFT >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
        for (size_t l = 2; l <= FFT; l <<= 1)
            for (size_t i = 0, h = l / 2, st = FFT / l; i < FFT; i += l)
                for (size_t k = 0; k < h; k++) { const Cx w = back ? tw[k * st] : std::conj(tw[k * st]), t = mul(a[i + k + h], w); a[i + k + h] = a[i + k] - t; a[i + k] += t; }
    }

    /* what a source gives out: partial h at full effort, and at none (dB) */
    static float partial(const Players &p, int h, bool full)
    {
        const float o = std::log2((float)h); float db = 0;
        switch (p.src) {
            case REED:   db = 20 * std::log10(0.12f + std::abs(std::sin(PI * (float)h * p.place))) + (full ? 0.0f : -5.0f * o); break;
            case PIPE:   { static const float P[8] = { 0, -9, -5, -17, -13, -24, -20, -30 }; db = h <= 8 ? P[h - 1] : -99.0f; db += full ? 0.0f : (h == 2 ? 5.0f : -3.0f * o); } break;
            case BOW:    db = 14 * std::log10(0.10f + std::abs(std::sin(PI * (float)h * p.place))) + (full ? 0.0f : -6.5f * o); break;
            case THROAT: db = (h == 1 ? 2.0f : 0.0f) + (full ? 0.0f : -7.0f * o); break;
            case BLADE:  db = h == 1 ? 0.0f : h == 2 ? -21.0f : h == 3 ? -30.0f : h == 4 ? -40.0f : -99.0f; db += full ? 0.0f : -6.0f * o; break;
            default: break;
        }
        return db;
    }
    void play(const Players &p, double turns, float hz, float top, uint32_t seed, const Tape &t, std::vector<Cx> &x) const
    {
        constexpr int W = 8192;
        const double oct = std::pow(2.0, p.octave); const float f0 = hz * (float)oct;
        if (f0 > 6500) return;
        std::vector<float> tab[2]; Dice d(seed);
        for (auto &w : tab) w.assign((size_t)W + 3, 0.0f);
        /* Every player's partials start wherever they like (no two players alike): in step they would be a train of pulses, and
           low down one hears every single one - it rattles like a creaking voice. And a low key's partials far up lie closer
           together than the ear can tell apart, they only buzz: from the tenth on (at least 600 Hz) they step back */
        auto shape = [&](int j) {
            Dice own(seed * 131u + (uint32_t)j * 17u + 3u);        /* (its own: how many partials a key has must not change how its players play) */
            std::vector<Cx> sum((size_t)W);        /* (dark in the real part, bright in the imaginary one) */
            const float calm = std::max(10.0f * f0, 600.0f);
            for (int h = 1; h < 200 && f0 * (float)h < std::min(7600.0f, std::max(2.4f * top, 2.0f * f0)); h++) {
                const float f = f0 * (float)h, less = f > calm ? -14.0f * std::log2(f / calm) * smooth01((220.0f - f0) / 130.0f) : 0.0f, ph = TAU * own.uni();
                const float a = dbToGain(partial(p, h, false) + less), b = dbToGain(partial(p, h, true) + less); if (b < 2e-5f && a < 2e-5f) continue;
                Cx z = std::polar(1.0f, ph); const Cx w = std::polar(1.0f, TAU * (float)h / W);
                for (int i = 0; i < W; i++) { sum[(size_t)i] += Cx(a * z.imag(), b * z.imag()); z = mul(z, w); }
            }
            for (int i = 0; i < W + 3; i++) { tab[0][(size_t)i] = sum[(size_t)(i & (W - 1))].real(); tab[1][(size_t)i] = sum[(size_t)(i & (W - 1))].imag(); }
        };
        /* the tilt between the two is what effort sounds like; the group's power does not depend on its number */
        const float level = dbToGain(p.level) / std::sqrt((float)p.n), ls = (float)LOOP / TAPE_SR; const int n = t.frames; constexpr int B = 16;
        for (int j = 0; j < p.n; j++) {
            shape(j);
            const float at = p.n > 1 ? (float)j / (float)(p.n - 1) : 0.5f;
            const float side = p.n > 1 ? (((j & 1) ? 1.0f : -1.0f) * (0.35f + 0.6f * d.uni())) : 0.0f, gl = std::sqrt(0.5f * (1 - side)), gr = std::sqrt(0.5f * (1 + side));
            const double cents = p.n > 1 ? p.detune * (2 * at - 1) : 0, N = std::round(turns * oct * std::pow(2.0, cents / 1200.0));
            const float enter = p.late * d.uni(), vm = std::max(1.0f, std::round(p.vibHz * (0.9f + 0.2f * d.uni()) * ls)), vp = TAU * d.uni();
            const float drift = 1.0f + (float)(j % 3), dp = TAU * d.uni(), em = 1.0f + (float)((j + 1) % 3), ep = TAU * d.uni(), em2 = 4.0f + (float)(j % 4), ep2 = TAU * d.uni(), first = d.uni();
            const float vb = f0 * (std::pow(2.0f, p.vib * (0.8f + 0.4f * d.uni()) / 1200.0f) - 1.0f) / (vm / ls) / TAU, db = f0 * (std::pow(2.0f, (p.n > 1 ? 3.5f : 2.0f) / 1200.0f) - 1.0f) / (drift / ls) / TAU;
            const float sc = f0 * (1.0f - std::pow(2.0f, -p.scoop * (0.6f + 0.8f * d.uni()) / 1200.0f)), tau = 0.05f + 0.08f * d.uni();
            double was = 0; float wa = 0, we = 0;
            for (int i = 0; i < n + B; i += B) {
                const float s = (float)i / TAPE_SR, u = std::max(0.0f, s - enter), loop = (float)((double)i - t.start) / (float)LOOP;
                const float deep = smooth01((u - 0.18f) / 0.75f);           /* the vibrato waits */
                const double phase = first + N * (double)i / LOOP + (double)(vb * deep * std::sin(TAU * vm * loop + vp) + db * std::sin(TAU * drift * loop + dp)) - (double)(sc * tau * (1.0f - std::exp(-u / tau)));
                const float move = 0.80f * std::sin(TAU * em * loop + ep) + 0.20f * std::sin(TAU * em2 * loop + ep2) + 0.12f * deep * (p.vib > 0 ? std::sin(TAU * vm * loop + vp) : 0.0f);
                const float up = smooth01(u / std::max(0.004f, p.rise)) * (p.bloom > 0 ? smooth01((s - 0.12f) / p.bloom) : 1.0f);
                const float e = clampf((0.68f + 0.30f * p.effort * move) * (0.35f + 0.65f * smooth01(u / (2.2f * p.rise + 0.03f))), 0, 1), a = level * up * dbToGain(2.4f * p.effort * move);
                if (i > 0) {
                    double q = was; const double dq = (phase - was) / B; float A = wa, E = we; const float dA = (a - wa) / B, dE = (e - we) / B;
                    for (int k = i - B; k < i && k < n; k++) {
                        const float y = (float)((q - std::floor(q)) * W); const int z = (int)y; const float f = y - (float)z;
                        const float lo = tab[0][(size_t)z] + (tab[0][(size_t)z + 1] - tab[0][(size_t)z]) * f, hi = tab[1][(size_t)z] + (tab[1][(size_t)z + 1] - tab[1][(size_t)z]) * f;
                        const float v = A * (lo + (hi - lo) * E);
                        x[(size_t)k] += Cx(v * gl, v * gr);
                        q += dq; A += dA; E += dE;
                    }
                }
                was = phase; wa = a; we = e;
            }
        }
    }
    void strike(const Hand &h, float hz, uint32_t seed, int until, std::vector<Cx> &sum) const
    {
        std::vector<Cx> x((size_t)until);
        static const float BELL[8] = { 1.0f, 2.0f, 3.0f, 4.0f, 5.33f, 6.67f, 8.0f, 10.67f }, STRONG[8] = { 1.0f, 0.55f, 0.42f, 0.5f, 0.22f, 0.16f, 0.13f, 0.07f };
        Dice d(seed); const float f0 = hz * std::pow(2.0f, (float)h.octave), t1 = h.decay * std::pow(261.6f / f0, 0.45f), level = dbToGain(h.level);
        for (int p = 1; p <= (h.bell ? 8 : 90); p++) {
            const float ratio = h.bell ? BELL[p - 1] : (float)p * std::sqrt(1.0f + 0.00009f * h.stiff * (float)(p * p - 1)), f = f0 * ratio;
            const float r1 = d.uni(), r2 = d.uni(), r3 = d.uni(), r4 = d.uni();
            if (f > 5800) break;
            float a = level * (h.bell ? STRONG[p - 1] : 0.08f + std::abs(std::sin(PI * (float)p * h.place)));
            const float w = f / std::max(h.hard, 1.5f * f0); a /= 1.0f + w * w;
            const float dec = std::max(0.04f, t1 / (1.0f + h.damp * (ratio - 1.0f)));
            for (int s = 0; s < h.strings; s++) {
                const float off = h.strings > 1 ? h.beat * ((float)s / (float)(h.strings - 1) - 0.5f) * (0.75f + 0.5f * r1) : 0, side = h.strings > 1 ? ((float)s / (float)(h.strings - 1) * 2 - 1) * 0.55f : 0;
                /* the first sound: all strings together, quickly given to the body; the second: what stays between them */
                const Cx wd = std::polar(1.0f, TAU * f * std::pow(2.0f, off / 1200.0f) / TAPE_SR); Cx z = std::polar(1.0f, 0.7f * (r2 - 0.5f) + (float)s * 0.5f * (r3 - 0.5f));
                const float k1 = std::exp(-6.9078f / (dec * 0.32f * TAPE_SR)), k2 = std::exp(-6.9078f / (dec * TAPE_SR)), g = a / (float)h.strings, back = dbToGain(h.after + 5.0f * (r4 - 0.5f));
                float e1 = g * (1 - back), e2 = g * back; const float gl = std::sqrt(0.5f * (1 - side)), gr = std::sqrt(0.5f * (1 + side));
                const int len = std::min(until, (int)(dec * 1.4f * TAPE_SR));
                for (int i = 0; i < len; i++) { const float v = (e1 + e2) * z.imag(); x[(size_t)i] += Cx(v * gl, v * gr); z = mul(z, wd); e1 *= k1; e2 *= k2; if ((i & 1023) == 0) z /= std::abs(z); }
            }
        }
        if (h.thump > -59) { const int len = 110; const float g = level * dbToGain(h.thump); for (int i = 0; i < len; i++) { const float s = std::sin(PI * (float)i / (float)len), v = g * s * s * std::cos(PI * (float)i / (float)len); x[(size_t)i] += Cx(v, v); } }
        for (int i = 0; i < 48; i++) x[(size_t)i] *= smooth01((float)i / 48.0f);
        for (int i = 0; i < 7200; i++) x[(size_t)(until - 1 - i)] *= smooth01((float)i / 7200.0f);
        for (int i = 0; i < until; i++) sum[(size_t)i] += x[(size_t)i];
    }
    static float vowelDb(float v, float hz)
    {
        static const float F[5][4] = { { 0, 0, 0, 0 }, { 260, 950, 2100, 2900 }, { 330, 780, 2350, 3000 }, { 480, 860, 2500, 3050 }, { 720, 1180, 2650, 3150 } }, A[5][4] = { { 0, 0, 0, 0 }, { 6, -14, -16, -22 }, { 7, 0, -12, -14 }, { 8, 5, -8, -8 }, { 8, 8, -2, -3 } };
        const int i = std::min(3, (int)v); const float f = v - (float)i; float p = 0;
        for (int k = 0; k < 4; k++) { const float c = F[i][k] + (F[i + 1][k] - F[i][k]) * f, a = A[i][k] + (A[i + 1][k] - A[i][k]) * f, o = std::log2(hz / c) / (k == 0 ? 0.50f : 0.28f); p += dbToGain(2 * a) * std::exp(-o * o); }
        return 10 * std::log10(p + 0.08f);
    }
    /* the body as a filter: its curve, its resonances, the worn top; high up a key is mostly its first partial (or two
       neighbours on different strips would jump). Minimum phase: it answers at once */
    void body(const Recipe &r, const float *curve, float top, uint32_t seed, float hz, float vowel, std::vector<Cx> &H) const
    {
        Dice d(seed * 97u + 5u); float at[30], q[30], up[30]; const int m = 30;
        for (int i = 0; i < m; i++) { at[i] = 170.0f * std::pow(6500.0f / 170.0f, ((float)i + 0.7f * d.uni()) / (float)m); q[i] = 0.09f + 0.08f * d.uni(); up[i] = (i & 1 ? -0.8f : 1.0f) * (0.6f + 0.6f * d.uni()); }
        const float worn = std::max(top, 1.4f * hz), first = bodyDb(curve, hz), room = 45.0f - 48.0f * smooth01(std::log2(hz / 350.0f) / 1.6f);
        H.assign(FFT, Cx());
        for (int k = 0; k <= FFT / 2; k++) {
            const float f = std::max(20.0f, (float)k * TAPE_SR / FFT), x = f / worn;
            float db = bodyDb(curve, f); if (f > 1.5f * hz) db = std::min(db, first + room);
            for (int i = 0; i < m; i++) { const float o = std::log2(f / at[i]) / q[i]; if (std::abs(o) < 4) db += r.ripple * up[i] * std::exp(-0.5f * o * o); }
            if (vowel > 0) db += vowelDb(vowel, f);
            db -= 10 * std::log10(1.0f + x * x * x * x * x * x * x * x);
            db = std::max(db, first - 110.0f) - 60.0f * smooth01((f - 6500.0f) / 1800.0f) - 30.0f * smooth01((45.0f - f) / 30.0f);
            const float ln = db * 0.115129255f; H[(size_t)k] = ln; if (k > 0 && k < FFT / 2) H[(size_t)(FFT - k)] = ln;
        }
        fft(H.data(), true); for (auto &v : H) v /= (float)FFT;
        for (int i = 1; i < FFT / 2; i++) { H[(size_t)i] *= 2.0f; H[(size_t)(FFT - i)] = 0; }
        fft(H.data(), false); for (auto &v : H) v = std::exp(v);
        /* (2048 points long, its end faded) */
        fft(H.data(), true);
        for (int i = 0; i < FFT; i++) H[(size_t)i] = i < FFT / 2 ? Cx(H[(size_t)i].real() / (float)FFT * (1.0f - smooth01(((float)i - 1500.0f) / 548.0f))) : Cx();
        fft(H.data(), false);
    }
    void through(const Recipe &r, const float *curve, float top, uint32_t seed, float hz, std::vector<Cx> &x) const
    {
        const bool sings = r.to > 0; const int n = (int)x.size(), start = r.holds() ? n - LOOP : 0; constexpr int STEP = FFT / 2;
        std::vector<Cx> H[2], out((size_t)(n + FFT)), buf((size_t)FFT), two((size_t)FFT);
        body(r, curve, top, seed, hz, r.from, H[0]); if (sings) body(r, curve, top, seed, hz, r.to, H[1]);
        std::vector<Cx> other(sings ? (size_t)(n + FFT) : 0);
        for (int b = 0; b < n; b += STEP) {
            for (int i = 0; i < FFT; i++) buf[(size_t)i] = i < STEP && b + i < n ? x[(size_t)(b + i)] : Cx();
            fft(buf.data(), false);
            if (sings) { for (int i = 0; i < FFT; i++) two[(size_t)i] = mul(buf[(size_t)i], H[1][(size_t)i]) / (float)FFT; fft(two.data(), true); for (int i = 0; i < FFT; i++) other[(size_t)(b + i)] += two[(size_t)i]; }
            for (int i = 0; i < FFT; i++) buf[(size_t)i] = mul(buf[(size_t)i], H[0][(size_t)i]) / (float)FFT;
            fft(buf.data(), true); for (int i = 0; i < FFT; i++) out[(size_t)(b + i)] += buf[(size_t)i];
        }
        for (int i = 0; i < n; i++) {
            Cx v = out[(size_t)i];
            if (sings) {        /* the mouth opens with the note, and then keeps moving, slowly */
                const float loop = TAU * (float)(i - start) / (float)LOOP, w = smooth01((float)i / TAPE_SR / 1.2f) * (0.62f + 0.30f * std::sin(loop) + 0.08f * std::sin(3 * loop + 1));
                v = v * (1 - w) + other[(size_t)i] * w;
            }
            x[(size_t)i] = v;
        }
    }
};
} // namespace heul
