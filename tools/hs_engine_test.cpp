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

/* one knob at a time: does it do what its name says, all the way along? */
static float pitch(const std::vector<float> &x, size_t at, float hz)        /* cents against hz (autocorrelation) */
{
    const int n = 2400; auto ac = [&](int lag) { double s = 0; for (int i = 0; i < n; i++) s += (double)x[at + (size_t)i] * x[at + (size_t)(i + lag)]; return s; };
    int best = 0; double top = -1e9; const int lo = (int)(SR / hz * 0.75f), hi = (int)(SR / hz * 1.35f);
    for (int l = lo; l <= hi; l++) if (double a = ac(l); a > top) { top = a; best = l; }
    double a = ac(best - 1), b = ac(best + 1), q = 0.5 * (a - b) / (a - 2 * top + b);
    return 1200.0f * std::log2((float)SR / ((float)best + (float)q) / hz);
}
static std::vector<float> level(const std::vector<float> &L, const std::vector<float> &R)  /* dB every 10 ms (over 40) */
{
    std::vector<float> o; for (size_t i = 0; i + 1920 < L.size(); i += 480) { double s = 1e-14; for (size_t j = i; j < i + 1920; j++) s += L[j] * L[j] + R[j] * R[j]; o.push_back((float)(10 * std::log10(s / 3840))); } return o;
}
static std::vector<float> bands(const std::vector<float> &L)
{
    std::vector<float> f; for (float hz = 63; hz < 11000; hz *= 1.26f) { Svf a; a.set(hz, 4, SR); double s = 1e-12; for (float x : L) { float lo, hi; a.run(x, lo, hi); s += (double)(x - lo - hi) * (x - lo - hi); } f.push_back((float)(10 * std::log10(s / (double)L.size()))); } return f;
}
static float hiss(const std::vector<float> &L) { Svf a, b; a.set(11000, 0.7f, SR); b.set(11000, 0.7f, SR); Svf c = b; float m = 0; int n = 0; for (float x : L) { float l; a.run(x, l, x); b.run(x, l, x); c.run(x, l, x); if (n++ > 500) m = std::max(m, std::abs(x)); } return m; }
/* crackle: moments when the sound above 3 kHz jumps 14 dB over what is around it (each a millisecond; not a chord's start) */
static int crackles(const std::vector<float> &L, const std::vector<int> &starts)
{
    Svf f[3]; for (auto &q : f) q.set(3000, 0.7f, SR);
    std::vector<float> e; double s = 0; int n = 0; for (float x : L) { float l; for (auto &q : f) q.run(x, l, x); s += x * x; if (++n == 48) { e.push_back((float)std::sqrt(s / 48) + 1e-7f); s = 0; n = 0; } }
    int count = 0, last = -99;
    for (int i = 20; i + 20 < (int)e.size(); i++) {
        bool near = false; for (int a : starts) near |= i * 48 > a - 480 && i * 48 < a + 4000;
        if (near || e[(size_t)i] < 1.5e-4f) continue;
        std::vector<float> w(e.begin() + i - 15, e.begin() + i + 16); std::nth_element(w.begin(), w.begin() + 15, w.end());
        if (e[(size_t)i] > 5.0f * w[15] && i - last > 20) { count++; last = i; }
    }
    return count;
}
static void knobs(Library &lib)
{
    const float V[6] = { 0, 0.1f, 0.25f, 0.5f, 0.75f, 1 };
    auto row = [](const char *n, const char *p, const float *v) { printf("%-7s %-18s %8.2f %8.2f %8.2f %8.2f %8.2f %8.2f\n", n, p, v[0], v[1], v[2], v[3], v[4], v[5]); };
    for (int pr = 0; pr < NPRESETS; pr++) {
        const char *N = PRESETS[pr].name; const bool held = PRESETS[pr].tape.holds(); float o[6];
        std::vector<float> L, R; auto fresh = [&](Engine &e) { e.c.preset = pr; e.prepare(SR, lib); L.clear(); R.clear(); };
        if (pr == 1 || pr == 6) {
            for (int i = 0; i < 6; i++) { Engine e; e.c.sink = V[i]; fresh(e); e.noteOn(81); run(e, 1.6f, L, R); double s = 0; for (int k = 0; k < 10; k++) s += pitch(L, (size_t)(12000 + 5000 * k), 880 * std::pow(2.0f, -3 * V[i])); o[i] = (float)s / 10 / 1200 - 3 * V[i]; CHECK(std::abs(o[i] + 3 * V[i]) < 0.03f, "SINK"); }
            row("SINK oct", N, o);
            for (int i = 0; i < 6; i++) { Engine e; e.c.wobble = V[i]; fresh(e); e.noteOn(69); run(e, 5, L, R); double s = 0, q = 0; for (int k = 0; k < 60; k++) { double c = pitch(L, (size_t)(36000 + 3000 * k), 440); s += c; q += c * c; } o[i] = (float)std::sqrt(q / 60 - s * s / 3600); if (i) CHECK(o[i] > o[i - 1], "WOBBLE does nothing at %.2f", V[i]); }
            row("WOBBLE c", N, o);
        }
        for (int i = 0; i < 6; i++) {
            Engine e; e.c.arrive = V[i]; fresh(e); e.noteOn(57); run(e, 9, L, R); auto l = level(L, R); float top = *std::max_element(l.begin(), l.end()); int k = 0; while (l[(size_t)k] < top - 6) k++;
            o[i] = 0.01f * (float)k; CHECK(top > -52, "%s: ARRIVE %.2f: nothing left (%.0f dB)", N, V[i], top); if (i) CHECK(i == 1 ? o[i] >= o[i - 1] - 0.02f : o[i] > o[i - 1], "%s: ARRIVE does nothing at %.2f", N, V[i]);
        }
        row("ARRIVE s", N, o);
        for (int i = 0; i < 6; i++) {
            Engine e; const float v[6] = { 0, 0.15f, 0.3f, 0.5f, 0.7f, 0.9f }; e.c.stay = v[i]; fresh(e); e.noteOn(57); run(e, held ? 2.5f : 0.4f, L, R); float was = level(L, R).back(); e.noteOff(57); L.clear(); R.clear(); run(e, 14, L, R); auto l = level(L, R); int k = 0; while (k < (int)l.size() - 1 && l[(size_t)k] > was - 20) k++;
            o[i] = 0.01f * (float)k; if (i && held) CHECK(o[i] > o[i - 1] - (v[i] < 0.31f ? (PRESETS[pr].room > 0.55f ? 0.30f : 0.10f) : 0.0f), "%s: STAY does nothing at %.2f", N, v[i]);
        }
        row("STAY s", N, o);
        /* the four effects: how far from the dry sound (dB, over all bands), how much louder, how much fizz; moved fast: no crackle */
        std::vector<float> dry; float dl = 0, dh = 0;
        const char *FX[4] = { "REVERB", "CHORUS", "DST", "DROWN" };
        for (int f = 0; f < 4; f++) {
            float ld[6], hi[6];
            for (int i = 0; i < 6; i++) {
                Engine e; (f == 0 ? e.c.reverb : f == 1 ? e.c.chorus : f == 2 ? e.c.dst : e.c.drown) = V[i]; fresh(e);
                for (int n : { 45, 57, 60, 64, 71 }) e.noteOn(n);
                run(e, 3, L, R);
                for (int n : { 45, 57, 60, 64, 71 }) e.noteOff(n);
                run(e, 2, L, R);
                auto b = bands(L); float l = loud(L, R), h = 0; { double s = 1e-14; for (size_t k = 0; k < b.size(); k++) if (63 * std::pow(1.26f, (float)k) > 3500) s += std::pow(10.0, b[k] / 10); h = (float)(10 * std::log10(s)); }
                if (i == 0) { dry = b; dl = l; dh = h; }
                double s = 0; for (size_t k = 0; k < b.size(); k++) { double q = std::max(-75.0f, b[k]) - std::max(-75.0f, dry[k]); s += q * q; }
                o[i] = (float)std::sqrt(s / (double)b.size()); ld[i] = l - dl; hi[i] = h;
                CHECK(most(L) < 0.7075f, "%s %s: too loud", N, FX[f]); CHECK(std::abs(ld[i]) < (held ? 5.5f : 8.0f), "%s: %s changes the level by %.1f dB", N, FX[f], ld[i]);
                CHECK(h < -38 || h < dh + 3, "%s: %s hurts in the ears (%.0f dB above 3.5 kHz)", N, FX[f], h);
            }
            row(FX[f], N, o); row("  level", N, ld); row("  >3.5k", N, hi);
            Engine e; fresh(e); for (int n : { 45, 57, 60, 64, 71 }) e.noteOn(n); run(e, 1, L, R); L.clear(); R.clear(); auto &c = f == 0 ? e.c.reverb : f == 1 ? e.c.chorus : f == 2 ? e.c.dst : e.c.drown;
            for (int k = 0; k < 16; k++) { c = k & 1 ? 0.0f : 1.0f; run(e, 0.12f, L, R); }
            CHECK(hiss(L) < 0.003f, "%s: %s crackles when it is moved (%.0f dB)", N, FX[f], 20 * std::log10(hiss(L)));
        }
    }
}

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 ? argv[1] : "";
    Library lib;
    std::vector<std::vector<float>> face;       /* what each preset looks like: third-octaves, its swell, its fading */
    float quiet = 99, noisy = -99;
    for (int pr = 0; pr < NPRESETS; pr++) {
        const Preset &P = PRESETS[pr];
        const bool held = P.tape.holds();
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
        if (held) for (int i = 0; i < NTAPES; i++) {   /* the loop closes, on both tracks: no step bigger than the wave's own */
            auto &t = set->tape[i]; const int n = t.frames, a = t.start; float ratio = 0;
            for (int ch = 0; ch < 2; ch++) {
                auto bend = [&](int x, int y, int z) { return std::abs(t.pcm[(size_t)(2 * x + ch)] - 2 * t.pcm[(size_t)(2 * y + ch)] + t.pcm[(size_t)(2 * z + ch)]); };
                int step = 1; for (int j = a + 2; j < n; j++) step = std::max(step, bend(j - 2, j - 1, j));
                ratio = std::max(ratio, (float)std::max(bend(n - 2, n - 1, a), bend(n - 1, a, a + 1)) / (float)step);
            }
            CHECK(ratio <= 1.05f, "%s: the loop of tape %d clicks (%.2f)", P.name, i, ratio);
        }
        {   /* a harder touch is louder and brighter, all the way */
            float was = -99, bright = 0;
            for (float vel : { 0.15f, 0.45f, 0.8f, 1.0f }) {
                Engine e; e.c.preset = pr; e.prepare(SR, lib); std::vector<float> L, R; e.noteOn(55, vel); run(e, held ? 2.0f : 0.6f, L, R);
                const float l = loud(L, R); Svf f; f.set(1200, 0.7f, SR); double a = 1e-12, b = 1e-12; for (float x : L) { float lo, hi; f.run(x, lo, hi); a += lo * lo; b += hi * hi; }
                CHECK(l > was + (vel > 0.9f ? 0.5f : 1.0f), "%s: velocity %.2f is no louder (%.1f after %.1f)", P.name, vel, l, was); was = l;
                if (vel == 0.15f) bright = (float)(b / a); if (vel == 0.8f) CHECK(b / a >= bright, "%s: velocity does not open the sound", P.name);
            }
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
    CHECK(noisy - quiet < 8.5f, "the presets differ in loudness by %.1f dB", noisy - quiet);
    float least = 1e9f; int a = 0, b = 0;
    for (int i = 0; i < NPRESETS; i++) for (int j = 0; j < i; j++) {
        float d = 0; for (size_t k = 0; k < face[0].size(); k++) d += (face[(size_t)i][k] - face[(size_t)j][k]) * (face[(size_t)i][k] - face[(size_t)j][k]);
        d = std::sqrt(d / (float)face[0].size()); if (d < 2.5f) printf("  near: %s / %s %.1f dB\n", PRESETS[i].name, PRESETS[j].name, d); if (d < least) { least = d; a = i; b = j; }
    }
    printf("the two most alike: %s / %s, %.1f dB apart\n", PRESETS[a].name, PRESETS[b].name, least);
    CHECK(least > 1.8f, "two presets sound alike");
    {   /* chords from C2 up, as they are really played (a DAW's odd block sizes too): no crackle, dry and through each effect */
        const std::vector<std::vector<int>> CH { { 36, 40, 43, 47, 52 }, { 33, 40, 43, 48, 52 }, { 38, 41, 45, 48, 53 }, { 31, 38, 43, 47, 50 }, { 48, 52, 55, 59, 62 }, { 45, 52, 57, 60, 64 } };
        for (int pr = 0; pr < NPRESETS; pr++) for (int m = 0; m < 8; m++) {
            Engine e; e.c.preset = pr; e.c.deep = m == 1 || m > 2 ? 1.0f : 0.0f; if (m == 3) e.c.reverb = 0.6f; if (m == 4) e.c.chorus = 0.8f; if (m == 5) e.c.drown = 0.6f; if (m > 5) { e.c.gain = m == 6 ? 0.5f : 1.0f; e.c.vol = 1.0f - 0.5f * (m == 6); e.c.closer = m == 6 ? 0.8f : 1.0f; } e.prepare(SR, lib);
            std::vector<float> L, R; std::vector<int> at; uint32_t s = 7; float l[256], r[256];
            for (auto &c : CH) { at.push_back((int)L.size()); for (int n : c) e.noteOn(n); for (int i = 0; i < 96000;) { s = s * 1664525u + 1013904223u; const int k = std::min(96000 - i, m == 2 ? 1 + (int)(s >> 24) % 250 : 96); e.render(l, r, k); L.insert(L.end(), l, l + k); i += k; } for (int n : c) e.noteOff(n); }
            const int c = crackles(L, at); CHECK(c <= (m == 5 ? 4 : 1), "%s: crackles %d times in low chords (way %d)", PRESETS[pr].name, c, m);
        }
    }
    knobs(lib);
    for (int pr = 0; pr < NPRESETS; pr++) {     /* GAIN: plainly heard (warmer down low, another colour, not only louder), never shrill; VOL: the level, never over the guard; both without a click when moved */
        auto play = [&](float gain, float vol, bool move, std::vector<float> &L, std::vector<float> &R) {
            Engine e; e.c.preset = pr; e.c.gain = gain; e.c.vol = vol; e.c.deep = 1; e.prepare(SR, lib); L.clear(); R.clear(); float l[256], r[256];
            for (int n : { 36, 43, 48, 51, 55 }) e.noteOn(n);
            for (int i = 0; i < 1500; i++) { if (move && i > 300) { e.c.gain = (i / 25) & 1 ? 1.0f : 0.0f; e.c.vol = (i / 40) & 1 ? 0.2f : 0.6f; } e.render(l, r, 96); L.insert(L.end(), l, l + 96); R.insert(R.end(), r, r + 96); }
        };
        auto share = [](const std::vector<float> &x) { double a = 0, b = 1e-12, z = 0; const double c = 1 - std::exp(-6.2832 * 4000 / SR); for (float v : x) { z += (v - z) * c; a += (v - z) * (v - z); b += v * v; } return 10 * std::log10(a / b + 1e-12); };
        auto db = [](const std::vector<float> &x) { double a = 1e-12; for (float v : x) a += v * v; return 10 * std::log10(a / (double)x.size()); };
        std::vector<float> L0, R0, L, R; play(0, 0.5f, false, L0, R0);
        for (float g : { 0.5f, 1.0f }) {
            play(g, 0.5f, false, L, R); double d = 0, e = 0; for (size_t i = 0; i < L.size(); i++) { d += (L[i] - L0[i]) * (L[i] - L0[i]); e += L0[i] * L0[i]; }
            const double by = db(L) - db(L0), up = share(L) - share(L0);
            if (g > 0.9f) printf("  gain %-20s %+.1f dB, highs %+.1f dB, changes %.0f %%\n", PRESETS[pr].name, by, up, 100 * std::sqrt(d / e));
            CHECK(by > -0.5 && by < 8, "%s: GAIN %.1f changes the level by %.1f dB", PRESETS[pr].name, g, by); CHECK(share(L) < -12, "%s: GAIN %.1f is shrill (%.1f dB)", PRESETS[pr].name, g, share(L));
            {   double ab = 0, aa = 0, bb = 0, w0 = 0, w1 = 0, z0 = 0, z1 = 0; const double c = 1 - std::exp(-6.2832 * 130 / SR);
                for (size_t i = 0; i < L.size(); i++) { ab += L[i] * L0[i]; aa += L[i] * L[i]; bb += L0[i] * L0[i]; z0 += (L0[i] - z0) * c; z1 += (L[i] - z1) * c; w0 += z0 * z0; w1 += z1 * z1; }
                const double colour = std::sqrt(std::max(0.0, 1 - ab * ab / (aa * bb))), warm = 10 * std::log10(w1 / w0);
                printf("  gain %.1f: %+.1f dB below 130 Hz, colour %.0f %%\n", g, warm, 100 * colour);
                CHECK(warm > (g > 0.9f ? 1.8 : 0.6) && colour > (g > 0.9f ? 0.22 : 0.12), "%s: GAIN %.1f is hardly heard (%.1f dB, %.0f %%)", PRESETS[pr].name, g, warm, 100 * colour); }
        }
        play(1, 1, false, L, R); float most = 0; for (size_t i = 0; i < L.size(); i++) most = std::max(most, std::max(std::abs(L[i]), std::abs(R[i])));
        CHECK(most < 0.7080f, "%s: VOL gets past the guard (%.2f)", PRESETS[pr].name, most);
        play(0, 1, false, L, R); printf("  vol full: %+.1f dB\n", db(L) - db(L0)); CHECK(db(L) > db(L0) + 1.5, "%s: VOL gives too little", PRESETS[pr].name);
        play(0, 0, false, L, R); CHECK(db(L) < -100, "VOL at zero is not silent");
        play(0, 0.35f, false, L, R); CHECK(db(L) < db(L0) - 3, "%s: VOL turns nothing down", PRESETS[pr].name);
        play(0, 0.5f, true, L, R); CHECK(hiss(L) < 0.004f, "%s: GAIN / VOL click when moved (%.0f dB)", PRESETS[pr].name, 20 * std::log10(hiss(L)));
    }
    for (int pr = 0; pr < NPRESETS; pr++) if (PRESETS[pr].tape.holds()) for (int gap : { 0, 30, 100, 250 }) {      /* four chords to the bar, with and without air between them: no click when the next one comes */
        Engine e; e.c.preset = pr; e.c.deep = 1; e.prepare(SR, lib); float l[64], r[64], p1 = 0, p2 = 0; std::vector<float> d;
        const int CH[4][5] = { { 36, 43, 51, 55, 60 }, { 32, 44, 51, 56, 60 }, { 39, 46, 51, 55, 58 }, { 34, 41, 50, 53, 58 } };
        for (int ms = 0; ms < 6000; ms++) {
            const int beat = ms / 500, in = ms % 500;
            if (in == (500 - gap) % 500) for (int n : CH[(gap ? beat : beat + 3) % 4]) e.noteOff(n);
            if (in == 0) for (int n : CH[beat % 4]) e.noteOn(n);
            e.render(l, r, 48); float most = 0; for (int i = 0; i < 48; i++) { most = std::max(most, std::abs(l[i] - 2 * p1 + p2)); p2 = p1; p1 = l[i]; } d.push_back(most);
        }
        double worst = 0; for (size_t i = 60; i + 60 < d.size(); i++) { std::vector<float> m; for (int j = -30; j <= 30; j++) if (std::abs(j) > 3) m.push_back(d[(size_t)((int)i + j)]); std::nth_element(m.begin(), m.begin() + (long)(m.size() * 8 / 10), m.end()); worst = std::max(worst, (double)d[i] / (m[m.size() * 8 / 10] + 2e-4)); }
        CHECK(worst < 4.5, "%s: a click between two chords (%d ms apart): x%.1f", PRESETS[pr].name, gap, worst);
    }
    {   /* DEEP: low chords grind less (the beating of 9 to 70 Hz in every band), big fast ones do not click, a chord at C4 is untouched */
        auto grind = [](const std::vector<float> &L) {
            double R = 0, E = 1e-12;
            for (float hz = 50; hz < 900; hz *= 1.25f) {
                Svf a, b, lo, dc; a.set(hz, 2.8f, SR); b.set(hz, 2.8f, SR); lo.set(70, 0.7f, SR); dc.set(9, 0.7f, SR); const float w = hz * hz / (hz * hz + 120 * 120);
                for (size_t i = 0; i < L.size(); i++) { float l, h; a.run(L[i], l, h); float x = L[i] - l - h; b.run(x, l, h); x = std::abs(x - l - h); lo.run(x, l, h); float m, q; dc.run(l, m, q); if (i > SR / 2) { R += w * q * q; E += w * l * l; } }
            }
            return (float)(100 * std::sqrt(R / E));
        };
        const std::vector<std::vector<int>> CH { { 36, 40, 43, 47 }, { 36, 39, 43, 46 }, { 33, 40, 45, 48, 52 }, { 38, 41, 45, 48, 52 }, { 60, 64, 67, 71 } };
        double off = 0, on = 0;
        for (int pr = 0; pr < NPRESETS; pr++) {
            for (size_t c = 0; c < CH.size(); c++) {
                std::vector<float> L[2], R[2]; for (int d = 0; d < 2; d++) { Engine e; e.c.preset = pr; e.c.deep = (float)d; e.prepare(SR, lib); for (int n : CH[c]) e.noteOn(n); run(e, 2.5f, L[d], R[d]); }
                if (c < 4) { off += grind(L[0]); on += grind(L[1]); const float a = loud(L[0], R[0]), b = loud(L[1], R[1]); CHECK(std::abs(a - b) < 3.0f, "%s: DEEP changes a low chord's level by %.1f dB", PRESETS[pr].name, b - a); }
                else { double s = 0, q = 0; for (size_t i = 0; i < L[0].size(); i++) { s += (L[0][i] - L[1][i]) * (L[0][i] - L[1][i]); q += L[0][i] * L[0][i]; } CHECK(s < 0.002 * q, "%s: DEEP touches a chord at C4 (%.4f)", PRESETS[pr].name, s / q); }
            }
            Engine e; e.c.preset = pr; e.c.deep = 1; e.prepare(SR, lib); std::vector<float> L, R; std::vector<int> h; const int V[8] = { 0, 4, 7, 11, 12, 16, 19, 23 };
            for (int c = 0; c < 20; c++) { for (int n : h) e.noteOff(n); h.clear(); for (int i = 0; i < (c % 3 ? 8 : 5); i++) h.push_back(28 + (c * 5) % 14 + V[i]); for (int n : h) { e.noteOn(n); if (c & 1) run(e, 0.006f, L, R); } if (c == 9) e.c.deep = 0; if (c == 13) e.c.deep = 1; run(e, c % 2 ? 0.17f : 0.6f, L, R); }
            CHECK(hiss(L) < 0.0018f, "%s: DEEP clicks (%.0f dB)", PRESETS[pr].name, 20 * std::log10(hiss(L))); CHECK(most(L) < 0.7075f && most(R) < 0.7075f, "%s: DEEP: too loud", PRESETS[pr].name);
        }
        printf("low chords' beating: %.0f without DEEP, %.0f with it\n", off / NPRESETS / 4, on / NPRESETS / 4);
        CHECK(on < 0.87 * off, "DEEP does not clear the low chords");
    }
    {   /* all effects at their ends: the tail ends, and nothing is computed */
        Engine e; e.c.reverb = e.c.drown = e.c.chorus = e.c.dst = 1; e.prepare(SR, lib); std::vector<float> L, R; for (int n : { 45, 52, 57, 60, 64, 67, 71, 76 }) e.noteOn(n); run(e, 6, L, R); for (int n = 40; n < 80; n++) e.noteOff(n); run(e, 75, L, R);
        CHECK(!e.active, "the effects never fall silent"); CHECK(most(L) < 0.7075f, "all effects: too loud");
    }
    {   /* a full hand and more: the thirteenth note takes the oldest's place */
        Engine e; e.prepare(SR, lib); std::vector<float> L, R; for (int n = 0; n < 13; n++) { e.noteOn(50 + n); run(e, 0.01f, L, R); }
        CHECK(e.sounding() == MAX_NOTES, "%d notes sound", e.sounding());
        for (auto &x : e.v) CHECK(!(x.active && !x.stolen && x.note == 50), "the oldest note was not the one to go");
    }
    for (int pr : { 1, 8 }) {   /* STAY: long, and all the way (it stays); at zero a note ends and nothing is computed */
        std::vector<float> L, R;
        Engine e; e.c.preset = pr; e.c.stay = 0.95f; e.prepare(SR, lib); e.noteOn(60); run(e, 0.6f, L, R); e.noteOff(60); L.clear(); run(e, 1.5f, L, R); CHECK(most(L, SR) > 0.004f, "%s: STAY long is short", PRESETS[pr].name);
        Engine s; s.c.preset = pr; s.c.stay = 1; s.prepare(SR, lib); s.noteOn(60); run(s, 0.6f, L, R); s.noteOff(60); run(s, 20, L, R); L.clear(); run(s, 9, L, R); CHECK(most(L) > 0.02f, "%s: STAY all the way: the note went", PRESETS[pr].name);
        Engine q; q.c.preset = pr; q.c.stay = 0; q.prepare(SR, lib); q.noteOn(60); run(q, 0.6f, L, R); q.noteOff(60); run(q, 25, L, R); CHECK(!q.active, "%s: still busy long after the note", PRESETS[pr].name);
    }
    {   /* ARRIVE really takes its time; another preset while notes sound: its tapes come, nothing breaks */
        std::vector<float> L, R; Engine e; e.c.arrive = 1; e.prepare(SR, lib); e.noteOn(60); run(e, 9, L, R);
        std::vector<float> A(L.begin(), L.begin() + SR); CHECK(most(A) < 0.3f * most(L, 8 * SR), "ARRIVE: too quick");
        Library fresh; Engine x; x.prepare(SR, fresh); x.noteOn(60); run(x, 0.3f, L, R); x.c.preset = 4;
        for (int i = 0; i < 400 && x.loaded != 4; i++) { L.clear(); R.clear(); run(x, 0.02f, L, R); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
        CHECK(x.loaded == 4 && most(L) > 0.005f, "changing the preset while playing");
    }
    for (int pr = 0; pr < NPRESETS; pr++) for (int m = 0; m < 4; m++) {      /* the extremes: finite, under -3 dBFS */
        Engine e; e.c.preset = pr; e.prepare(m & 1 ? 44100.0f : 96000.0f, lib); e.c.closer = e.c.dst = e.c.chorus = 1;
        e.c.sink = e.c.wobble = (float)(m & 1); e.c.reverb = e.c.drown = (float)(m >> 1); e.c.bend = m & 1 ? -1.0f : 1.0f;
        std::vector<float> L, R; for (int n : { 0, 36, 48, 55, 60, 64, 67, 72, 127 }) e.noteOn(n); run(e, 1.5f, L, R);
        CHECK(most(L) <= 0.7075f && most(R) <= 0.7075f, "%s at the extremes (%d)", PRESETS[pr].name, m);
    }
    printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
