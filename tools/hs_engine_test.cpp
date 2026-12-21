/* HEULSUSE's engine without a host. What a player hears, measured: every key of every preset in tune from its first
 * moment, clean (nothing between its partials: no noise), as loud as its neighbours, the same each time; chords clean
 * and not clipped; the rules of the instrument. With an argument it also writes a chord progression per preset (WAV). */
#include "../dsp/Heul.h"
#include <complex>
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
static std::vector<float> run(Engine &e, float seconds)
{
    std::vector<float> x((size_t)(seconds * SR));
    for (size_t i = 0; i < x.size(); i += 256) e.render(x.data() + i, (int)std::min<size_t>(256, x.size() - i));
    return x;
}
/* both sides, one after the other (L then R) */
static std::vector<float> run2(Engine &e, float seconds)
{
    size_t n = (size_t)(seconds * SR); std::vector<float> x(n * 2);
    for (size_t i = 0; i < n; i += 256) e.render(x.data() + i, x.data() + n + i, (int)std::min<size_t>(256, n - i));
    return x;
}
static float peak(const std::vector<float> &x, float a = 0, float b = 1e9f)
{
    float p = 0;
    for (size_t i = (size_t)(a * SR); i < x.size() && (float)i < b * SR; i++) { if (!std::isfinite(x[i])) return 1e9f; p = std::max(p, std::abs(x[i])); }
    return p;
}
static std::vector<float> spectrum(const std::vector<float> &x, size_t at, size_t len)     /* power, 65536 points */
{
    const size_t N = 65536; std::vector<std::complex<float>> a(N);
    for (size_t i = 0; i < len; i++) a[i] = x[at + i] * (0.5f - 0.5f * std::cos(TAU * (float)i / (float)len)) ;
    for (size_t i = 1, j = 0; i < N; i++) { size_t b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
    for (size_t l = 2; l <= N; l <<= 1) {
        std::vector<std::complex<float>> w(l / 2);
        for (size_t k = 0; k < l / 2; k++) w[k] = std::polar(1.0f, -TAU * (float)k / (float)l);
        for (size_t i = 0; i < N; i += l) for (size_t k = 0; k < l / 2; k++) { auto u = a[i + k], v = a[i + k + l / 2] * w[k]; a[i + k] = u + v; a[i + k + l / 2] = u - v; }
    }
    std::vector<float> p(N / 2); for (size_t i = 0; i < N / 2; i++) p[i] = std::norm(a[i]);
    return p;
}
/* the power off the partials of these notes, and the loudness (weighed as in the engine) */
static void look(const std::vector<float> &p, const std::vector<int> &notes, float width, float &dirt, float &loud)
{
    const float df = (float)SR / 65536.0f; std::vector<bool> on(p.size());
    for (int n : notes) for (float h = 0.5f; h < 60; h += 0.5f) {
        float f = 440.0f * std::pow(2.0f, ((float)n - 69) / 12.0f) * h, w = width + f * 0.012f;
        for (int i = std::max(0, (int)((f - w) / df)); i <= (int)((f + w) / df) && i < (int)p.size(); i++) on[(size_t)i] = true;
    }
    double all = 0, off = 0, l = 0;
    for (size_t i = 20; i < p.size(); i++) { all += p[i]; if (!on[i]) off += p[i]; double f = i * df, a = f * f / (f * f + 170.0 * 170.0); l += p[i] * a * a; }
    dirt = (float)(10 * std::log10(off / (all + 1e-20) + 1e-12)); loud = (float)(10 * std::log10(l + 1e-20));
}

int main(int argc, char **argv)
{
    const std::string dir = argc > 1 ? argv[1] : "";
    for (int pr = 0; pr < NPRESETS; pr++) {
        const Preset &P = PRESETS[pr];
        float worstDirt = -200, jump = 0, before = 0, worstTune = 0, least = 1e9f; int dirtKey = 0, jumpKey = 0;
        for (int n = 24; n <= 108; n++) {
            Engine e; e.prepare(SR); e.c.preset = pr;
            const float full = P.play == BACKWARDS ? P.attack : P.play == HELD ? P.attack * 1.3f : P.attack;
            e.noteOn(n); auto x = run2(e, full + 1.2f); size_t at = (size_t)((full + 0.15f) * SR), half = x.size() / 2;
            float d, l;
            auto s = spectrum(x, at, 48000), s2 = spectrum(x, half + at, 48000);
            for (size_t i = 0; i < s.size(); i++) s[i] += s2[i];
            look(s, { n }, 5, d, l);
            if (n >= 36 && n <= 96) {
                if (d > worstDirt) { worstDirt = d; dirtKey = n; }
                if (n > 36 && std::abs(l - before) > jump) { jump = std::abs(l - before); jumpKey = n; }
                before = l;
                /* in tune at once: the first partial's speed while the note is only starting */
                float f0 = 440.0f * std::pow(2.0f, ((float)n - 69) / 12.0f);
                worstTune = std::max(worstTune, std::abs(1200.0f * std::log2(std::atan2(e.v[0].s[1], e.v[0].c[1]) * SR / TAU / (f0 * e.v[0].ratio[1]))));
            }
            least = std::min(least, peak(x));
        }
        printf("%-18s off the partials %6.1f dB (key %d)  key to key %4.1f dB (key %d)  tuning %4.1f cents\n", P.name, worstDirt, dirtKey, jump, jumpKey, worstTune);
        CHECK(worstDirt < (P.play == STRUCK ? -26 : -36), "%s: key %d is not clean", P.name, dirtKey);
        CHECK(jump < 3.5f, "%s: key %d stands out from its neighbour", P.name, jumpKey);
        CHECK(worstTune < 14, "%s: out of tune", P.name);
        CHECK(least > 0.003f, "%s: a silent key", P.name);
        if (P.play == HELD)     /* a held key stands still (but for its slow breath) */
            for (int n : { 43, 55, 64, 72, 79 }) {
                Engine e; e.prepare(SR); e.c.preset = pr; e.noteOn(n); run2(e, P.attack * 2.5f + 0.5f);
                float lo = 1e9f, hi = 0;
                for (int i = 0; i < 40; i++) { auto y = run2(e, 0.1f); float q = 0; for (float v : y) q += v * v; lo = std::min(lo, q); hi = std::max(hi, q); }
                CHECK(10 * std::log10(hi / lo) < 4.5f, "%s: key %d swims by %.1f dB", P.name, n, 10 * std::log10(hi / lo));
            }
        {   /* the same key twice: the same sound */
            Engine a, b; a.prepare(SR); b.prepare(SR); a.c.preset = b.c.preset = pr; a.noteOn(60); b.noteOn(60);
            CHECK(run(a, 1) == run(b, 1), "%s: a key sounds different each time", P.name);
        }
        {   /* a chord: clean, a held one steady; everything up: under -3 dBFS */
            Engine e; e.prepare(SR); e.c.preset = pr; const std::vector<int> ch { 45, 52, 57, 60, 64 };
            for (int n : ch) e.noteOn(n);
            auto x = run(e, P.attack + 3.0f); float d, l;
            auto s = spectrum(x, (size_t)((P.attack + 1.5f) * SR), 60000); look(s, ch, 5, d, l);
            CHECK(d < -26, "%s: the chord is muddy (%.1f dB)", P.name, d);
            CHECK(peak(x) < 0.62f, "%s: the guard works at the normal level (%.2f)", P.name, peak(x));
        }
        if (!dir.empty()) {
            Engine e; e.prepare(SR); e.c.preset = pr; std::vector<float> o;
            std::vector<std::vector<int>> prog { { 45, 52, 60, 64, 71 }, { 41, 53, 57, 60, 64 }, { 48, 55, 59, 64, 67 }, { 40, 52, 55, 59, 67 } };
            if (std::string(P.family) == "Bass") prog = { { 33 }, { 41 }, { 36 }, { 40 } };
            auto go = [&](float sec) { std::vector<float> L(256), R(256); for (int i = 0; i < (int)(sec * SR / 256); i++) { e.render(L.data(), R.data(), 256); for (int j = 0; j < 256; j++) { o.push_back(L[(size_t)j]); o.push_back(R[(size_t)j]); } } };
            for (auto &c : prog) { for (int n : c) e.noteOn(n); go(3.6f); for (int n : c) e.noteOff(n); }
            go(4.0f);
            char nm[8]; snprintf(nm, sizeof nm, "%02d ", pr + 1); wav(dir + "/" + nm + P.name + ".wav", o);
        }
    }
    {   /* one handful: the sixth note takes the oldest's place */
        Engine e; e.prepare(SR); for (int n = 0; n < 6; n++) { e.noteOn(50 + n); run(e, 0.01f); }
        CHECK(e.sounding() == 5, "six notes held: %d sound", e.sounding());
        for (auto &x : e.v) CHECK(!(x.active && !x.stolen && x.note == 50), "the oldest note was not the one to go");
    }
    for (int pr : { 0, 4, 6 }) {   /* LINGER: long, and all the way (it stays); a released note ends, then nothing is computed */
        Engine e; e.prepare(SR); e.c.preset = pr; e.c.linger = 0.95f; e.noteOn(60); run(e, 1.5f); e.noteOff(60);
        CHECK(peak(run(e, 1.5f), 1.0f) > 0.004f, "%s: LINGER long is short", PRESETS[pr].name);
        Engine l; l.prepare(SR); l.c.preset = pr; l.c.linger = 1; l.noteOn(60); run(l, 1); l.noteOff(60);
        CHECK(peak(run(l, 40), 30) > 0.01f, "%s: LINGER all the way: the note went", PRESETS[pr].name);
        Engine q; q.prepare(SR); q.c.preset = pr; q.c.linger = 0; q.noteOn(60); run(q, 1); q.noteOff(60); run(q, 25);
        CHECK(!q.active, "%s: still busy long after the note", PRESETS[pr].name);
    }
    {   /* WAITING at its longest really takes its time */
        Engine e; e.prepare(SR); e.c.waiting = 1; e.noteOn(60); auto x = run(e, 9);
        CHECK(peak(x, 0, 1.5f) < 0.3f * peak(x, 8), "WAITING: too quick");
    }
    for (int pr = 0; pr < NPRESETS; pr++)       /* the extremes: finite, under -3 dBFS */
        for (int m = 0; m < 4; m++) {
            Engine e; e.prepare(m & 1 ? 44100.0f : 96000.0f); e.c.preset = pr; e.c.stress = e.c.focus = e.c.looming = 1;
            e.c.darkness = e.c.context = (float)(m & 1); e.c.clouding = e.c.weight = 0.5f * (float)(m >> 1); e.c.bend = m & 1 ? -1.0f : 1.0f;
            for (int n : { 0, 48, 60, 72, 127 }) e.noteOn(n);
            CHECK(peak(run(e, 2)) <= 0.7075f, "%s at the extremes (%d)", PRESETS[pr].name, m);
        }
    printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
