// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Loudness matching and safety limiter.
#pragma once
#include "Filters.h"

namespace sl {

struct KWeight {
    Svf shelf, hp;
    void prepare(double sr) { shelf.highShelf(Svf::warp(1681.97, sr), 0.7072, 4.0); hp.highpass(Svf::warp(38.135, sr), 0.5003); reset(); }
    void reset() { shelf.reset(); hp.reset(); }
    inline double power(double l, double r) {
        const double a = hp.tick(0, shelf.tick(0, l)), b = hp.tick(1, shelf.tick(1, r));
        return a * a + b * b;
    }
};

struct LoudnessMatch {
    KWeight kIn, kOut;
    double accIn = 0, accOut = 0, shortIn = 0, longIn = 0, longOut = 0, seen = 0, refIn = 0, refSeen = 0;
    double gain = 1, step = 0, target = 1;
    void prepare(double sr) { kIn.prepare(sr); kOut.prepare(sr); reset(); }
    void reset() { kIn.reset(); kOut.reset(); accIn = accOut = shortIn = longIn = longOut = seen = refIn = refSeen = 0; gain = target = 1; step = 0; }
    inline void push(double il, double ir, double ol, double orr) { accIn += kIn.power(il, ir); accOut += kOut.power(ol, orr); }
    double inputLufs() const { return powToDb(refIn) - 0.691; }
    // Knobs all at zero: nothing to match, so forget history and settle on exactly 1.
    void update(int n, double sr, bool transparent, bool moving) {
        const double dt = n / sr, in = accIn / n, out = accOut / n;
        accIn = accOut = 0;
        shortIn += (1 - std::exp(-dt / 0.1)) * (in - shortIn);
        const double st = powToDb(shortIn) - 0.691;
        if (st > -60 && st > inputLufs() - 25) {              // frozen in silence and very quiet gaps
            refSeen += dt; refIn += (1 - std::exp(-dt / std::min(2.0, std::max(dt, refSeen)))) * (in - refIn);
            if (moving) seen = std::min(seen, 0.3);           // knob or flavor changed: listen afresh
            seen += dt;
            const double a = 1 - std::exp(-dt / std::min(2.0, std::max(dt, seen)));
            longIn += a * (in - longIn); longOut += a * (out - longOut);
            if (longOut > 1e-12 && seen > 0.05)
                target = std::min(6.0, std::max(0.1667, std::sqrt(longIn / longOut)));   // +-15 dB
        }
        if (transparent) { longOut = longIn; target = 1; if (std::abs(gain - 1) < 1e-4) gain = 1; }
        const double next = gain + (1 - std::exp(-dt / 0.25)) * (target - gain);
        step = (next - gain) / n;
    }
    inline double tick() { gain += step; return gain; }
};

struct Limiter {
    int N = 64, delay = 63;
    double ceiling = 0.8912509381337456, rel = 0, g = 1, sum = 0, lowest = 1;
    std::vector<double> box, qv; std::vector<long long> qi;
    long long t = 0; int bp = 0, head = 0, count = 0, ones = 0;
    Delay dl;
    void prepare(double sr) {
        N = std::max(8, (int) std::lround(0.0015 * sr)); delay = N - 1;
        box.assign((size_t) N, 1.0); qv.assign((size_t) N + 1, 1.0); qi.assign((size_t) N + 1, 0);
        rel = 1 - std::exp(-1.0 / (0.08 * sr)); dl.prepare(delay); reset();
    }
    void reset() { std::fill(box.begin(), box.end(), 1.0); sum = N; ones = N; g = 1; t = 0; bp = head = count = 0; dl.reset(); lowest = 1; }
    inline void tick(float& l, float& r) {
        const double p = std::max(std::abs(l), std::abs(r));
        const double need = p > ceiling ? ceiling / p : 1.0;
        const int cap = N + 1;
        while (count > 0 && qv[(size_t) ((head + count - 1) % cap)] >= need) --count;
        qv[(size_t) ((head + count) % cap)] = need; qi[(size_t) ((head + count) % cap)] = t; ++count;
        if (qi[(size_t) head] <= t - N) { head = (head + 1) % cap; --count; }
        ++t;
        const double m = qv[(size_t) head];
        g = m < g ? m : g + rel * (m - g);
        if (g > 0.999999) g = m >= 1.0 ? 1.0 : g;
        double& slot = box[(size_t) bp];
        if (slot == 1.0) --ones;
        if (g == 1.0) ++ones;
        sum += g - slot; slot = g; if (++bp == N) bp = 0;
        if (ones == N) sum = N;                               // exact unity when idle
        const double gain = sum / N;
        lowest = std::min(lowest, gain);
        dl.tick(l, r);
        const float c = (float) ceiling;
        l = std::min(c, std::max(-c, (float) (l * gain)));    // rounding guard
        r = std::min(c, std::max(-c, (float) (r * gain)));
    }
};

} // namespace sl
