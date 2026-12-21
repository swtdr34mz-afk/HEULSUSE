/* plays note lists through the engine with curves from a file: play <curves.txt> <scores.txt> <outdir>
 * scores.txt: "preset n seconds" then n lines "note on off" */
#include "../../dsp/Heul.h"
#include <cstdio>
#include <string>
using namespace heul;
int main(int, char **a)
{
    static float cv[NPRESETS][GRID]; Library lib;
    if (FILE *f = fopen(a[1], "r")) { for (auto &r : cv) for (auto &x : r) if (fscanf(f, "%f", &x) != 1) return 1; fclose(f); lib.curves = cv; }
    FILE *s = fopen(a[2], "r"); int p, n; float sec; double cost = 0, len = 0;
    while (fscanf(s, "%d %d %f", &p, &n, &sec) == 3) {
        struct Ev { int at, note; bool on; }; std::vector<Ev> ev;
        for (int i = 0; i < n; i++) { int k; float x, y; if (fscanf(s, "%d %f %f", &k, &x, &y) != 3) return 1; ev.push_back({ (int)(x * 48000), k, true }); ev.push_back({ (int)(y * 48000), k, false }); }
        std::stable_sort(ev.begin(), ev.end(), [](const Ev &x, const Ev &y) { return x.at != y.at ? x.at < y.at : x.on < y.on; });
        Engine e; e.c.preset = p; e.prepare(48000, lib);
        std::vector<float> L((size_t)(sec * 48000)), R(L.size()); size_t q = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < (int)L.size(); i += 64) {
            for (; q < ev.size() && ev[q].at < i + 64; q++) if (ev[q].on) e.noteOn(ev[q].note); else e.noteOff(ev[q].note);
            e.render(&L[(size_t)i], &R[(size_t)i], std::min(64, (int)L.size() - i));
        }
        cost += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); len += sec;
        std::string fn = std::string(a[3]) + "/" + std::to_string(p) + ".f32"; FILE *o = fopen(fn.c_str(), "wb");
        for (size_t i = 0; i < L.size(); i++) { fwrite(&L[i], 4, 1, o); fwrite(&R[i], 4, 1, o); } fclose(o);
    }
    fprintf(stderr, "cpu %.2f%%\n", 100 * cost / len);
}
