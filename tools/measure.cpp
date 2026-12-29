// Compares rendered files with the original.  measure rate in.f32 out.f32...   (interleaved stereo float, latency removed)
#include "../src/dsp/Output.h"
#include <cstdio>
#include <string>
#include <vector>
using namespace sl;
constexpr int B = 12;
static const double F[B] { 45, 90, 180, 350, 700, 1400, 2500, 4000, 6000, 8500, 12000, 16000 };
struct Song { std::vector<float> x; size_t n() const { return x.size() / 2; } };
static Song load(const char* p) { Song s; if (FILE* f = fopen(p, "rb")) { fseek(f, 0, SEEK_END); s.x.resize((size_t) ftell(f) / 4); rewind(f); if (fread(s.x.data(), 4, s.x.size(), f)) {} fclose(f); } return s; }
struct Res { std::vector<double> e[B]; double tot[B] {}, side[B] {}, mono[B] {}, bal[B][2] {}; double lufs = 0, monoLufs = 0, crest = 0, dyn = 0, peak = 0; };
static Res analyse(const Song& s, double sr, int skip) {
    Res r; Svf a[B], b[B]; for (int i = 0; i < B; ++i) { a[i].bandpass(Svf::warp(F[i], sr), 1.4); b[i] = a[i]; }
    const int W = (int) (0.05 * sr); KWeight k, km; k.prepare(sr); km.prepare(sr); double kp = 0, kmp = 0, acc[B] {}, wp = 0, we = 0; std::vector<double> cr, lv; size_t cnt = 0;
    for (size_t i = (size_t) skip; i < s.n(); ++i) {
        const double l = s.x[2 * i], q = s.x[2 * i + 1]; const bool on = i > (size_t) (5 * sr);
        const double p = k.power(l, q), pm = km.power(0.5 * (l + q), 0.5 * (l + q));
        for (int c = 0; c < B; ++c) { const double u = b[c].tick(0, a[c].tick(0, l)), v = b[c].tick(1, a[c].tick(1, q)); acc[c] += u * u + v * v;
            if (on) { r.tot[c] += u * u + v * v; r.side[c] += 0.5 * (u - v) * (u - v); r.mono[c] += 0.5 * (u + v) * (u + v); r.bal[c][0] += u * u; r.bal[c][1] += v * v; } }
        if (on) { kp += p; kmp += pm; ++cnt; r.peak = std::max({ r.peak, std::abs(l), std::abs(q) }); }
        wp = std::max({ wp, std::abs(l), std::abs(q) }); we += 0.5 * (l * l + q * q);
        if ((i - (size_t) skip) % (size_t) W == (size_t) W - 1) { const bool ok = on && we / W > 1e-6; for (int c = 0; c < B; ++c) { r.e[c].push_back(powToDb(acc[c] / W)); acc[c] = 0; }
            if (ok) { cr.push_back(20 * std::log10(wp) - powToDb(we / W)); lv.push_back(powToDb(we / W)); } wp = we = 0; }
    }
    r.lufs = powToDb(kp / cnt) - 0.691; r.monoLufs = powToDb(kmp / cnt) - 0.691;
    for (double c : cr) r.crest += c / cr.size();
    std::sort(lv.begin(), lv.end()); r.dyn = lv[lv.size() * 95 / 100] - lv[lv.size() * 10 / 100];
    return r;
}
int main(int c, char** v) {
    const double sr = atof(v[1]); const int lat = 120; const Res in = analyse(load(v[2]), sr, 0);
    printf("%-14s CHANGE  LUFS crest  dyn |", "file"); for (double f : F) printf("%6.0f", f); printf(" | side>4k  mono-drop L/R>4k\n");
    for (int k = 2; k < c; ++k) {
        const Res o = analyse(load(v[k]), sr, k == 2 ? 0 : lat); const double g = in.lufs - o.lufs;
        double ch = 0; size_t n = 0; const size_t from = 100; // average loudness-matched level change over 50 ms x band cells
        for (int b = 0; b < B; ++b) for (size_t t = from; t < std::min(in.e[b].size(), o.e[b].size()); ++t) if (in.e[b][t] > -75) { ch += std::abs(o.e[b][t] - in.e[b][t] + g); ++n; }
        auto hi = [&](const double* x) { double s = 0; for (int b = 7; b < B; ++b) s += x[b]; return s; };
        double bl = 0, br = 0; for (int b = 7; b < B; ++b) { bl += o.bal[b][0]; br += o.bal[b][1]; }
        std::string nm = v[k]; nm = nm.substr(nm.find_last_of('/') + 1); nm = nm.substr(0, nm.size() - 4);
        printf("%-14s %5.2f %6.1f %5.1f %5.1f |", nm.c_str(), ch / n, o.lufs, o.crest, o.dyn);
        for (int b = 0; b < B; ++b) printf("%+6.1f", powToDb(o.tot[b]) - powToDb(in.tot[b]) + g);
        printf(" | %+6.1f %+6.1f %+6.1f\n", powToDb(hi(o.side)) - powToDb(hi(o.tot)), (o.monoLufs - o.lufs) - (in.monoLufs - in.lufs), powToDb(bl) - powToDb(br));
    }
}
