/* HEULSUSE's engine without a host. What a player hears, measured: every key as loud as its neighbours, in tune, the
 * same each time; big fast chords without a click; every preset another world (no two alike) and equally loud; the
 * instrument's rules. With an argument it also writes a little piece per preset (WAV). */
#include "../dsp/Heul.h"
#include <cstdio>
#include <string>
using namespace heul;
static const int SR = 48000;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void wav(const std::string &path, const std::vector<float> &x)       /* interleaved stereo */
{
    FILE *f = fopen(path.c_str(), "wb"); if (!f) return;
    uint32_t data = (uint32_t)x.size() * 2;
    auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); w32(36 + data); fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16(2); w32(SR); w32(SR * 4); w16(4); w16(16);
    fwrite("data", 1, 4, f); w32(data);
    for (float s : x) w16((uint16_t)(int16_t)std::lround(clampf(s, -1, 1) * 32767.0f));
    fclose(f);
}
static void run(Engine &e, float seconds, std::vector<float> &L, std::vector<float> &R)
{
    float l[96], r[96];
    for (int i = 0; i < (int)(seconds * SR / 96); i++) { e.render(l, r, 96); L.insert(L.end(), l, l + 96); R.insert(R.end(), r, r + 96); }
}
static float loud(const std::vector<float> &L, const std::vector<float> &R, size_t a = 0, size_t b = (size_t)-1)     /* dB, both ears, the bass weighed less */
{
    double s = 0; float zl = 0, zr = 0; const float c = 1 - std::exp(-TAU * 170 / SR); b = std::min(b, L.size());
    for (size_t i = a; i < b; i++) { zl += (L[i] - zl) * c; zr += (R[i] - zr) * c; s += (double)(L[i] - zl) * (L[i] - zl) + (double)(R[i] - zr) * (R[i] - zr); }
    return (float)(10 * std::log10(s / (double)std::max<size_t>(1, b - a) / 2 + 1e-14));
}
static float most(const std::vector<float> &x, size_t a = 0) { float p = 0; for (size_t i = a; i < x.size(); i++) { if (!std::isfinite(x[i])) return 1e9f; p = std::max(p, std::abs(x[i])); } return p; }

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 ? argv[1] : "";
    Library lib;
    std::vector<std::vector<float>> face;       /* what each preset looks like: third-octaves, its swell, its fading */
    float quiet = 99, noisy = -99;
    for (int pr = 0; pr < NPRESETS; pr++) {
        const Preset &P = PRESETS[pr];
        const bool held = P.tape.kind == SUSTAINED;
        const TapeSet *set = lib.get(pr);
        float jump = 0, before = 0, off = 0; int at = 0;
        for (int n = 24; n <= 108; n++) {
            Engine e; e.c.preset = pr; e.prepare(SR, lib); std::vector<float> L, R;
            e.noteOn(n); run(e, held ? P.attack * 1.4f + 1.9f : 0.6f, L, R);
            float l = loud(L, R, held ? (size_t)((P.attack * 1.4f + 0.1f) * SR) : 0);
            if (n > 36 && n <= 96 && std::abs(l - before) > jump) { jump = std::abs(l - before); at = n; }
            before = l;
            CHECK(l > -62, "%s: key %d is hardly heard (%.0f dB)", P.name, n, l);
            const Voice &v = e.v[0]; off = std::max(off, std::abs(1200 * std::log2(v.base * SR / TAPE_SR * v.tape->hz / keyHz((float)n))));
        }
        CHECK(jump < 3.6f, "%s: key %d stands out from its neighbour by %.1f dB", P.name, at, jump);
        CHECK(off < 0.5f, "%s: out of tune", P.name);
        if (held) for (int i = 0; i < NTAPES; i++) {   /* the loop closes */
            auto &t = set->tape[i].pcm; int step = 0; for (size_t j = 1; j < t.size(); j++) step = std::max(step, std::abs(t[j] - t[j - 1]));
            CHECK(std::abs(t[0] - t[t.size() - 1]) <= step, "%s: the loop of tape %d clicks", P.name, i);
        }
        {   /* the same key twice: the same sound */
            std::vector<float> L[2], R[2]; for (int i = 0; i < 2; i++) { Engine e; e.c.preset = pr; e.prepare(SR, lib); e.noteOn(60); run(e, 0.5f, L[i], R[i]); }
            CHECK(L[0] == L[1] && R[0] == R[1], "%s: a key sounds different each time", P.name);
        }
        float click = 0;
        {   /* chords of 6 and 8, fast, the pedal's worth of tails: nothing above 11 kHz belongs there, so it is a click */
            Engine e; e.c.preset = pr; e.prepare(SR, lib); std::vector<float> L, R; std::vector<int> h; const int V[8] = { 0, 7, 12, 15, 19, 22, 24, 31 };
            for (int c = 0; c < 20; c++) { for (int n : h) e.noteOff(n); h.clear(); for (int i = 0; i < (c % 3 ? 8 : 6); i++) h.push_back(40 + (c * 5) % 14 + V[i]); for (int n : h) e.noteOn(n); run(e, c % 2 ? 0.17f : 0.6f, L, R); }
            Svf f[3]; for (auto &q : f) q.set(11000, 0.7f, SR);
            for (float s : L) { float lo, x = s; for (auto &q : f) q.run(x, lo, x); click = std::max(click, std::abs(x)); }
            CHECK(click < 0.0018f, "%s: big chords click (%.1f dB)", P.name, 20 * std::log10(click));
            CHECK(most(L) < 0.7075f && most(R) < 0.7075f, "%s: over -3 dBFS", P.name);
        }
        {   /* its face, its loudness */
            Engine e; e.c.preset = pr; e.prepare(SR, lib); std::vector<float> L, R; const int ch[] = { 45, 52, 57, 60, 64 };
            for (int n : ch) e.noteOn(n);
            run(e, 4.0f, L, R); std::vector<float> f;
            float l = loud(L, R, 0, (size_t)(3 * SR)); quiet = std::min(quiet, l); noisy = std::max(noisy, l);
            for (float hz = 63; hz < 7000; hz *= 1.26f) { Svf a; a.set(hz, 4, SR); double s = 1e-12; for (float x : L) { float lo, hi; a.run(x, lo, hi); s += (double)(x - lo - hi) * (x - lo - hi); } f.push_back((float)std::max(-60.0, 10 * std::log10(s))); }
            float top = *std::max_element(f.begin(), f.end()); for (auto &x : f) x = std::max(-45.0f, x - top);
            float q[4]; for (int i = 0; i < 4; i++) { const float t[5] = { 0, 0.12f, 0.6f, 1.6f, 4 }; q[i] = loud(L, R, (size_t)(t[i] * SR), (size_t)(t[i + 1] * SR)); }
            for (int i = 0; i < 4; i++) f.push_back(2.0f * std::max(-30.0f, q[i] - std::max({ q[0], q[1], q[2], q[3] })));
            face.push_back(f);
            printf("%-18s key to key %3.1f dB  clicks %6.1f dB  loudness %5.1f dB\n", P.name, jump, 20 * std::log10(click + 1e-9f), l);
        }
        if (!dir.empty()) {
            Engine e; e.c.preset = pr; e.prepare(SR, lib); std::vector<float> L, R;
            std::vector<std::vector<int>> prog { { 45, 52, 60, 64, 71 }, { 41, 53, 57, 60, 64, 69 }, { 48, 55, 59, 64, 67, 74 }, { 40, 52, 55, 59, 66, 67 } };
            if (std::string(P.family) == "Bass") prog = { { 33, 45, 60 }, { 29, 41, 57 }, { 36, 48, 59 }, { 28, 40, 55 } };
            for (auto &c : prog) {
                if (held) { for (int n : c) e.noteOn(n); run(e, P.attack > 0.9f ? 3.0f : 2.6f, L, R); }
                else for (int i = 0; i < 12; i++) { e.noteOn(c[(size_t)i % c.size()] + (i >= (int)c.size() ? 12 : 0)); run(e, i < 2 ? 0.30f : 0.21f, L, R); }
                for (int n : c) { e.noteOff(n); e.noteOff(n + 12); }
                if (P.attack > 0.9f) run(e, 0.5f, L, R);
            }
            run(e, 3.2f, L, R);
            std::vector<float> o; for (size_t i = 0; i < L.size(); i++) { o.push_back(L[i]); o.push_back(R[i]); }
            char nm[8]; snprintf(nm, sizeof nm, "%02d ", pr + 1); wav(dir + "/" + nm + P.name + ".wav", o);
        }
    }
    CHECK(noisy - quiet < 5, "the presets differ in loudness by %.1f dB", noisy - quiet);
    float least = 1e9f; int a = 0, b = 0;
    for (int i = 0; i < NPRESETS; i++) for (int j = 0; j < i; j++) {
        float d = 0; for (size_t k = 0; k < face[0].size(); k++) d += (face[(size_t)i][k] - face[(size_t)j][k]) * (face[(size_t)i][k] - face[(size_t)j][k]);
        d = std::sqrt(d / (float)face[0].size()); if (d < 2.5f) printf("  near: %s / %s %.1f dB\n", PRESETS[i].name, PRESETS[j].name, d); if (d < least) { least = d; a = i; b = j; }
    }
    printf("the two most alike: %s / %s, %.1f dB apart\n", PRESETS[a].name, PRESETS[b].name, least);
    CHECK(least > 1.8f, "two presets sound alike");
    {   /* a full hand and more: the thirteenth note takes the oldest's place */
        Engine e; e.prepare(SR, lib); std::vector<float> L, R; for (int n = 0; n < 13; n++) { e.noteOn(50 + n); run(e, 0.01f, L, R); }
        CHECK(e.sounding() == MAX_NOTES, "%d notes sound", e.sounding());
        for (auto &x : e.v) CHECK(!(x.active && !x.stolen && x.note == 50), "the oldest note was not the one to go");
    }
    for (int pr : { 1, 8 }) {   /* LINGER: long, and all the way (it stays); at zero a note ends and nothing is computed */
        std::vector<float> L, R;
        Engine e; e.c.preset = pr; e.c.linger = 0.95f; e.prepare(SR, lib); e.noteOn(60); run(e, 0.6f, L, R); e.noteOff(60); L.clear(); run(e, 1.5f, L, R); CHECK(most(L, SR) > 0.004f, "%s: LINGER long is short", PRESETS[pr].name);
        Engine s; s.c.preset = pr; s.c.linger = 1; s.prepare(SR, lib); s.noteOn(60); run(s, 0.6f, L, R); s.noteOff(60); run(s, 20, L, R); L.clear(); run(s, 9, L, R); CHECK(most(L) > 0.02f, "%s: LINGER all the way: the note went", PRESETS[pr].name);
        Engine q; q.c.preset = pr; q.c.linger = 0; q.prepare(SR, lib); q.noteOn(60); run(q, 0.6f, L, R); q.noteOff(60); run(q, 25, L, R); CHECK(!q.active, "%s: still busy long after the note", PRESETS[pr].name);
    }
    {   /* WAITING really takes its time; another preset while notes sound: its tapes come, nothing breaks */
        std::vector<float> L, R; Engine e; e.c.waiting = 1; e.prepare(SR, lib); e.noteOn(60); run(e, 9, L, R);
        std::vector<float> A(L.begin(), L.begin() + SR); CHECK(most(A) < 0.3f * most(L, 8 * SR), "WAITING: too quick");
        Library fresh; Engine x; x.prepare(SR, fresh); x.noteOn(60); run(x, 0.3f, L, R); x.c.preset = 4;
        for (int i = 0; i < 400 && x.loaded != 4; i++) { L.clear(); R.clear(); run(x, 0.02f, L, R); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
        CHECK(x.loaded == 4 && most(L) > 0.005f, "changing the preset while playing");
    }
    for (int pr = 0; pr < NPRESETS; pr++) for (int m = 0; m < 4; m++) {      /* the extremes: finite, under -3 dBFS */
        Engine e; e.c.preset = pr; e.prepare(m & 1 ? 44100.0f : 96000.0f, lib); e.c.stress = e.c.focus = e.c.looming = 1;
        e.c.darkness = e.c.context = (float)(m & 1); e.c.clouding = e.c.weight = 0.5f * (float)(m >> 1); e.c.bend = m & 1 ? -1.0f : 1.0f;
        std::vector<float> L, R; for (int n : { 0, 36, 48, 55, 60, 64, 67, 72, 127 }) e.noteOn(n); run(e, 1.5f, L, R);
        CHECK(most(L) <= 0.7075f && most(R) <= 0.7075f, "%s at the extremes (%d)", PRESETS[pr].name, m);
    }
    printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
