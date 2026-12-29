// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Hidden helpers, all driven by Heat: parallel smash, punch keeper, fake sub. None of them adds latency.
#pragma once
#include "Filters.h"

namespace sl {

// A hard-compressed copy mixed under the signal. It is the same samples with another gain, so it cannot comb.
struct Smash {
    Svf det, top; double env = 0, avg = 0, seen = 0, g = 1, hold = 1, inc = 0, kA = 0, kR = 0, mix = 0, mixInc = 0;
    void prepare(double sr) {
        det.highpass(Svf::warp(150, sr), 0.7071); top.highShelf(Svf::warp(5000, sr), 0.6, -1.0);
        kA = 1 - std::exp(-1 / (0.0003 * sr)); kR = 1 - std::exp(-1 / (0.070 * sr)); reset();
    }
    void reset() { det.reset(); top.reset(); env = avg = seen = 0; g = hold = 1; inc = mix = mixInc = 0; }
    void update(double amount, int n, double sr, bool active, bool jump) {
        const double dt = n / sr;
        if (active) { seen += dt; avg += (1 - std::exp(-dt / std::min(2.5, std::max(dt, seen)))) * (env - avg); }
        // 10:1 from 14 dB under the running level, made up so that the running level comes out unchanged
        const double L = powToDb(env), A = powToDb(avg), thr = A - 14;
        double db = -0.9 * (std::max(L, thr) - A);
        db *= clamp01((L - (A - 45)) / 18) * clamp01((L + 72) / 12);   // real gaps stay quiet
        const double next = avg > 1e-9 ? dbToGain(std::max(-20.0, db)) : 1.0;
        inc = (next - g) / n;
        if (jump) mix = amount;
        mixInc = (amount - mix) / n; if (std::abs(amount - mix) < 1e-9) { mix = amount; mixInc = 0; }
    }
    inline void tick(double il, double ir, double& l, double& r) {
        const double a = det.tick(0, il), b = det.tick(1, ir), p = a * a + b * b;
        env += (p > env ? kA : kR) * (p - env);
        g += inc; mix += mixInc;
        const double tl = top.tick(0, il), tr = top.tick(1, ir);
        if (mix <= 0) return;
        // while a hit is rising, follow it sample by sample: the copy must never ride in still turned up
        double now = g;
        if (p >= env && avg > 1e-9) now = std::min(g, std::pow(std::max(env / avg, 0.0398), -0.45)), hold = now;
        else { hold += 0.02 * (g - hold); now = std::min(g, hold); }
        const double sl = tl * now, sr = tr * now;
        const double n = 1 / (1 + mix);
        l = (l + mix * sl) * n; r = (r + mix * sr) * n;
    }
};

// Compares how much each attack stands out before and after compression, and evens out the difference:
// lost attack is given back, attack that slipped past the compressor is reined in.
struct PunchKeeper {
    double inF = 0, inS = 0, outF = 0, outS = 0, db = 0, g = 1, inc = 0, kFa = 0, kFr = 0, kSa = 0, kSr = 0;
    void prepare(double sr) {
        auto k = [&](double t) { return 1 - std::exp(-1 / (t * sr)); };
        kFa = k(0.0007); kFr = k(0.030); kSa = k(0.040); kSr = k(0.120); reset();
    }
    void reset() { inF = inS = outF = outS = db = inc = 0; g = 1; }
    void update(double keep, double trim, double extra, int n, double sr) {
        double want = 0;
        if (keep > 0 && inS > 1e-8) {
            const double in = powToDb(inF) - powToDb(inS), out = powToDb(outF) - powToDb(outS);
            const double hit = clamp01((in - 3) / 6);               // only real attacks
            const double lost = in - out;
            want = hit * std::max(-5.0, std::min(7.0, (lost > 0 ? keep : trim) * lost + extra));
        }
        const double dt = n / sr;
        db += (1 - std::exp(-dt / (std::abs(want) > std::abs(db) ? 0.0006 : 0.022))) * (want - db);
        if (keep <= 0 && std::abs(db) < 1e-3) db = 0;
        const double next = db == 0 ? 1.0 : dbToGain(db);
        inc = (next - g) / n; if (std::abs(next - g) < 1e-12) { g = next; inc = 0; }
    }
    inline void tick(double il, double ir, double& l, double& r) {
        const double p = il * il + ir * ir, q = l * l + r * r;
        inF += (p > inF ? kFa : kFr) * (p - inF); inS += (p > inS ? kSa : kSr) * (p - inS);
        outF += (q > outF ? kFa : kFr) * (q - outF); outS += (q > outS ? kSa : kSr) * (q - outS);
        g += inc; l *= g; r *= g;
    }
};

// Second and third harmonics of the deep bass, so it is heard on speakers that cannot play it. Mono.
struct FakeSub {
    Svf hp, lp1, lp2, oh1, oh2, ol1, ol2; double env = 0, kA = 0, kR = 0, amt = 0, inc = 0;
    void prepare(double sr) {
        hp.highpass(Svf::warp(38, sr), 0.7071); lp1.lowpass(Svf::warp(85, sr), 0.54); lp2.lowpass(Svf::warp(85, sr), 1.31);
        oh1.highpass(Svf::warp(80, sr), 0.54); oh2.highpass(Svf::warp(80, sr), 1.31);
        ol1.lowpass(Svf::warp(330, sr), 0.54); ol2.lowpass(Svf::warp(330, sr), 1.31);
        kA = 1 - std::exp(-1 / (0.004 * sr)); kR = 1 - std::exp(-1 / (0.060 * sr)); reset();
    }
    void reset() { for (Svf* f : { &hp, &lp1, &lp2, &oh1, &oh2, &ol1, &ol2 }) f->reset(); env = amt = inc = 0; }
    void update(double amount, int n, bool jump) { if (jump) amt = amount; inc = (amount - amt) / n; if (std::abs(amount - amt) < 1e-9) { amt = amount; inc = 0; } }
    inline double tick(double mono) {
        const double b = lp2.tick(0, lp1.tick(0, hp.tick(0, mono))), p = std::abs(b);
        env += (p > env ? kA : kR) * (p - env);
        const double u = std::max(-1.0, std::min(1.0, b / (1.25 * env + 1e-6)));
        const double h = env * (0.75 * (2 * u * u - 1) + 0.55 * (4 * u * u * u - 3 * u));
        amt += inc;
        return amt * ol2.tick(0, ol1.tick(0, oh2.tick(0, oh1.tick(0, h))));
    }
};

} // namespace sl
