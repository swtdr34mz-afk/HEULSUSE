/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
/* HEULSUSE's sound: a tape-replay keyboard whose tapes are recorded by imaginary players (Tapes.h). Every note plays its key's strip; all the
 * notes hang on ONE transport (one waver, one tremolo, one slow breath), run together through the preset's tape
 * (its worn top) and then melt in a glue, an ensemble and a dark hall. */
#pragma once
#include "Tapes.h"
#include "Presets.h"
#include <cstring>

namespace heul {
constexpr int MAX_NOTES = 12, SLOTS = 28, CHUNK = 32;

inline float coef(float seconds, float rate) { return seconds <= 0.0f ? 1.0f : -std::expm1(-1.0f / (seconds * rate)); }

/* ------------------------------------------------------------------------------ the library --- */
/* makes the tapes on a thread of its own, keeps them for every instance until the last one closes */
class Library
{
public:
    Library() { for (auto &r : ready) r.store(nullptr); worker = std::thread([this] { work(); }); }
    ~Library() { { std::lock_guard<std::mutex> l(m); quit = true; } wake.notify_all(); worker.join(); }
    /* the audio thread: the preset's tapes, or none yet (then they are being made) */
    const TapeSet *peek(int p) { auto *s = ready[(size_t)p].load(std::memory_order_acquire); if (!s) wanted.store(p, std::memory_order_release); return s; }
    /* anywhere else: waits for them */
    const TapeSet *get(int p)
    {
        if (auto *s = ready[(size_t)p].load(std::memory_order_acquire)) return s;
        std::lock_guard<std::mutex> l(making);
        if (auto *s = ready[(size_t)p].load(std::memory_order_acquire)) return s;
        auto s = std::make_unique<TapeSet>(); s->holds = PRESETS[p].tape.holds();
        std::atomic<int> next { 0 };
        auto run = [&] { for (int i; (i = next++) < NTAPES;) maker.make(PRESETS[p].tape, curves[p], PRESETS[p].top, (uint32_t)p + 1, i, s->tape[i]); };
        std::thread second(run); run(); second.join();
        own[(size_t)p] = std::move(s);
        ready[(size_t)p].store(own[(size_t)p].get(), std::memory_order_release);
        return own[(size_t)p].get();
    }
    const float (*curves)[GRID] = CURVES;       /* (the fitting tool hands in its own) */
private:
    void work()
    {
        std::unique_lock<std::mutex> l(m);
        while (!quit) {
            wake.wait_for(l, std::chrono::milliseconds(15));
            int p = wanted.exchange(-1);
            if (p >= 0 && !quit) { l.unlock(); get(p); l.lock(); }
        }
    }
    TapeMaker maker;
    std::atomic<const TapeSet *> ready[NPRESETS];
    std::unique_ptr<TapeSet> own[NPRESETS];
    std::atomic<int> wanted { -1 };
    std::mutex m, making; std::condition_variable wake; bool quit = false;
    std::thread worker;
};

/* ------------------------------------------------------------------------------ building blocks --- */
struct Delay {
    std::vector<float> buf;
    int w = 0, mask = 0;
    void init(int maxLen) { int n = 1; while (n < maxLen + 4) n <<= 1; buf.assign((size_t)n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill(buf.begin(), buf.end(), 0.0f); }
    void push(float x) { buf[(size_t)w] = x; w = (w + 1) & mask; }
    float read(float d) const
    {
        d = clampf(d, 1.0f, (float)mask - 2.0f); int i = (int)d; float f = d - (float)i;
        float a = buf[(size_t)((w - i) & mask)], b = buf[(size_t)((w - i - 1) & mask)];
        return a + (b - a) * f;
    }
};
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
    float low(float x) { float l, h; run(x, l, h); return l; }
};

/* ------------------------------------------------------------------------------ the controls --- */
struct Controls {
    float sink = 0;         /* 0..1: the pitch goes down, up to 3 octaves */
    float wobble = 0;       /* 0..1: how unsteady the tape runs, and how it comes up to speed */
    float arrive = 0;       /* 0..1: the swell (attack) */
    float stay = 0.3f;      /* 0..1: the fade (release), 0.3: the preset's own; 1: the note stays */
    float reverb = 0, chorus = 0, dst = 0, drown = 0;
    float closer = 0.8f;    /* 0..1: the level (1: pulled all the way towards you) */
    float gain = 0;         /* 0..1: how hot the tape is: warmth, then a light drive (Hot) */
    float vol = 0.5f;       /* 0..1: the level that goes out (0.5: as it is, 1: up to 9 dB more) */
    float deep = 0;         /* 0 or 1: low chords stay clear (see Engine::tidy) */
    float bend = 0;         /* -1..1 */
    int preset = 0;
};
/* every part of a knob's way does something: the swell is heard from the first tenth on; the fade goes from the
   preset's own both ways, by the same factor per step */
inline float arriveSeconds(float v, const Preset &p)
{
    const float most = !p.tape.holds() ? std::min(4.0f, 0.28f * p.tape.hand.decay) : 8.0f;     /* (a struck note is gone after that) */
    return most * std::pow(v, !p.tape.holds() ? 1.3f : 1.45f);
}
constexpr float STAY_LOOP = 0.985f, STAY_OWN = 0.3f;        /* from STAY_LOOP on the notes stay */
inline float staySeconds(float v, float own)
{
    return v <= STAY_OWN ? 0.03f * std::pow(own / 0.03f, v / STAY_OWN) : own * std::pow(14.0f / own, (v - STAY_OWN) / (STAY_LOOP - STAY_OWN));
}

/* GAIN: a tape driven hotter, behind the soft hand, so every instrument meets it at the same level. All the way through its travel
   it grows warm down low and gathers soft, slightly lopsided harmonics; only the last quarter adds a light drive on top. The top
   goes past it, clean (what a chord's bass and its beating make of it up there is a crackle). At zero it is not there at all */
struct Hot {
    static constexpr float FROM = 1000.0f;
    float low[2] = {}, dc[2] = {}, a = 0, da = 0, lowC = 0, dcC = 0; Svf lid[2][2];
    void set(float from, float to, int k, float sr)
    {
        a = from; da = (to - from) / (float)k; lowC = coef(1.0f / (TAU * 170.0f), sr); dcC = coef(1.0f / (TAU * 8.0f), sr);
        for (auto &x : lid) { x[0].set(FROM, 0.54f, sr); x[1].set(FROM, 1.31f, sr); }
    }
    static float curve(float x) { return x / std::sqrt(1.0f + x * x); }
    static float level(float a) { return 1.0f + 0.35f * a; }        /* (about how much louder it comes out) */
    void run(float &l, float &r)
    {
        a += da; if (a < 1e-5f) { low[0] = l; low[1] = r; return; }
        const float in = std::min(1.0f, 4.0f * a), end = smooth01((a - 0.70f) / 0.30f), D = 1.2f + 3.0f * a, bias = 0.28f * a, rest = curve(bias), mk = (1.0f + 0.70f * a) / D, m = 1.0f + in * (level(a) - 1.0f) + 0.10f * end;
        float *x[2] = { &l, &r };
        for (int e = 0; e < 2; e++) {
            const float was = *x[e]; low[e] += (was - low[e]) * lowC;
            const float y = (curve((was + 2.0f * a * low[e]) * D + bias) - rest) * mk + 0.05f * end * (curve((was - low[e]) * 5.0f + 0.2f) - 0.19612f);
            const float clean = m * was + 1.1f * a * low[e]; float d = was + in * (y - was) - clean; dc[e] += (d - dc[e]) * dcC; d = lid[e][1].low(lid[e][0].low(d - dc[e]));
            *x[e] = (clean + d) * (1.0f - 0.26f * a);
        }
    }
};
struct Transport { float dst0 = 0, dst1 = 0, ratio = 1, speed = 1, breath = 0, trem = 1, still = 1; };

/* ------------------------------------------------------------------------------ one note --- */
struct Voice {
    float sr = 48000;
    bool active = false, held = false, stolen = false;
    int note = -1;
    uint64_t age = 0;
    const Preset *p = nullptr; const Tape *tape = nullptr; bool holds = true;
    double pos = 0;
    float force = 1, bright = 20000;     /* how hard the key was struck: how loud, how bright */
    float base = 1, t = 0, amp = 0, fade = 1, spin = 0, lpL = 0, lpR = 0, lpL2 = 0, lpR2 = 0;
    float cut = 0, cents = 0, lift = 1, lift0 = 1, under = 1;      /* DEEP: from where on it is heard, its pure pitch, what makes up for it, DST's octave below */
    Svf thinL[2], thinR[2]; bool thinned = false;
    float high = 0, high0 = 0; const Tape *above = nullptr; double pos2 = 0, base2 = 1;    /* DEEP: the same player an octave up, how much of him */
    float slow = 1;
    float env = 0, dx[2] = {}, ds[2] = { 1, 1 };        /* DST's memory */

    void prepare(float r) { sr = r; active = false; }
    void start(int nt, const Preset &pr, const TapeSet &set, uint64_t when, float wobble, float vel)
    {
        p = &pr; note = nt; age = when; active = held = true; stolen = false; holds = set.holds;
        tape = &set.tape[std::clamp((nt - FIRST_KEY + KEY_STEP / 2) / KEY_STEP, 0, NTAPES - 1)];
        base = keyHz((float)nt) / tape->hz * TAPE_SR / sr;
        force = dbToGain(16.0f * (std::pow(clampf(vel, 0.02f, 1.0f), 0.8f) - 0.826f)); bright = std::max(2.5f * keyHz((float)nt), 700.0f * std::pow(2.0f, 5.2f * vel));
        above = &set.tape[std::clamp((nt + 12 - FIRST_KEY + KEY_STEP / 2) / KEY_STEP, 0, NTAPES - 1)]; base2 = keyHz((float)nt + 12) / above->hz * TAPE_SR / sr; pos2 = 0; high = high0 = 0;
        thinned = false; cut = cents = 0; lift = lift0 = under = 1; for (int i = 0; i < 2; i++) thinL[i] = thinR[i] = Svf();
        pos = 0; t = 0; amp = 0; fade = 1; spin = -700.0f * wobble * wobble; slow = 1; lpL = lpR = lpL2 = lpR2 = 0; env = dx[0] = dx[1] = 0; ds[0] = ds[1] = 1;
    }
    void release() { held = false; }
    void steal() { held = false; stolen = true; }
    void drag(float s) { if (slow == 1.0f) slow = s; }     /* the tape starts afresh for the next chord; this one fades on the tape that was stopping */

    static float soft(float x) { x = clampf(x * 2.2f, -3.0f, 3.0f); return x * (27.0f + x * x) / (27.0f + 9.0f * x * x) / 2.2f; }
    /* DST: up to 44 dB into a rounded clip, a little lopsided (warm). Each key has its own, so a chord stays a chord and
       grows thick instead of grinding, with an octave below; antialiased (the clip's integral), and as loud as before, whatever the gain */
    static float dirtGain(float a) { return dbToGain(14.0f + 30.0f * a); }
    float dirt(float x, float G, int ear, float make, float in)
    {
        const float bias = 0.3f * in, v = x * G + bias, s = std::sqrt(1.0f + v * v);
        const float y = (v + dx[ear]) / (s + ds[ear]) - bias / std::sqrt(1.0f + bias * bias);
        dx[ear] = v; ds[ear] = s;
        return x + (y * make - x) * in;
    }
    /* the playing head: four points of each track; a held strip goes round from its end to where the note stands */
    void head(const Tape *tape, double at, float d, float up, float &l, float &r) const
    {
        const int i = (int)at, n = tape->frames; const float f = (float)(at - (double)i), g = f * f, h = g * f;
        const float w0 = 0.5f * (-h + 2 * g - f), w1 = 0.5f * (3 * h - 5 * g + 2), w2 = 0.5f * (-3 * h + 4 * g + f), w3 = 0.5f * (h - g);
        const int16_t *s = tape->pcm.data(), *a, *b, *c, *e;
        auto frame = [&](int k) { return s + 2 * (k < n ? k : k - LOOP); };
        if (!holds && i >= n - 3) { l = r = 0; return; }
        a = s + 2 * std::max(0, i - 1); b = s + 2 * i; c = frame(i + 1); e = frame(i + 2);
        l = soft((a[0] * w0 + b[0] * w1 + c[0] * w2 + e[0] * w3) * d) * up; r = soft((a[1] * w0 + b[1] * w1 + c[1] * w2 + e[1] * w3) * d) * up;
    }
    void render(float *L, float *R, int k, const Controls &cc, const Transport &tr, float drive, bool ending)
    {
        if (!active) return;
        const Preset &P = *p;
        const float dt = (float)k / sr;
        const bool stays = cc.stay >= STAY_LOOP && !stolen;
        const float att = P.attack + arriveSeconds(cc.arrive, P);
        if (!held) {
            if (stolen) fade = std::max(0.0f, fade - dt / 0.035f);
            else if (!stays) fade *= std::exp(-dt / (0.35f * staySeconds(cc.stay, ending ? 3.0f : P.release)));   /* (a stopping tape is heard to its end) */
        }
        t += dt;
        const float to = (stolen ? smooth01(fade) : fade) * smooth01(t / std::max(0.0015f, att)) * force * dbToGain(P.breath * 0.5f * tr.breath) * tr.trem * std::sqrt(tr.still * slow);
        const float step = (to - amp) / (float)k;
        const float d = drive * tape->gain, up = 1.0f / drive;
        spin *= std::exp(-dt / (0.08f + 1.2f * cc.wobble));
        const double inc = (double)base * (double)tr.ratio * (double)slow * std::pow(2.0, (double)(spin + cents) / 1200.0);
        /* a soft touch is a dark one; and a long ARRIVE opens as it swells */
        const float edge = bright * (cc.arrive > 0.01f ? 0.25f + 0.75f * smooth01(t / (att * 1.2f)) : 1.0f), open = edge > 9000 ? 1.0f : 1.0f - std::exp(-TAU * edge / sr);
        const double inc2 = inc / (double)base * base2; const float d2 = drive * above->gain, hs = (high - high0) / (float)k; const bool raised = high > 0.0001f || high0 > 0.0001f;
        const float liftBy = (lift - lift0) / (float)k;
        thinned |= cut > 0.5f; const bool thin = thinned; if (thin) for (auto *f : { thinL, thinR }) { const float hz = std::max(10.0f, cut); f[0].set(hz, 0.54f, sr); f[1].set(hz, 1.31f, sr); }    /* (once in, it stays in: no step) */
        const bool dirty = tr.dst0 > 0.0005f || tr.dst1 > 0.0005f;
        const float in = std::min(1.0f, 5.0f * tr.dst1), thick = !holds ? 0.0038f : 0.02f;
        const float deep = under * 1.1f * smooth01(1.4f * tr.dst1), follow = coef(0.02f, sr); const double half = 0.5 * (double)tape->hz / (double)TAPE_SR;
        float G = dirtGain(tr.dst0); const float dG = (dirtGain(tr.dst1) - G) / (float)k;
        for (int j = 0; j < k; j++) {
            amp += step;
            /* every key drives its own strip (a chord through one tape would grind its notes against each other) */
            float l, r; head(tape, pos, d, up, l, r);
            if (raised) { float a, b; high0 += hs; head(above, pos2, d2, up, a, b); const float lo = 1.0f - 0.86f * high0, hi = high0 * (1.6f - 0.6f * high0); l = l * lo + a * hi; r = r * lo + b * hi; }
            pos2 += inc2; if (holds && pos2 >= above->frames) pos2 -= LOOP;
            if (dirty) {
                /* an octave below the key, as strong as the key itself is just now, goes into the clip with it: it growls */
                env += (std::abs(l) + std::abs(r) - env) * follow;
                const double turns = pos * half; const float sub = env * deep * std::sin(TAU * (float)(turns - std::floor(turns)));
                l += sub; r += sub;
                G += dG; const float mk = std::sqrt(1.0f + thick * G * G) / G;
                l = dirt(l, G, 0, mk, in); r = dirt(r, G, 1, mk, in);
            }
            l *= amp; r *= amp;
            if (thin) { float x; for (auto &f : thinL) f.run(l, x, l); for (auto &f : thinR) f.run(r, x, r); }
            lift0 += liftBy; l *= lift0; r *= lift0;
            if (open < 1.0f) { lpL += (l - lpL) * open; lpR += (r - lpR) * open; lpL2 += (lpL - lpL2) * open; lpR2 += (lpR - lpR2) * open; l = lpL2; r = lpR2; }
            L[j] += l; R[j] += r;
            pos += inc; if (holds && pos >= tape->frames) pos -= LOOP;
        }
        if (holds) { while (pos >= tape->frames) pos -= LOOP; }
        else if (pos >= tape->frames - 4) { if (stays) { pos = 0; amp = 0; t = 0; } else active = false; }
        if (!held && !stays && fade < 2e-5f) active = false;
    }
};

/* ------------------------------------------------------------------------------ the hall --- */
struct Carpet {
    Delay d[8];
    float size = 1, middle = 0.28f, tone = 2600;
    float z[8] = {}, len[8] = {}, cur[8] = {}, ph[8] = {}, off[8] = {}, sr = 48000, damp = 0.25f, hpL = 0, hpR = 0, hpC = 0.01f;
    int tick = 0;
    void prepare(float rate)
    {
        sr = rate;
        const float ms[8] = { 43.7f, 51.3f, 59.9f, 67.1f, 73.3f, 83.9f, 91.1f, 101.7f };
        for (int i = 0; i < 8; i++) { len[i] = size * ms[i] * sr / 1000.0f; cur[i] = len[i]; d[i].init((int)(len[i] + 0.002f * sr) + 64); ph[i] = (float)i * 0.79f; }
        damp = coef(1.0f / (TAU * tone), sr); hpC = coef(1.0f / (TAU * 110.0f), sr);
        clear();
    }
    void clear() { for (auto &x : d) x.clear(); for (auto &v : z) v = 0; hpL = hpR = 0; }
    void run(float inL, float inR, float decay, float &oL, float &oR)
    {
        hpL += (inL - hpL) * hpC; hpR += (inR - hpR) * hpC; inL -= hpL; inR -= hpR;       /* no bass in the hall */
        if ((tick++ & 15) == 0)
            for (int i = 0; i < 8; i++) { ph[i] += 16.0f * TAU * (0.07f + 0.013f * (float)i) / sr; if (ph[i] > TAU) ph[i] -= TAU; off[i] = 0.0012f * sr * std::sin(ph[i]); }
        float a[8], o[8];
        for (int i = 0; i < 8; i++) { cur[i] += (len[i] + off[i] - cur[i]) * 0.01f; a[i] = o[i] = d[i].read(cur[i]); }
        for (int h = 1; h < 8; h <<= 1)
            for (int i = 0; i < 8; i += h << 1)
                for (int j = i; j < i + h; j++) { float x = a[j], y = a[j + h]; a[j] = x + y; a[j + h] = x - y; }
        for (int i = 0; i < 8; i++) { z[i] += (a[i] * 0.35355339f * decay - z[i]) * damp; d[i].push((i & 1 ? inR : inL) * 0.5f + z[i]); }
        /* around the notes, not on them: mostly opposite left and right, so it lifts no key and swallows none */
        float side = (o[0] + o[2] + o[4] + o[6]) * 0.5f, mid = (o[1] + o[3] + o[5] + o[7]) * 0.5f * middle;
        oL = mid + side; oR = mid - side;
    }
};
/* the ensemble, for the upper partials only (on the lowest it would be a comb: some keys loud, some thin) */
struct Ensemble {
    Delay d;
    float sr = 48000, ph = 0, low = 0, low2 = 0, c = 0.02f, t[4] = {}, now[4] = {};
    int tick = 0;
    void prepare(float rate) { sr = rate; d.init((int)(0.05f * sr)); c = coef(1.0f / (TAU * 900.0f), sr); for (auto &n : now) n = 0.0115f * sr; clear(); }
    void clear() { d.clear(); low = low2 = 0; }
    void run(float &l, float &r, float amount)
    {
        float m = 0.5f * (l + r), h = m - low; low += h * c; float h2 = h - low2; low2 += h2 * c;
        d.push(h2);
        if ((tick++ & 7) == 0) { ph += 8.0f * TAU * 0.31f / sr; if (ph > TAU) ph -= TAU; for (int k = 0; k < 4; k++) t[k] = (0.0115f + 0.0019f * std::sin(ph + (float)k * TAU * 0.25f)) * sr; }
        for (int k = 0; k < 4; k++) now[k] += (t[k] - now[k]) * 0.02f;
        l += amount * (d.read(now[0]) + d.read(now[1])); r += amount * (d.read(now[2]) + d.read(now[3]));
    }
};

/* CHORUS: six voices, three an ear, slow and wide. The lowest octave stays where it is (or keys would swim) */
struct Chorus {
    Delay d[2]; float sr = 48000, low[2] = {}, c = 0.02f, ph[3] = { 0, 2, 4 }, t[6] = {}, now[6] = {}; int tick = 0;
    void prepare(float rate) { sr = rate; for (auto &x : d) x.init((int)(0.04f * sr)); c = coef(1.0f / (TAU * 190.0f), sr); clear(); }
    void clear() { for (auto &x : d) x.clear(); low[0] = low[1] = 0; for (int i = 0; i < 6; i++) t[i] = now[i] = 0.012f * sr; }
    void run(float &l, float &r, float a)
    {
        low[0] += (l - low[0]) * c; low[1] += (r - low[1]) * c;
        const float hl = l - low[0], hr = r - low[1];
        d[0].push(hl); d[1].push(hr);
        if (a < 0.0005f) return;
        if ((tick++ & 7) == 0)
            for (int i = 0; i < 3; i++) {
                static const float HZ[3] = { 0.37f, 0.59f, 0.88f }, MS[3] = { 8.5f, 13.0f, 18.5f };
                ph[i] += 8.0f * TAU * HZ[i] / sr; if (ph[i] > TAU) ph[i] -= TAU;
                const float m = (0.9f + 2.1f * a) * std::sin(ph[i]);
                t[i] = (MS[i] + m) * 0.001f * sr; t[i + 3] = (MS[i] + 1.1f - m) * 0.001f * sr;
            }
        float w[2] = {};
        for (int i = 0; i < 6; i++) { now[i] += (t[i] - now[i]) * 0.02f; w[i / 3] += d[(i / 3) ^ (i & 1)].read(now[i]); }
        const float wet = 0.85f * std::sin(std::pow(a, 0.7f) * PI / 2), dry = 1.0f - 0.45f * a;
        l = low[0] + hl * dry + w[0] * wet; r = low[1] + hr * dry + w[1] * wet;
    }
};
/* DROWN: what was just played comes back from below - backwards, at its pitch and an octave down, over and over, darker
   and darker, until hardly anything is left of the note itself. Only octaves: it is in tune with whatever is played */
struct Drown {
    Delay d[2]; Svf lp[2][2]; float sr = 48000, t = 0, len = 40000, wave = 0, back[2] = {}, wet[2] = {}; int tick = 0;
    void prepare(float rate) { sr = rate; len = 0.92f * sr; for (auto &x : d) x.init((int)(1.95f * sr)); clear(); }
    void clear() { for (auto &x : d) x.clear(); for (auto &x : lp) for (auto &y : x) y = Svf(); back[0] = back[1] = 0; }
    void run(float &l, float &r, float a)
    {
        d[0].push(l + 0.45f * a * back[1]); d[1].push(r + 0.45f * a * back[0]);     /* (always listening: the knob brings back what was) */
        if ((t += 1.0f) >= len) t -= len;
        if (a < 0.0005f) return;
        if ((tick++ & 31) == 0) {
            wave += 32.0f * TAU * 0.13f / sr; if (wave > TAU) wave -= TAU;
            const float hz = 5200.0f * std::pow(1150.0f / 5200.0f, a) * (1.0f + 0.3f * a * std::sin(wave));
            for (auto &x : lp) { x[0].set(hz, 0.54f, sr); x[1].set(hz, 1.31f, sr); }
        }
        const float w0 = std::sin(PI * t / len), t2 = t < len / 2 ? t + len / 2 : t - len / 2, w1 = std::sin(PI * t2 / len), at = 0.02f * sr;
        for (int e = 0; e < 2; e++) {
            const float deep = d[e].read(at + 1.5f * t) * w0 + d[e].read(at + 1.5f * t2) * w1, same = d[e ^ 1].read(at + 2.0f * t) * w0 + d[e ^ 1].read(at + 2.0f * t2) * w1;
            back[e] = lp[e][1].low(lp[e][0].low(0.75f * deep + 0.6f * same));
        }
        const float dry = std::cos(a * 1.3f), in = std::sin(a * PI / 2);
        l = l * dry + back[0] * in; r = r * dry + back[1] * in;
    }
};
/* REVERB: from a room to a cathedral at night; far up an octave above shimmers in it (once, not in a loop: it can't build up) */
struct Cathedral {
    Carpet hall; Delay d; float sr = 48000, t = 0, len = 4000;
    void prepare(float rate) { sr = rate; hall.size = 1.75f; hall.middle = 0.75f; hall.tone = 3000; hall.prepare(rate); len = 0.085f * sr; d.init((int)(0.1f * sr)); clear(); }
    void clear() { hall.clear(); d.clear(); }
    void run(float &l, float &r, float a)
    {
        const float m = 0.5f * (l + r); d.push(m);
        if ((t += 1.0f) >= len) t -= len;
        const float t2 = t < len / 2 ? t + len / 2 : t - len / 2;
        const float up = (d.read(len - t + 2) * std::sin(PI * t / len) + d.read(len - t2 + 2) * std::sin(PI * t2 / len)) * 0.4f * smooth01((a - 0.35f) / 0.65f);
        float x, y; const float feed = std::min(1.0f, a * 8.0f);
        hall.run((l + up) * feed, (r + up) * feed, 0.72f + 0.235f * std::sqrt(a), x, y);
        const float wet = 0.82f * std::sqrt(a) * (1.0f - 0.42f * a), dry = 1.0f - 0.6f * a;
        l = l * dry + x * wet; r = r * dry + y * wet;
    }
};

/* ------------------------------------------------------------------------------ the instrument --- */
struct Engine {
    Hot hot;
    float sr = 48000;
    Library *lib = nullptr;
    const TapeSet *set = nullptr; int loaded = -1;
    Voice v[SLOTS];
    Carpet carpet; Ensemble ens; Chorus chorus; Drown drown; Cathedral reverb;
    Svf topL[2], topR[2], hpL, hpR;
    Controls c, now;            /* where the panel stands / where the sound is: it glides there (no zipper) */
    float wowA = 0, wowB = 1.3f, tremA = 0, breathA = 0, breathB = 2, stop = 1, edgeAt = 0, glueEnv = 0, hand = 0, hand1 = 0, hand2 = 0, glueIn = 0, sideLow = 0, midLow = 0, lowness = 0, tail = 0, out = 0;
    float room = 0.5f, drive = 1, top = 5000, gain = 1, wow = 0, wowHz = 0.5f, trem = 0, tremHz = 5, wide = 0, thick = 40, high = 5000;
    int handFor = 0;
    uint64_t clock = 0;
    bool active = false, fresh = true;
    std::vector<float> tmpR;

    void prepare(float rate, Library &l)
    {
        sr = rate; lib = &l; load(true);
        for (auto &x : v) x.prepare(rate);
        carpet.prepare(rate); ens.prepare(rate); chorus.prepare(rate); drown.prepare(rate); reverb.prepare(rate); reset();
    }
    void reset()
    {
        for (auto &x : v) x.active = false;
        carpet.clear(); ens.clear(); chorus.clear(); drown.clear(); reverb.clear(); for (auto *f : { &topL[0], &topL[1], &topR[0], &topR[1], &hpL, &hpR }) *f = Svf();
        glueEnv = hand = hand1 = hand2 = glueIn = sideLow = midLow = 0; tail = 0; fresh = true; stop = 1; active = false; hot = Hot(); edgeAt = 0;
    }
    /* the chosen preset's tapes; until they are made (a moment) the ones before play on */
    void load(bool wait)
    {
        const int p = std::clamp(c.preset, 0, NPRESETS - 1);
        if (p == loaded || lib == nullptr) return;
        if (auto *s = wait ? lib->get(p) : lib->peek(p)) { set = s; loaded = p; }
    }
    int sounding() const { int k = 0; for (auto &x : v) k += x.active && !x.stolen ? 1 : 0; return k; }
    int holding() const { int k = 0; for (auto &x : v) k += x.active && x.held ? 1 : 0; return k; }

    void noteOn(int note, float vel = 0.787f)
    {
        if (set == nullptr) return;
        const Preset &P = PRESETS[loaded];
        const bool slowed = stop < 0.9f && c.bend > -0.92f;         /* the tape had stopped: it starts afresh */
        for (auto &x : v) if (x.active) { if (slowed) x.drag(stop); if (!x.stolen && (x.note == note || slowed)) x.steal(); }
        int live = 0; Voice *oldest = nullptr;                      /* one too many: a fading one gives way, then the oldest */
        for (auto &x : v)
            if (x.active && !x.stolen) {
                live++;
                if (!oldest || (oldest->held && !x.held) || (oldest->held == x.held && (x.held ? x.age < oldest->age : x.fade < oldest->fade))) oldest = &x;
            }
        if (live >= MAX_NOTES && oldest) oldest->steal();
        Voice *slot = nullptr;
        for (auto &x : v) if (!x.active) { slot = &x; break; }
        if (!slot) for (auto &x : v) if (x.stolen && (!slot || x.fade < slot->fade)) slot = &x;
        if (!slot) return;
        if (slowed) stop = 1;
        slot->start(note, P, *set, ++clock, c.wobble, vel);
        active = true;
    }
    void noteOff(int note) { for (auto &x : v) if (x.active && x.held && x.note == note) x.release(); }
    void allOff() { for (auto &x : v) x.release(); }

    void render(float *outL, float *outR, int count)
    {
        load(false);
        bool any = false;
        for (auto &x : v) any |= x.active;
        if (!any && tail <= 0.0f) {
            std::memset(outL, 0, sizeof(float) * (size_t)count); std::memset(outR, 0, sizeof(float) * (size_t)count);
            active = false; fresh = true;
            return;
        }
        active = true;
        for (int at = 0; at < count; at += CHUNK) chunk(outL + at, outR + at, std::min(CHUNK, count - at));
    }
    /* DEEP. Low down, the first partials of two neighbours are only 15 or 20 Hz apart: they do not sound as two notes, they
     * grind, and their weight adds up to a boom. And an even-tempered third beats there, slowly and sour. So, whatever is played:
     *   - a low note (below C3) that sits too close above another one is taken over by the same player an octave higher, with a
     *     shadow of the low one left: C2 E2 G2 becomes the C2 with an open chord above it, as an arranger would write it;
     *   - only the lowest note keeps its bass. Every other one starts where its partials are far enough (45 Hz) from those of
     *     the note below it; the ear puts the missing fundamental back, the note stays as low as it was - and it is made as
     *     loud as it was (Tape::lift);
     *   - the chord is tuned pure above its lowest note: it stands still and melts.
     * All of it comes from the distance between the notes, so it fades by itself: from the middle of the keyboard on,
     * nothing is changed. */
    void tidy(float amount, float speed, float dt)
    {
        Voice *n[SLOTS]; int m = 0; bool has[12] = {};
        for (auto &x : v) if (x.active && !x.stolen && (x.held || x.fade > 0.08f)) n[m++] = &x;
        std::sort(n, n + m, [](const Voice *a, const Voice *b) { return a->note < b->note; });
        for (int i = 0; i < m; i++) has[(n[i]->note - n[0]->note) % 12] = true;
        const float hz0 = m ? keyHz((float)n[0]->note) * speed : 0, low = m ? 1.0f - smooth01(std::log2(hz0 / 131.5f) / 0.9f) : 0;
        if (m) lowness += (amount * low - lowness) * (n[0]->t <= 0 && m == 1 ? 1.0f : coef(0.15f, 1.0f / dt));
        float is[SLOTS];            /* where each one really sounds */
        for (int i = 0; i < m; i++) {
            Voice &x = *n[i]; const float hz = keyHz((float)x.note) * speed, gap = i > 0 ? hz - keyHz((float)n[i - 1]->note) * speed : 999.0f;
            const float up = amount * (1.0f - smooth01((gap - 27.0f) / 9.0f)) * (1.0f - smooth01((hz - 127.0f) / 26.0f));
            x.high += (up - x.high) * (x.t <= 0 ? 1.0f : coef(0.05f, 1.0f / dt)); if (x.t <= 0) x.high0 = x.high;
            is[i] = up > 0.5f ? 2 * hz : hz;
        }
        for (int i = 0; i < m; i++) {
            Voice &x = *n[i]; const float hz = is[i]; float want = 0, next = 0;
            for (int j = 0; j < m; j++) if (is[j] < hz * 0.98f) next = std::max(next, is[j]);
            if (next > 0) { want = std::min(320.0f, 45.0f * hz / (hz - next)); want *= amount * smooth01((want / hz - 0.75f) / 0.5f); }
            /* a chord's pure intervals above its bass; where two are possible, the one the other notes agree with */
            static const float PURE[12] = { 0, 11.7f, 3.9f, 15.6f, -13.7f, -2.0f, -9.8f, 2.0f, 13.7f, -15.6f, -3.9f, -11.7f };
            const int d = (x.note - n[0]->note) % 12; float c = PURE[d];
            if (d == 10 && has[3]) c = 17.6f;
            if (d == 9 && has[2] && !has[5] && !has[4]) c = 5.9f;
            c *= amount * low;
            const float g = x.t <= 0 ? 1.0f : coef(0.06f, 1.0f / dt), g2 = x.t <= 0 ? 1.0f : coef(0.12f, 1.0f / dt);
            x.cut += (want - x.cut) * g; x.cents += (c - x.cents) * g2; x.under += ((i > 0 && hz < 330 ? 1.0f - amount : 1.0f) - x.under) * g;
            const float at = x.cut / std::max(0.05f, speed * keyHz((float)x.note) / x.tape->hz) / (is[i] > 1.5f * speed * keyHz((float)x.note) ? 2.0f : 1.0f); float up = 1;
            if (at > 12) { int q = 0; while (q < 3 && at > LIFT_HZ[q + 1]) q++; const float f = clampf((at - LIFT_HZ[q]) / (LIFT_HZ[q + 1] - LIFT_HZ[q]), 0, 1); up = x.tape->lift[q] + (x.tape->lift[q + 1] - x.tape->lift[q]) * f; if (at < LIFT_HZ[0]) up = 1 + (x.tape->lift[0] - 1) * at / LIFT_HZ[0]; }
            x.lift += (up - x.lift) * g; if (x.t <= 0) x.lift0 = x.lift;
        }
    }
    /* CLOSER is the hand on the fader, VOL what goes out: in the middle as it is, up to 9 dB more for a single note, 2 to 6 for a big chord. Half of that goes in before the
       soft hand (single notes come forward), half after it (chords do too), the guard behind; turned down it all comes after them */
    static float loomOf(const Controls &x) { return x.closer * x.closer * 2.0f * std::max(0.5f, x.vol); }
    static float pushOf(const Controls &x) { return 2.0f * std::max(0.5f, x.vol); }
    static float outOf(const Controls &x) { const float v = 2.0f * std::min(0.5f, x.vol); return v * v; }
    void chunk(float *outL, float *outR, int k)
    {
        const float rate = sr / (float)k, dt = 1.0f / rate;
        const Preset &P = PRESETS[loaded];
        const float g = fresh ? 1.0f : coef(0.02f, rate), g2 = fresh ? 1.0f : coef(0.15f, rate);
        auto glide = [](float &a, float b, float by) { a += (b - a) * by; };
        const float dst0 = fresh ? c.dst : now.dst, chorus0 = fresh ? c.chorus : now.chorus, drown0 = fresh ? c.drown : now.drown, reverb0 = fresh ? c.reverb : now.reverb, loom0 = loomOf(fresh ? c : now), gain0 = fresh ? c.gain : now.gain, out0 = outOf(fresh ? c : now), push0 = pushOf(fresh ? c : now);
        glide(now.sink, c.sink, g); glide(now.wobble, c.wobble, g); glide(now.bend, c.bend, g); glide(now.closer, c.closer, g); glide(now.gain, c.gain, g); glide(now.vol, c.vol, g); glide(now.deep, c.deep, g2);
        glide(now.reverb, c.reverb, g); glide(now.chorus, c.chorus, g); glide(now.dst, c.dst, g); glide(now.drown, c.drown, g);
        now.arrive = c.arrive; now.stay = c.stay;
        glide(room, P.room, g2); glide(drive, dbToGain(P.drive), g2); glide(top, P.top, g2); glide(gain, dbToGain(P.gain), g2);
        glide(wow, P.wow, g2); glide(wowHz, P.wowHz, g2); glide(trem, P.trem, g2); glide(tremHz, P.tremHz, g2); glide(wide, !P.tape.holds() ? 0.10f : 0.05f, g2);
        glide(thick, !P.tape.holds() ? 16.0f : 30.0f, g2);         /* (struck ones keep their punch) */
        fresh = false;
        auto turn = [dt](float &a, float hz) { a += TAU * hz * dt; if (a > TAU) a -= TAU; };
        turn(wowA, wowHz); turn(wowB, wowHz * 0.37f); turn(tremA, tremHz); turn(breathA, 0.11f); turn(breathB, 0.067f);
        /* the tape stops: the bend's far end - or, on a tape that is running out, when the last key is let go */
        const bool ending = P.stops && holding() == 0 && c.stay < STAY_LOOP, ends = c.bend < -0.92f || ending;
        stop += ((ends ? 0.03f : 1.0f) - stop) * coef(ends ? 0.55f : 0.10f, rate);
        Transport tr;
        const float waver = (0.65f * std::sin(wowA) + 0.35f * std::sin(wowB)) * (wow + 75.0f * now.wobble * std::sqrt(now.wobble));
        const float down = -3600.0f * now.sink + 200.0f * std::max(-0.92f, now.bend) + 1200.0f * std::log2(stop);
        tr.ratio = std::pow(2.0f, (waver + down) / 1200.0f);
        tr.dst0 = dst0; tr.dst1 = now.dst;
        tr.still = stop; tr.speed = std::pow(2.0f, down / 1200.0f);
        tr.breath = 0.6f * std::sin(breathA) + 0.4f * std::sin(breathB);
        tr.trem = dbToGain(-trem * (0.5f + 0.5f * std::sin(tremA + 0.7f * std::sin(tremA * 0.5f))));

        float L[CHUNK] = {}, R[CHUNK] = {};
        tidy(now.deep, tr.speed, dt);
        for (auto &x : v) x.render(L, R, k, now, tr, drive, ending);

        /* (the strips are worn already; this takes what driving them adds - never below a key that sounds) */
        float key = 0; for (auto &x : v) if (x.active && !x.stolen) key = std::max(key, 1.7f * keyHz((float)x.note));
        high += (std::max({ 1.25f * top, key, 3000.0f * std::min(1.0f, 3.0f * now.dst) }) * (1.0f - 0.72f * std::sqrt(now.dst) * smooth01(top / 3000.0f - 1.0f)) - high) * g;      /* (DST's edge is heard, its fizz is not) */
        edgeAt += (std::min(high * std::max(0.3f, std::sqrt(tr.speed)), 9000.0f) - edgeAt) * (edgeAt <= 0 ? 1.0f : coef(0.012f, rate)); const float edge = edgeAt;
        topL[0].set(edge, 0.54f, sr); topR[0].set(edge, 0.54f, sr); topL[1].set(edge, 1.31f, sr); topR[1].set(edge, 1.31f, sr);
        hpL.set(20, 0.7f, sr); hpR.set(20, 0.7f, sr);
        hot.set(gain0, now.gain, k, sr);
        float most = 0; const float loom1 = loomOf(now), out1 = outOf(now), push1 = pushOf(now);
        const float decay = 0.78f + 0.17f * room, wet = 0.42f * room, up = coef(0.02f, sr), press = coef(0.001f, sr), calm = coef(0.03f, sr), lowC = coef(1.0f / (TAU * 130.0f), sr), lift = coef(0.2f, sr), dn = coef(0.5f, sr);
        for (int i = 0; i < k; i++) {
            /* the machine: its top worn off */
            float l = topL[1].low(topL[0].low(L[i])), r = topR[1].low(topR[0].low(R[i]));
            /* DEEP: the bass stands in the middle, and it does not push the chord down when it comes */
            const float sd = 0.5f * (l - r), md = 0.5f * (l + r); sideLow += (sd - sideLow) * lowC; midLow += (md - midLow) * lowC;
            l -= lowness * sideLow; r += lowness * sideLow;
            const float hl = l - 0.85f * lowness * midLow, hr = r - 0.85f * lowness * midLow; float a = hl * hl + hr * hr;
            glueIn += (a - glueIn) * calm; a = glueIn;       /* (it must not follow a low note's single waves: that grinds) */
            glueEnv += (a - glueEnv) * (a > glueEnv ? up : dn);
            const float gl = gain / std::sqrt(std::sqrt(1.0f + glueEnv * thick));
            l *= gl; r *= gl;
            ens.run(l, r, wide);
            const float in = (float)(i + 1) / (float)k;
            chorus.run(l, r, chorus0 + (now.chorus - chorus0) * in);
            drown.run(l, r, drown0 + (now.drown - drown0) * in);
            float cl, cr; carpet.run(l, r, decay, cl, cr);
            l += cl * wet; r += cr * wet;
            reverb.run(l, r, reverb0 + (now.reverb - reverb0) * in);
            float x;
            hpL.run(l, x, l); hpR.run(r, x, r); most = std::max(most, std::max(std::abs(l), std::abs(r)));
            const float loom = loom0 + (loom1 - loom0) * in;
            l *= loom; r *= loom;
            if (!std::isfinite(l) || !std::isfinite(r)) { reset(); l = r = 0; }
            /* a big chord's strike leans on a soft hand (in within 2 ms, out in 0.2 s) before it reaches the guard */
            const float pk = std::max(std::abs(l), std::abs(r));
            if (pk >= hand) { hand = pk; handFor = (int)(0.045f * sr); } else if (handFor > 0) handFor--; else hand += (pk - hand) * lift;
            hand1 += (hand - hand1) * press; hand2 += (hand1 - hand2) * press;       /* (it waits longer than a low wave lasts, then lets go: it never follows the wave itself) */
            const float hq2 = hand2 * hand2 * 10.0f, hold = 1.0f / std::sqrt(std::sqrt(1.0f + hq2 * hq2));
            const float vo = out0 + (out1 - out0) * in; const float pu = push0 + (push1 - push0) * in, at = hand2 * hold * 2.8f * (1.0f + 1.3f * hot.a), a4 = at * at * at * at, p4 = pu * pu * pu * pu;
            const float ps = pu * std::sqrt(std::sqrt((1.0f + a4) / (1.0f + a4 * p4)));      /* (VOL far up leans on the hand too, not on the guard: loud, no crackle) */
            l *= hold; r *= hold; hot.run(l, r);
            outL[i] = vo * round(l * ps); outR[i] = vo * round(r * ps);
        }
        bool still = false; for (auto &x : v) still |= x.active;
        tail = still || most > 3e-5f ? 4.0f : tail - dt;       /* (the halls ring out; then nothing is computed) */
    }
    /* the guard: untouched up to -5 dBFS, then rounded off, never over -3 (a curve, no gain that jumps: no crackle) */
    static float round(float x) { float a = std::abs(x); return a <= 0.55f ? x : std::copysign(0.55f + 0.155f * std::tanh((a - 0.55f) / 0.155f), x); }
    void render(float *o, int count)            /* mono, for the tests */
    {
        if ((int)tmpR.size() < count) tmpR.assign((size_t)count, 0.0f);
        render(o, tmpR.data(), count);
        for (int i = 0; i < count; i++) o[i] = 0.5f * (o[i] + tmpR[(size_t)i]);
    }
};
} // namespace heul
