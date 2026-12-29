// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Clean: spectrum analyser plus adaptive EQ (dynamic mud / harshness cuts and a slow tonal balance).
#pragma once
#include "Filters.h"

namespace sl {

struct Analyser {
    static constexpr int N = 20;
    double freq[N], target[N];
    Svf bp[N];
    double acc[N] {}, fast[N] {}, mid[N] {}, slow[N] {};
    double devFast[N] {}, devMid[N] {}, devSlow[N] {};
    double confidence = 0, harshness = 0;
    bool active = false;

    static double targetDb(double f) {
        // typical finished-mix spectrum relative to pink noise
        static const double F[] { 40, 60, 100, 200, 400, 1000, 2000, 4000, 8000, 16000 };
        static const double T[] { -1, 2, 2, 0, -1, -3, -5, -8, -12, -18 };
        if (f <= F[0]) return T[0];
        for (int i = 1; i < 10; ++i)
            if (f <= F[i]) return T[i - 1] + (T[i] - T[i - 1]) * std::log(f / F[i - 1]) / std::log(F[i] / F[i - 1]);
        return T[9];
    }
    void prepare(double sr) {
        for (int i = 0; i < N; ++i) {
            freq[i] = 40.0 * std::pow(16000.0 / 40.0, i / double(N - 1));
            target[i] = targetDb(freq[i]);
            bp[i].bandpass(Svf::warp(freq[i], sr), 2.2);
        }
        reset();
    }
    void reset() {
        for (int i = 0; i < N; ++i) { bp[i].reset(); acc[i] = fast[i] = mid[i] = slow[i] = 0; devFast[i] = devMid[i] = devSlow[i] = 0; }
        confidence = harshness = 0; active = false;
    }
    inline void push(double l, double r) {
        for (int i = 0; i < N; ++i) {
            const double a = bp[i].tick(0, l), b = bp[i].tick(1, r);
            acc[i] += a * a + b * b;
        }
    }
    // mean deviation from the target curve between two frequencies
    double region(const double* dev, double lo, double hi) const {
        double s = 0; int c = 0;
        for (int i = 0; i < N; ++i) if (freq[i] >= lo && freq[i] <= hi) { s += dev[i]; ++c; }
        return c ? s / c : 0;
    }
    double at(const double* dev, double f) const {
        const double p = std::min(N - 1.001, std::max(0.0, std::log(f / freq[0]) / std::log(freq[1] / freq[0])));
        const int i = (int) p; return dev[i] + (p - i) * (dev[i + 1] - dev[i]);
    }
    void levels(const double* e, double* dev) {
        double L[N], top = -200, mean = 0;
        for (int i = 0; i < N; ++i) { L[i] = powToDb(e[i]) - target[i]; top = std::max(top, L[i]); }
        for (int i = 0; i < N; ++i) { L[i] = std::max(L[i], top - 48); mean += L[i] / N; }
        for (int i = 0; i < N; ++i) dev[i] = L[i] - mean;
    }
    void update(int n, double sr) {
        double total = 0;
        for (double& a : acc) { a /= n; total += a; }
        active = powToDb(total) > -65;
        if (active) {
            const double dt = n / sr;
            const double kf = 1 - std::exp(-dt / 0.08), km = 1 - std::exp(-dt / 0.4), ks = 1 - std::exp(-dt / 3.0);
            for (int i = 0; i < N; ++i) {
                fast[i] += kf * (acc[i] - fast[i]); mid[i] += km * (acc[i] - mid[i]); slow[i] += ks * (acc[i] - slow[i]);
            }
            levels(fast, devFast); levels(mid, devMid); levels(slow, devSlow);
            double top = -200; int cnt = 0;
            for (int i = 0; i < N; ++i) top = std::max(top, powToDb(slow[i]) - target[i]);
            for (int i = 0; i < N; ++i) if (powToDb(slow[i]) - target[i] > top - 36) ++cnt;
            confidence = clamp01((cnt - 6) / 8.0);
            const double hd = region(devMid, 3000, 13000) - region(devMid, 250, 2000);
            harshness = clamp01((hd - 5) / 9.0);
        }
        for (double& a : acc) a = 0;
    }
};

struct Clean {
    static constexpr int D = 6, T = 5;
    static constexpr double dynF[D] { 215, 300, 420, 2700, 3500, 4600 };
    static constexpr double tonF[T] { 110, 330, 1300, 3600, 7500 };
    GlideSvf dyn[D], ton[T];
    double gD[D], gT[T], cutD[D] {}, gainT[T] {}, appD[D] {}, appT[T] {};

    void prepare(double sr) {
        for (int i = 0; i < D; ++i) gD[i] = Svf::warp(dynF[i], sr);
        for (int i = 0; i < T; ++i) gT[i] = Svf::warp(tonF[i], sr);
        reset();
    }
    void reset() {
        for (auto& f : dyn) f.reset();
        for (auto& f : ton) f.reset();
        for (double& v : cutD) v = 0;
        for (double& v : gainT) v = 0;
        apply(0, 1, true);
    }
    void apply(double amount, int n, bool jump, double cuts = 1) {
        for (int i = 0; i < D; ++i) { appD[i] = cutD[i] * amount * cuts; dyn[i].set([&](Svf& s) { s.bell(gD[i], i < 3 ? 1.8 : 2.0, appD[i]); }, n, jump); }
        for (int i = 0; i < T; ++i) {
            appT[i] = gainT[i] * amount;
            ton[i].set([&](Svf& s) {
                if (i == 0) s.lowShelf(gT[i], 0.6, appT[i]);
                else if (i == T - 1) s.highShelf(gT[i], 0.6, appT[i]);
                else s.bell(gT[i], 0.6, appT[i]);
            }, n, jump);
        }
    }
    void update(const Analyser& an, double amount, double dt, int n, bool jump, double leaveAlone, double cuts) {
        if (an.active) {
            // a cut happens only when a band sticks out in both the quick and the calmer view, so drum hits do not pump
            auto base = [&](const double* d, bool mud) {
                return mud ? 0.5 * (an.region(d, 70, 165) + an.region(d, 600, 1700))
                           : 0.5 * (an.region(d, 700, 2000) + an.region(d, 6200, 11000));
            };
            for (int i = 0; i < D; ++i) {
                const bool mud = i < 3;
                const double ex = std::min(an.at(an.devFast, dynF[i]) - base(an.devFast, mud),
                                           an.at(an.devMid, dynF[i]) - base(an.devMid, mud));
                const double tgt = -std::min(5.5, std::max(0.0, ex - 0.8) * 0.75);
                const double tau = tgt < cutD[i] ? (mud ? 0.06 : 0.03) : 0.25;
                cutD[i] += (1 - std::exp(-dt / tau)) * (tgt - cutD[i]);
            }
            static const double lo[T] { 50, 200, 700, 2400, 5500 }, hi[T] { 160, 520, 2200, 5200, 14000 },
                                most[T] { 5, 6, 6, 6, 9 }, share[T] { 0.6, 0.75, 0.75, 0.5, 0.75 };
            for (int i = 0; i < T; ++i) {
                const double dev = an.region(an.devSlow, lo[i], hi[i]);
                const double off = dev > leaveAlone ? dev - leaveAlone : dev < -leaveAlone ? dev + leaveAlone : 0.0;
                const double tgt = std::min(most[i], std::max(-6.0, -share[i] * off)) * an.confidence;
                gainT[i] += (1 - std::exp(-dt / 1.5)) * (tgt - gainT[i]);
            }
        }
        apply(amount, n, jump, cuts);
    }
    inline void tick(double& l, double& r) {
        for (auto& f : dyn) f.tick(l, r);
        for (auto& f : ton) f.tick(l, r);
    }
};

} // namespace sl
