// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Silver Lining command line tests.   sltest            run all checks
//                                     sltest render in.f32 out.f32 rate clean heat air flavor   (interleaved stereo float)
#include "../src/dsp/Engine.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
using namespace sl;
using Buf = std::vector<float>;
struct St { Buf l, r; size_t n() const { return l.size(); } };
static int fails = 0, checks = 0;
static void check(bool ok, const std::string& what) { ++checks; if (!ok) { ++fails; printf("  FAIL  %s\n", what.c_str()); } }
static double db(double g) { return 20 * std::log10(g + 1e-20); }

static St make(const std::string& k, double sr, double secs) {
    const size_t n = (size_t) (sr * secs); St s { Buf(n), Buf(n) };
    std::mt19937 rng(7); std::uniform_real_distribution<double> u(-1, 1);
    double b[2][3] {}; double hp = 0;
    for (size_t i = 0; i < n; ++i) {
        const double t = i / sr; double l = 0, r = 0;
        auto pink = [&](int c) { const double w = u(rng);
            b[c][0] = .99765 * b[c][0] + w * .0990460; b[c][1] = .963 * b[c][1] + w * .2965164; b[c][2] = .57 * b[c][2] + w * 1.0526913;
            return (b[c][0] + b[c][1] + b[c][2] + w * .1848) * 0.05; };
        if (k == "sine") l = r = 0.25 * std::sin(2 * kPi * 1000 * t);
        else if (k == "noise") { l = 0.15 * u(rng); r = 0.15 * u(rng); }
        else if (k == "pink") { l = pink(0); r = pink(1); }
        else if (k == "drums" || k == "overdrums" || k == "mix" || k == "hot") {
            const double p = std::fmod(t, 0.5), q = std::fmod(t + 0.25, 1.0) - 0.25 + (std::fmod(t + 0.25, 1.0) < 0.25 ? 1 : 0), h = std::fmod(t, 0.125);
            const double kick = 0.7 * std::exp(-p * 9) * std::sin(2 * kPi * (50 * p + 6 * (1 - std::exp(-p * 40))));
            const double w = u(rng), hi = w - hp; hp = w;
            const double sn = q >= 0 && q < 0.4 ? 0.35 * std::exp(-q * 18) * (0.6 * w + 0.6 * std::sin(2 * kPi * 190 * q)) : 0;
            const double hat = 0.07 * std::exp(-h * 60) * hi;
            l = kick + sn + hat * 0.7; r = kick + sn + hat;
            if (k == "mix" || k == "hot") {
                double c = 0, c2 = 0;
                for (double f : { 110.0, 220.0, 277.2, 329.6 }) for (int m = 1; m < 24 && f * m < 0.4 * sr; ++m) {
                    c += std::sin(2 * kPi * f * m * t) / m; c2 += std::sin(2 * kPi * f * 1.003 * m * t + m) / m; }
                l = 0.6 * l + 0.05 * c + 0.3 * pink(0); r = 0.6 * r + 0.05 * c2 + 0.3 * pink(1);
            }
            if (k == "hot") { l *= 3; r *= 3; }
            if (k == "drums") { l *= 0.4; r *= 0.4; }   // peaks near -6 dBFS; "overdrums" peaks above 0 dBFS
        }
        s.l[i] = (float) l; s.r[i] = (float) r;
    }
    return s;
}
static St run(Engine& e, St s, int block) {
    for (size_t i = 0; i < s.n(); i += (size_t) block) e.process(&s.l[i], &s.r[i], (int) std::min((size_t) block, s.n() - i));
    return s;
}
static St go(const St& in, double sr, Params p, int block = 256) { Engine e; e.setParams(p); e.prepare(sr); return run(e, in, block); }
static double peak(const St& s) { double p = 0; for (size_t i = 0; i < s.n(); ++i) p = std::max({ p, (double) std::abs(s.l[i]), (double) std::abs(s.r[i]) }); return p; }
static bool finite(const St& s) { for (size_t i = 0; i < s.n(); ++i) if (!std::isfinite(s.l[i]) || !std::isfinite(s.r[i])) return false; return true; }
static double lufs(const St& s, double sr, double from) {
    KWeight k; k.prepare(sr); double a = 0; size_t c = 0;
    for (size_t i = 0; i < s.n(); ++i) { const double p = k.power(s.l[i], s.r[i]); if (i > from * sr) { a += p; ++c; } }
    return powToDb(a / c) - 0.691;
}
// worst difference between out and in delayed by lat
static double nullDb(const St& out, const St& in, int lat, size_t from = 0) {
    double d = 0; for (size_t i = std::max(from, (size_t) lat); i < out.n(); ++i) d = std::max({ d, (double) std::abs(out.l[i] - in.l[i - lat]), (double) std::abs(out.r[i] - in.r[i - lat]) });
    return db(d);
}
static double tone(const Buf& x, size_t from, size_t n, double f, double sr) { // windowed single bin amplitude
    double re = 0, im = 0, w = 0;
    for (size_t i = 0; i < n; ++i) { const double c = 2 * kPi * i / n, win = .35875 - .48829 * std::cos(c) + .14128 * std::cos(2 * c) - .01168 * std::cos(3 * c);
        re += win * x[from + i] * std::cos(2 * kPi * f * i / sr); im += win * x[from + i] * std::sin(2 * kPi * f * i / sr); w += win; }
    return 2 * std::sqrt(re * re + im * im) / w;
}
static const char* FN[] { "Warm", "Punch", "Shine", "Dirt" };
static const Params PRE[] { { 60, 65, 50, 0, false }, { 45, 55, 40, 1, false }, { 55, 35, 50, 2, false }, { 55, 55, 55, 3, false } };

static int renderFile(char** a) {
    FILE* f = fopen(a[0], "rb"); if (!f) return 1;
    fseek(f, 0, SEEK_END); const size_t n = (size_t) ftell(f) / 8; rewind(f);
    Buf io(n * 2); if (fread(io.data(), 8, n, f) != n) return 1; fclose(f);
    St s { Buf(n), Buf(n) }; for (size_t i = 0; i < n; ++i) { s.l[i] = io[2 * i]; s.r[i] = io[2 * i + 1]; }
    const double sr = atof(a[2]); Engine e; e.setParams({ atof(a[3]), atof(a[4]), atof(a[5]), atoi(a[6]), false }); e.prepare(sr);
    double lim = 0, mud = 0, harsh = 0, m0 = 99, m1 = -99;
    for (size_t i = 0; i < n; i += 512) { e.process(&s.l[i], &s.r[i], (int) std::min<size_t>(512, n - i)); const auto m = e.meters();
        lim = std::min(lim, m.limiterDb); mud = std::min(mud, m.mudDb); harsh = std::min(harsh, m.harshDb);
        if (i > 5 * sr) { m0 = std::min(m0, m.matchDb); m1 = std::max(m1, m.matchDb); } }
    printf("limiter max %.1f dB, mud cut max %.1f, harsh cut max %.1f, volume match %.1f..%.1f dB\n", lim, mud, harsh, m0, m1);
    for (size_t i = 0; i < n; ++i) { io[2 * i] = s.l[i]; io[2 * i + 1] = s.r[i]; }
    f = fopen(a[1], "wb"); if (!f) return 1; fwrite(io.data(), 8, n, f); fclose(f); return 0;
}

int main(int argc, char** argv) {
    if (argc == 9 && !strcmp(argv[1], "render")) return renderFile(argv + 2);
    // optional: section number, then for section 1 a rate and a signal, so parts can run side by side
    const int only = argc > 1 ? atoi(argv[1]) : 0; const double onlyRate = argc > 2 ? atof(argv[2]) : 0; const char* onlySig = argc > 3 ? argv[3] : nullptr;
    auto want = [&](int s) { return only == 0 || only == s; };
    const double rates[] { 44100, 48000, 96000 };
    if (want(2)) { Engine e; for (double sr : rates) { e.prepare(sr); printf("latency %.0f Hz: %d samples (%.2f ms)\n", sr, e.latency(), 1000 * e.latency() / sr); } }

    if (want(1) || want(7)) {
    printf("\n[1] No NaN/inf, ceiling, loudness match, block-size independence\n");
    double hi = -999;
    for (double sr : rates) for (const char* k : { "sine", "noise", "pink", "drums", "overdrums", "mix", "hot" }) {
        if ((onlyRate > 0 && sr != onlyRate) || (onlySig && strcmp(k, onlySig))) continue;
        const St in = make(k, sr, 12);
        if (want(1)) for (int f = 0; f < 4; ++f) {
            const St o = go(in, sr, PRE[f]); const double pk = db(peak(o)), d = lufs(o, sr, 4) - lufs(in, sr, 4);
            const std::string id = std::string(k) + " " + FN[f] + " " + std::to_string((int) sr);
            check(finite(o), id + " finite"); check(pk <= -0.9999, id + " ceiling " + std::to_string(pk)); hi = std::max(hi, pk);
            if (strcmp(k, "hot") && strcmp(k, "overdrums")) { check(std::abs(d) <= 1, id + " loudness " + std::to_string(d)); }
            printf("  %5.0f %-6s %-6s loudness change %+5.2f dB  peak %6.2f dBFS\n", sr, k, FN[f], d, pk);
        }
        if (want(7)) for (int bs : { 1, 17, 64, 1024, 4096 }) { const St a = go(in, sr, PRE[bs % 4], bs), b = go(in, sr, PRE[bs % 4], 256); check(nullDb(a, b, 0) < -200, "block " + std::to_string(bs)); }
    }
    if (want(1)) printf("  highest peak %.4f dBFS\n", hi);
    }

    if (want(2)) {
    printf("\n[2] Knobs at zero null against the input; bypass null\n");
    for (double sr : rates) { const St in = make("mix", sr, 6); Engine e; e.prepare(sr); double z = -999, b = -999;
        for (int f = 0; f < 4; ++f) z = std::max(z, nullDb(go(in, sr, { 0, 0, 0, f, false }), in, e.latency()));
        for (int f = 0; f < 4; ++f) { Params p = PRE[f]; p.bypass = true; b = std::max(b, nullDb(go(in, sr, p), in, e.latency())); }
        printf("  %.0f Hz: zero %.0f dB, bypass %.0f dB (-400 = bit-exact)\n", sr, z, b); check(z < -100, "zero null");
        for (int f = 0; f < 4; ++f) { Engine w; Params p = PRE[f]; w.setParams(p); w.prepare(sr); run(w, in, 256); w.setParams({ 0, 0, 0, f, false }); const double q = nullDb(run(w, in, 256), in, w.latency(), (size_t) (3 * sr)); check(q < -120, "turned to zero null " + std::to_string(q)); if (f == 0) printf("  turned down to zero while playing, 3 s later: %.0f dB\n", q); } check(b < -200, "bypass null"); }
    }

    if (want(3)) {
    printf("\n[3] Clicks: largest second difference while switching, compared with steady running (220 Hz sine)\n");
    { const double sr = 48000; St in { Buf((size_t) sr * 8), Buf((size_t) sr * 8) };
      for (size_t i = 0; i < in.n(); ++i) in.l[i] = in.r[i] = (float) (0.3 * std::sin(2 * kPi * 220 * i / sr));
      for (int mode = 0; mode < 3; ++mode) {
        Engine e; Params p = PRE[1]; e.setParams(p); e.prepare(sr); St s = in; double st = 0, sw = 0;
        const size_t a0 = (size_t) (4 * sr); size_t cnt = 0;
        for (size_t i = 0; i < s.n(); i += 64) {
            if (i >= a0 && i % 9600 < 64) { ++cnt; if (mode == 0) p.bypass = !p.bypass; if (mode == 1) p = PRE[cnt % 4]; if (mode == 2) p.clean = p.heat = p.air = cnt % 2 ? 0 : 100; e.setParams(p); }
            e.process(&s.l[i], &s.r[i], (int) std::min<size_t>(64, s.n() - i)); }
        // reference: worst steady value over the settings visited
        for (int q = 0; q < 6; ++q) { Params pp = q < 4 ? PRE[q] : Params { 100, 100, 100, 1, false }; if (q == 5) pp.bypass = true; const St o = go(in, sr, pp);
            for (size_t i = a0; i < o.n(); ++i) st = std::max(st, (double) std::abs(o.l[i] - 2 * o.l[i - 1] + o.l[i - 2])); }
        for (size_t i = a0; i < s.n(); ++i) sw = std::max(sw, (double) std::abs(s.l[i] - 2 * s.l[i - 1] + s.l[i - 2]));
        const char* nm[] { "bypass", "flavor", "knobs 0<->100" }; printf("  %-14s switching %.5f, steady %.5f\n", nm[mode], sw, st); check(sw < st * 1.6 + 0.002, std::string("click ") + nm[mode]); } }
    }

    if (want(4)) {
    printf("\n[4] Harmonics and aliasing, sine at -12 dBFS\n");
    for (double sr : { 44100.0, 48000.0 }) for (int f = 0; f < 4; ++f) for (double hz : { 1000.0, 5000.0 }) for (int full = 0; full < 2; ++full) {
        const size_t n = 32768, from = (size_t) (sr * 5); const int bin = (int) std::lround(hz * n / sr) | 1; const double f0 = bin * sr / n;
        St in { Buf(from + n), Buf(from + n) }; for (size_t i = 0; i < in.n(); ++i) in.l[i] = in.r[i] = (float) (0.25 * std::sin(2 * kPi * f0 * i / sr));
        Params p = PRE[f]; if (full) p.clean = p.heat = p.air = 100;
        const St o = go(in, sr, p); const double a1 = tone(o.l, from, n, f0, sr); double harm = 0, ali = 0;
        for (int h = 2; h < 40; ++h) { const double fr = h * f0; if (fr < sr / 2 - 50) harm = std::max(harm, tone(o.l, from, n, fr, sr));
            else { double w = std::fmod(fr, sr); if (w > sr / 2) w = sr - w; if (w > 30) ali = std::max(ali, tone(o.l, from, n, w, sr)); } }
        printf("  %.0f %-6s %5.0f Hz %s: strongest harmonic %6.1f dB, strongest alias %6.1f dB\n", sr, FN[f], f0, full ? "all 100 " : "preset  ", db(harm / a1), db(ali / a1));
        check(db(ali / a1) < -50, "alias " + std::string(FN[f])); }
    }

    if (want(5)) {
    printf("\n[5] Silence, bad input, mono, low end, width\n");
    { const double sr = 48000; Engine e; e.setParams(PRE[3]); e.prepare(sr);
      St s = make("mix", sr, 4); const St o1 = run(e, s, 256); const double g0 = e.meters().matchDb;
      St z { Buf((size_t) sr * 10), Buf((size_t) sr * 10) }; const St o2 = run(e, z, 256); double tail = 0; for (size_t i = (size_t) sr * 2; i < o2.n(); ++i) tail = std::max(tail, (double) std::abs(o2.l[i]));
      const double g1 = e.meters().matchDb; printf("  silence after music: output %.0f dBFS, volume match %.2f -> %.2f dB (frozen)\n", db(tail), g0, g1); check(db(tail) < -120, "silence"); check(std::abs(g1 - g0) < 1, "freeze");
      St bad = make("mix", sr, 2); bad.l[5000] = NAN; bad.r[6000] = INFINITY; bad.l[7000] = 1e30f; const St o3 = run(e, bad, 256); check(finite(o3), "bad input"); check(db(peak(o3)) <= -0.9999, "bad input ceiling"); printf("  NaN/inf input: output stays finite\n");
      St m = make("mix", sr, 4); Engine em; em.setParams(PRE[2]); em.prepare(sr); Buf mono = m.l; em.process(mono.data(), nullptr, (int) mono.size()); bool ok = true; for (float v : mono) ok = ok && std::isfinite(v) && std::abs(v) <= 0.8913f; check(ok, "mono"); printf("  mono: ok\n");
      St lowt { Buf((size_t) sr * 8), Buf((size_t) sr * 8) }; for (size_t i = 0; i < lowt.n(); ++i) lowt.l[i] = lowt.r[i] = (float) (0.4 * std::sin(2 * kPi * 48 * i / sr));
      for (int f = 0; f < 4; ++f) { Params p = PRE[f]; p.heat = 100; const St o = go(lowt, sr, p); const double a = tone(o.l, 240000, 48000, 48, sr); double h = 0; for (int k = 2; k < 12; ++k) h = std::max(h, tone(o.l, 240000, 48000, 48 * k, sr)); printf("  48 Hz bass, %-6s heat 100: strongest harmonic %.1f dB\n", FN[f], db(h / a)); }
    }
    }

    if (want(6)) {
    printf("\n[6] Speed, stereo, one core, 60 s of audio\n");
    for (double sr : rates) { const St in = make("mix", sr, 10); Engine e; e.setParams(PRE[3]); e.prepare(sr); St s = in; const auto t0 = std::chrono::steady_clock::now(); double worstB = 0;
        for (int rep = 0; rep < 6; ++rep) for (size_t i = 0; i + 128 <= s.n(); i += 128) { const auto a = std::chrono::steady_clock::now(); e.process(&s.l[i], &s.r[i], 128); worstB = std::max(worstB, std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count()); }
        const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); printf("  %.0f Hz: %.2f %% of real time, worst 128-sample block %.1f %%\n", sr, el / 60 * 100, worstB / (128 / sr) * 100); check(el / 60 < 0.15, "cpu"); }
    }

    if (want(8)) {
    printf("\n[8] Fake sub: 55 Hz bass note, level heard above 150 Hz, and what is added below 40 Hz\n");
    const double sr = 48000; St in { Buf((size_t) sr * 8), Buf((size_t) sr * 8) };
    for (size_t i = 0; i < in.n(); ++i) in.l[i] = in.r[i] = (float) (0.25 * std::sin(2 * kPi * 55 * i / sr));
    for (int f = 0; f < 4; ++f) {
        const St o = go(in, sr, PRE[f]); auto a = [&](double hz) { return tone(o.l, 240000, 96000, hz, sr); };
        double lo = 0; for (double hz : { 10.0, 20.0, 27.5, 35.0 }) lo = std::max(lo, a(hz)); double side = 0; for (size_t i = 240000; i < o.n(); ++i) side = std::max(side, (double) std::abs(o.l[i] - o.r[i]));
        printf("  %-6s 2nd %6.1f dB  3rd %6.1f dB  4th %6.1f dB  below 40 Hz %6.1f dB\n", FN[f], db(a(110) / a(55)), db(a(165) / a(55)), db(a(220) / a(55)), db(lo / a(55)));
        check(db(lo / a(55)) < -60, "nothing added below 40 Hz");
    }
    }

    printf("\n%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
