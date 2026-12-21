/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
/* The tapes: before a preset plays, a strip is computed for every fourth key - like the original's one recording a key,
 * but calculated, not recorded. Two kinds:
 *   SUSTAINED  a loop of 5.5 s made in the frequency domain: every partial is a steady line (the pitch) in a cloud of
 *              its own (many players, breath, bow - the texture), so it is thick and alive and still exactly in tune;
 *   STRUCK     8 s from the strike on: partials that beat, flutter and die at their own speed, and the knock of the body.
 * What makes the instruments differ is the preset's curve: the body it sounds through (45 points, 50 Hz to 8 kHz). */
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
constexpr int LOOP = 1 << 17, STRIP = 192000;
constexpr int FIRST_KEY = 23, KEY_STEP = 4, NTAPES = 23;     /* keys 23, 27 ... 111 */

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }
inline float smooth01(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
inline float keyHz(float n) { return 440.0f * std::pow(2.0f, (n - 69.0f) / 12.0f); }

enum Kind { SUSTAINED, STRUCK };

/* how a preset's tapes are made */
struct Recipe {
    Kind kind;
    float cloud;            /* 0..1: how much of a partial is its cloud (sustained); how much it flutters (struck) */
    float spread;           /* cents: the cloud's width; struck: how far the two strings of a key are apart */
    float beat;             /* cents: a second pair of players beside the line (an accordion's), 0: none */
    float even;             /* dB: the even partials */
    float low;              /* dB: the first partial, against its body (weak: hollow, far away) */
    float decay, damp;      /* struck: s to -60 dB of a middle C's first partial; how much faster the higher ones die */
    float stiff;            /* struck: how far the partials are stretched (0: a string ... 1: a bar, a bell) */
    float knock;            /* struck: the body's knock, dB (-60: none) */
    float chime;            /* struck: a metal partial far above, dB (-60: none) */
};

struct Tape { std::vector<int16_t> pcm; float gain = 0, hz = 0; };
struct TapeSet { Kind kind = SUSTAINED; Tape tape[NTAPES]; };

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
inline float earWeight(float hz)
{
    float lo = hz * hz / (hz * hz + 170.0f * 170.0f), o = std::log2(hz / 3000.0f);
    return lo * (1.0f + 0.6f * std::exp(-o * o));
}

class TapeMaker
{
public:
    TapeMaker() : tw((size_t)LOOP / 2) { for (int i = 0; i < LOOP / 2; i++) tw[(size_t)i] = std::polar(1.0f, TAU * (float)i / (float)LOOP); }

    void make(const Recipe &r, const float *curve, float top, uint32_t seed, int index, Tape &out)
    {
        const float hz = keyHz((float)(FIRST_KEY + KEY_STEP * index));
        if (r.kind == SUSTAINED) sustained(r, curve, top, seed, hz, out); else struck(r, curve, top, seed, hz, out);
    }

private:
    std::vector<std::complex<float>> tw;

    /* the partials' ratios to the key: a string's, a little stretched - or a bell tuned to octave, fifth, fourth ... */
    static float ratioOf(const Recipe &r, int h)
    {
        static const float BELL[8] = { 1.0f, 2.0f, 3.0f, 4.0f, 5.33f, 6.67f, 8.0f, 10.67f };
        if (r.kind == SUSTAINED) return (float)h;
        if (r.stiff > 0.5f) return h <= 8 ? BELL[h - 1] : 0.0f;
        return (float)h * std::sqrt(1.0f + 0.00006f * (float)(h * h - 1));
    }
    /* the partials' levels: the body, the machine's worn top (never below the key itself), every key equally loud to
       the ear (the highest step back a little) */
    static std::vector<float> levels(const Recipe &r, const float *curve, float hz, float top)
    {
        std::vector<float> a; float loud = 0, first = 0; top = std::max(top, 1.4f * hz);
        for (int h = 1; h <= 110; h++) {
            const float f = hz * ratioOf(r, h);
            if (f <= 0 || f > 7600.0f) break;
            const float x = f / top, worn = 1.0f / std::sqrt(1.0f + x * x * x * x * x * x * x * x);
            float db = bodyDb(curve, f) + ((h & 1) == 0 ? r.even : 0.0f) + (h == 1 ? r.low : 0.0f);
            /* high up a key is mostly its first partial (or two neighbours on different strips would jump) */
            if (h == 1) first = db; else db = std::min(db, first + 45.0f - 48.0f * smooth01(std::log2(hz / 350.0f) / 1.6f));
            a.push_back(dbToGain(db) * worn * (1.0f - smooth01((f - 6300.0f) / 1300.0f)));
            float w = a.back() * earWeight(f); loud += w * w;
        }
        const float n = 0.12f / std::sqrt(loud + 1e-20f) * dbToGain(-6.0f * smooth01((std::log2(hz / 440.0f) - 0.6f) / 2.2f));
        for (auto &v : a) v *= n;
        return a;
    }
    static void store(const std::vector<float> &x, Tape &out)
    {
        float pk = 1e-9f; for (float v : x) pk = std::max(pk, std::abs(v));
        out.gain = pk / 32767.0f; out.pcm.resize(x.size());
        for (size_t i = 0; i < x.size(); i++) out.pcm[i] = (int16_t)std::lround(x[i] / pk * 32767.0f);
    }
    void ifft(std::vector<std::complex<float>> &a) const
    {
        const size_t N = a.size();
        for (size_t i = 1, j = 0; i < N; i++) { size_t b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
        for (size_t l = 2; l <= N; l <<= 1) {
            const size_t h = l / 2, st = N / l;
            for (size_t i = 0; i < N; i += l)
                for (size_t k = 0; k < h; k++) {
                    const auto w = tw[k * st]; const auto v = a[i + k + h];
                    const std::complex<float> t(v.real() * w.real() - v.imag() * w.imag(), v.real() * w.imag() + v.imag() * w.real());
                    a[i + k + h] = a[i + k] - t; a[i + k] += t;
                }
        }
    }
    void sustained(const Recipe &r, const float *curve, float top, uint32_t seed, float hz, Tape &out)
    {
        const float bin = TAPE_SR / (float)LOOP;
        const int k1 = 2 * (int)std::lround(hz / bin / 2.0f);       /* even: the line is in phase half a loop further on (the other ear) */
        out.hz = (float)k1 * bin;
        auto lv = levels(r, curve, out.hz, top);
        std::vector<std::complex<float>> f((size_t)LOOP);
        Dice d(seed * 7919u + 13u);
        auto line = [&](int k, float a, float ph) { if (k > 0 && k < LOOP / 2) f[(size_t)k] += std::polar(a, ph); };
        for (int h = 1; h <= (int)lv.size(); h++) {
            const float a = lv[(size_t)h - 1]; const int k = k1 * h;
            const float ph = TAU * d.uni(), ph2 = TAU * d.uni(), ph3 = TAU * d.uni();
            /* the lowest partials stay a solid tone, the cloud grows with the higher ones */
            const float c = r.cloud * (h == 1 ? 0.30f : h == 2 ? 0.55f : h == 3 ? 0.8f : 1.0f);
            const float solid = std::sqrt(1.0f - c * c);
            if (r.beat > 0 && h > 1) {
                int o = std::max(2, 2 * (int)std::lround((float)k * (std::pow(2.0f, r.beat / 1200.0f) - 1.0f) / 2.0f));
                float side = h == 2 ? 0.25f : 0.45f;
                line(k, a * solid * std::sqrt(1.0f - 2 * side * side), ph); line(k + o, a * solid * side, ph2); line(k - o, a * solid * side, ph3);
            } else line(k, a * solid, ph);
            if (c > 0.01f) {
                const float sg = std::max(1.5f, (float)k * (std::pow(2.0f, r.spread / 1200.0f) - 1.0f));
                const int w = (int)(sg * 3.2f);
                const float g = a * c / std::sqrt(sg * 1.7725f);     /* the cloud's power: that of one line */
                for (int i = -w; i <= w; i++) {
                    float u = (float)i / sg, m = g * std::exp(-0.5f * u * u) * std::sqrt(-std::log(1e-6f + 0.999f * d.uni()));
                    line(k + i, m, TAU * d.uni());
                }
            }
        }
        ifft(f);
        std::vector<float> x((size_t)LOOP);
        for (size_t i = 0; i < x.size(); i++) x[i] = f[i].real();
        store(x, out);
    }
    void struck(const Recipe &r, const float *curve, float top, uint32_t seed, float hz, Tape &out)
    {
        out.hz = hz;
        auto lv = levels(r, curve, hz, top);
        Dice d(seed * 7919u + 29u);
        std::vector<float> x((size_t)STRIP, 0.0f);
        const float t1 = r.decay * std::pow(261.6f / hz, 0.4f);
        for (int h = 1; h <= (int)lv.size(); h++) {
            const float f = hz * ratioOf(r, h);
            const float dec = std::max(0.05f, t1 / (1.0f + r.damp * (float)(h - 1))), k = std::exp(-6.9078f / (dec * TAPE_SR));
            const int len = std::min(STRIP, (int)(dec * 1.35f * TAPE_SR));
            const float cents = r.spread * (0.7f + 0.6f * d.uni()), side = h == 1 ? 0.12f : 0.42f;
            const float fl = r.cloud * (h == 1 ? 0.35f : 1.0f), fr = 3.0f + 4.5f * d.uni(), fp = TAU * d.uni(), fr2 = 0.7f + 1.3f * d.uni();
            std::complex<float> p = std::polar(1.0f, TAU * d.uni()), q = p * std::polar(1.0f, 1.2f * (d.uni() - 0.5f));    /* (struck together) */
            const auto wp = std::polar(1.0f, TAU * f / TAPE_SR), wq = std::polar(1.0f, TAU * f * std::pow(2.0f, cents / 1200.0f) / TAPE_SR);
            float env = lv[(size_t)h - 1], am = 1, amNext = 1;
            for (int i = 0; i < len; i++) {
                if ((i & 63) == 0) {
                    float t = (float)(i + 64) / TAPE_SR; am = amNext;
                    amNext = 1.0f + fl * smooth01(t * 4) * (0.55f * std::sin(TAU * fr * t + fp + 1.5f * std::sin(TAU * fr2 * t)) + 0.35f * std::sin(TAU * fr2 * t + 2 * fp));
                    p *= 1.0f / std::abs(p); q *= 1.0f / std::abs(q);
                }
                const float a = env * (am + (amNext - am) * (float)(i & 63) / 64.0f);
                x[(size_t)i] += a * (p.imag() * (1 - side) + q.imag() * side);
                p = { p.real() * wp.real() - p.imag() * wp.imag(), p.real() * wp.imag() + p.imag() * wp.real() };
                q = { q.real() * wq.real() - q.imag() * wq.imag(), q.real() * wq.imag() + q.imag() * wq.real() };
                env *= k;
            }
        }
        auto ring = [&](float f, float a, float dec, float ph) {
            for (int i = 0; i < (int)(dec * 1.3f * TAPE_SR) && i < STRIP; i++) { float t = (float)i / TAPE_SR; x[(size_t)i] += a * std::exp(-6.9f * t / dec) * std::sin(TAU * f * t + ph); }
        };
        if (r.knock > -59) { static const float M[7] = { 92, 141, 203, 318, 447, 690, 1130 }; for (int m = 0; m < 7; m++) ring(M[m], 0.10f * dbToGain(r.knock) / (1.0f + 0.35f * (float)m), 0.16f / (1.0f + 0.25f * (float)m), 0.0f); }
        if (r.chime > -59) { /* (two octaves of it, the one fading into the other from key to key) */
            float f = hz; while (f < 1400) f *= 2;
            const float u = clampf(std::log2(f / 1400.0f), 0, 1) * PI / 2, c = 0.11f * dbToGain(r.chime);
            for (int o = 0; o < 2; o++) { const float g = c * (o ? std::sin(u) : std::cos(u)), q = o ? f / 2 : f; if (g > 1e-5f) { ring(q, g, 0.5f, 0); ring(q * 1.5f, 0.6f * g, 0.3f, 0); } }
        }
        /* the strike: 1.5 ms, no click; the end: faded */
        for (int i = 0; i < 36; i++) x[(size_t)i] *= smooth01((float)i / 36.0f);
        for (int i = 0; i < 4800; i++) x[(size_t)(STRIP - 1 - i)] *= (float)i / 4800.0f;
        /* every strip as loud as the next, as it is heard in its first half second */
        double e = 1e-12; float z = 0; const float c = 1.0f - std::exp(-TAU * 170.0f / TAPE_SR);
        for (int i = 0; i < 12000; i++) { z += (x[(size_t)i] - z) * c; e += (double)(x[(size_t)i] - z) * (x[(size_t)i] - z); }
        const float even = 0.05f * dbToGain(-6.0f * smooth01((std::log2(hz / 440.0f) - 0.6f) / 2.2f)) / (float)std::sqrt(e / 12000.0);
        for (auto &v : x) v *= even;
        store(x, out);
    }
};
} // namespace heul
