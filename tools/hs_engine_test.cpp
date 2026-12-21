/* HEULSUSE's engine without a host: every preset played (finite, under -3 dBFS, not silent, not too loud), the
 * one-handful rule, LINGER's long fade and its replay, silence costs nothing; with an argument it also writes the
 * presets as WAVs (to listen to) */
#include "../dsp/Heul.h"
#include <cstdio>
#include <string>
using namespace heul;

static void wav(const std::string &path, const std::vector<float> &x, int sr)   /* interleaved stereo */
{
    FILE *f = fopen(path.c_str(), "wb"); if (!f) return;
    int n = (int)x.size(); int data = n * 2;
    auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); w32(36 + data); fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16(2); w32(sr); w32(sr * 4); w16(4); w16(16);
    fwrite("data", 1, 4, f); w32(data);
    for (float s : x) { int v = (int)std::lround(clampf(s, -1, 1) * 32767.0f); w16((uint16_t)(int16_t)v); }
    fclose(f);
}
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static std::vector<float> play2(Engine &e, std::vector<int> notes, float hold, float total, int sr)
{
    int n = (int)(total * sr);
    std::vector<float> L((size_t)n), R((size_t)n), out((size_t)n * 2);
    for (int nt : notes) e.noteOn(nt);
    int off = (int)(hold * sr);
    for (int i = 0; i < n; i += 256) {
        if (i <= off && off < i + 256) for (int nt : notes) e.noteOff(nt);
        int k = std::min(256, n - i);
        e.render(L.data() + i, R.data() + i, k);
    }
    for (int i = 0; i < n; i++) { out[(size_t)i * 2] = L[(size_t)i]; out[(size_t)i * 2 + 1] = R[(size_t)i]; }
    return out;
}
static std::vector<float> play(Engine &e, std::vector<int> notes, float hold, float total, int sr)
{
    std::vector<float> out((size_t)(total * sr));
    for (int nt : notes) e.noteOn(nt);
    int off = (int)(hold * sr);
    for (int i = 0; i < (int)out.size(); i += 256) {
        if (i <= off && off < i + 256) for (int nt : notes) e.noteOff(nt);
        e.render(out.data() + i, std::min(256, (int)out.size() - i));
    }
    return out;
}

int main(int argc, char **argv)
{
    const int SR = 48000;
    std::string dir = argc > 1 ? argv[1] : "";
    for (int p = 0; p < NPRESETS; p++) {
        Engine e; e.prepare(SR); e.c.preset = p;
        const Preset &P = PRESETS[p];
        int mid = (P.low + P.high) / 2;
        auto x = play(e, { mid - 5, mid, mid + 3 }, 6.0f, 9.0f, SR);
        float pk = 0; double ss = 0; bool fin = true;
        for (float s : x) { fin &= std::isfinite(s); pk = std::max(pk, std::abs(s)); ss += s * s; }
        float rms = (float)std::sqrt(ss / x.size());
        printf("%-18s %-9s peak %5.1f dB  rms %5.1f dB\n", P.name, P.family, 20 * std::log10(pk + 1e-9f), 20 * std::log10(rms + 1e-9f));
        CHECK(fin, "%s: broken numbers", P.name);
        CHECK(pk <= 0.7085f, "%s: over -3 dBFS", P.name);
        CHECK(rms > dbToGain(-40), "%s: too quiet (%f)", P.name, rms);
        if (!dir.empty()) {
            Engine e2; e2.prepare(SR); e2.c.preset = p;
            std::vector<float> all;
            for (int nt : { mid - 7, mid, mid + 5 }) { auto y = play2(e2, { nt }, std::min(P.length, 7.0f), std::min(P.length, 7.0f) + 2.5f, SR); all.insert(all.end(), y.begin(), y.end()); }
            auto ch = play2(e2, { mid - 12, mid - 5, mid, mid + 3 }, 7.0f, 12.0f, SR); all.insert(all.end(), ch.begin(), ch.end());
            char nm[64]; snprintf(nm, sizeof nm, "%02d", p + 1);
            std::string fn = dir + "/" + nm + " " + P.name + ".wav";
            wav(fn, all, SR);
        }
    }
    {   /* one handful: the sixth note takes the oldest's place */
        Engine e; e.prepare(SR); e.c.preset = 0; float buf[256];
        for (int n = 0; n < 6; n++) { e.noteOn(50 + n); e.render(buf, 256); }
        CHECK(e.sounding() == 5, "six notes held: %d sound (want 5)", e.sounding());
        bool first = false; for (auto &v : e.v) if (v.active && !v.stolen && v.note == 50) first = true;
        CHECK(!first, "the oldest note was not the one to go");
    }
    {   /* LINGER at its longest: a second after the key, the note still sounds; all the way: it replays */
        Engine e; e.prepare(SR); e.c.preset = 4; e.c.linger = 0.97f;
        auto x = play(e, { 60 }, 0.5f, 1.6f, SR);
        float late = 0; for (int i = (int)(1.5f * SR); i < (int)x.size(); i++) late = std::max(late, std::abs(x[i]));
        CHECK(late > 0.003f, "LINGER long: silent a second after the key (%f)", late);
        Engine l; l.prepare(SR); l.c.preset = 6; l.c.linger = 1.0f;
        auto y = play(l, { 72 }, 0.2f, PRESETS[6].length * 2.0f + 1.0f, SR);
        float tail = 0; for (int i = (int)((PRESETS[6].length * 2.0f) * SR); i < (int)y.size(); i++) tail = std::max(tail, std::abs(y[i]));
        CHECK(tail > 0.002f, "LINGER all the way: the tape did not replay (%f)", tail);
    }
    {   /* WAITING at its longest really takes its time */
        Engine e; e.prepare(SR); e.c.preset = 0; e.c.waiting = 1.0f;
        auto x = play(e, { 60 }, 3.0f, 3.0f, SR);
        float early = 0, later = 0;
        for (int i = 0; i < SR / 2; i++) early = std::max(early, std::abs(x[i]));
        for (int i = 2 * SR; i < 3 * SR; i++) later = std::max(later, std::abs(x[i]));
        CHECK(early < later * 0.5f, "WAITING: the swell is too quick (%f vs %f)", early, later);
    }
    {   /* nothing held: nothing to compute, silence */
        Engine e; e.prepare(SR); float buf[256];
        e.render(buf, 256);
        CHECK(!e.active, "silent engine still busy");
    }
    {   /* the extremes: every control at both ends with a full hand, the bend's tape stop, DARKNESS all the way */
        for (int p = 0; p < NPRESETS; p += 3)
            for (int m = 0; m < 2; m++) {
                Engine e; e.prepare(SR); e.c.preset = p;
                e.c.darkness = e.c.context = e.c.waiting = e.c.clouding = e.c.stress = e.c.weight = e.c.focus = (float)m;
                e.c.stress = e.c.focus = 1.0f; e.c.altitude = m ? -3 : 3; e.c.bend = m ? -1.0f : 1.0f; e.c.looming = 1.0f;
                auto x = play(e, { 36, 48, 60, 72, 84 }, 3.0f, 4.0f, SR);
                float pk = 0; bool fin = true; for (float s : x) { fin &= std::isfinite(s); pk = std::max(pk, std::abs(s)); }
                CHECK(fin && pk <= 0.7085f, "%s at the extremes (%d): peak %f", PRESETS[p].name, m, pk);
            }
    }
    printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
