// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Three-band compressor: downward plus some upward, program-dependent release.
// Thresholds follow each band's own running level, so it adds density without retuning the balance.
// Bands are split so that they add up to the input exactly: with no gain change the signal is untouched.
#pragma once
#include "Filters.h"

namespace sl {

struct MultiComp {
    static constexpr int B = 3;
    Svf lp, hp;
    struct Band { double fast = 0, quick = 0, slow = 0, avg = 0, db = 0, g = 1, inc = 0, kA = 0, kR = 0; } b[B];
    double kSa = 0, kSr = 0, kQ = 0, seen = 0;

    void prepare(double sr) {
        lp.lowpass(Svf::warp(140, sr), 0.5); hp.highpass(Svf::warp(3000, sr), 0.5);
        auto k = [&](double t) { return 1 - std::exp(-1.0 / (t * sr)); };
        const double att[B] { 0.020, 0.010, 0.005 }, rel[B] { 0.110, 0.070, 0.050 };
        for (int i = 0; i < B; ++i) { b[i].kA = k(att[i]); b[i].kR = k(rel[i]); }
        kSa = k(0.12); kSr = k(0.45); kQ = k(0.001);
        reset();
    }
    void reset() { lp.reset(); hp.reset(); seen = 0; for (auto& x : b) { x.fast = x.quick = x.slow = x.avg = x.db = 0; x.g = 1; x.inc = 0; } }

    // amount 0..1 per band
    void update(const double* amount, int n, double sr, bool active) {
        const double dt = n / sr;
        if (active) seen += dt;
        const double ka = 1 - std::exp(-dt / std::min(2.5, std::max(dt, seen)));
        static const double smooth[B] { 0.012, 0.006, 0.004 };
        for (int i = 0; i < B; ++i) {
            auto& x = b[i];
            if (active) x.avg += ka * (x.fast - x.avg);
            double want = 0;
            const double a = amount[i], L = powToDb(std::max(x.fast, 0.7 * x.slow)), pivot = powToDb(x.avg) - 2.0;
            if (a > 0 && seen > 0.03 && x.avg > 1e-9) {
                const double d = L - pivot;
                if (d > 0) want = -std::min(18.0, d * 0.78 * a);
                // the lift is judged by a much quicker detector, so it is gone before a drum hit can ride on it
                const double q = powToDb(std::max(x.quick, 0.7 * x.slow)) - pivot;
                if (q < 0) want += std::min(11.0 * a, -q * 0.55 * a) * clamp01((q + 42) / 14) * clamp01((q + pivot + 72) / 12); // real gaps stay quiet
            }
            const double tau = x.db > 0 && want < x.db ? 0.001 : smooth[i];
            x.db += (1 - std::exp(-dt / tau)) * (want - x.db);
            if (a <= 0 && std::abs(x.db) < 1e-3) x.db = 0;
            const double g = x.db == 0 ? 1.0 : dbToGain(x.db);
            x.inc = (g - x.g) / n;
            if (std::abs(g - x.g) < 1e-12) { x.g = g; x.inc = 0; }
        }
    }
    inline void tick(double& l, double& r) {
        const double low[2] { lp.tick(0, l), lp.tick(1, r) }, high[2] { hp.tick(0, l), hp.tick(1, r) };
        const double mid[2] { l - low[0] - high[0], r - low[1] - high[1] };
        const double* s[B] { low, mid, high };
        double g[B];
        for (int i = 0; i < B; ++i) {
            auto& x = b[i]; const double p = s[i][0] * s[i][0] + s[i][1] * s[i][1];
            x.fast += (p > x.fast ? x.kA : x.kR) * (p - x.fast);
            x.quick += (p > x.quick ? kQ : x.kR) * (p - x.quick);
            x.slow += (p > x.slow ? kSa : kSr) * (p - x.slow);
            x.g += x.inc; g[i] = x.g - 1;
        }
        l += g[0] * low[0] + g[1] * mid[0] + g[2] * high[0];
        r += g[0] * low[1] + g[1] * mid[1] + g[2] * high[1];
    }
};

// Turns the middle of the highs into a diffuse side signal (balanced left/right, vanishes in mono).
struct Diffuser {
    std::vector<float> d[3]; int p[3] {};
    void prepare(double sr) { const double t[3] { 0.0071, 0.0031, 0.0017 }; for (int i = 0; i < 3; ++i) d[i].assign((size_t) std::max(1.0, t[i] * sr), 0.0f); reset(); }
    void reset() { for (int i = 0; i < 3; ++i) { std::fill(d[i].begin(), d[i].end(), 0.0f); p[i] = 0; } }
    inline double tick(double x) {
        float& a = d[0][(size_t) p[0]]; double y = a; a = (float) x; if (++p[0] == (int) d[0].size()) p[0] = 0;
        for (int i = 1; i < 3; ++i) { float& s = d[i][(size_t) p[i]]; const double v = y + 0.6 * s; y = s - 0.6 * v; s = (float) v; if (++p[i] == (int) d[i].size()) p[i] = 0; }
        return y;
    }
};

} // namespace sl
