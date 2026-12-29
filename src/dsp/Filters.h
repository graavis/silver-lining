// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Silver Lining DSP - basic filters. Plain C++17, no framework.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace sl {

constexpr double kPi = 3.14159265358979323846;
inline double dbToGain(double db) { return std::pow(10.0, db * 0.05); }
inline double powToDb(double p) { return 10.0 * std::log10(p + 1e-20); }
inline double clamp01(double x) { return std::min(1.0, std::max(0.0, x)); }

// State variable filter (trapezoidal). Safe to modulate; a 0 dB bell or shelf passes samples through bit-exactly.
struct Svf {
    double a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0;
    double ic1[2] {}, ic2[2] {};

    void reset() { ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0; }
    static double warp(double f, double sr) { return std::tan(kPi * std::min(f, 0.45 * sr) / sr); }
    void coefs(double g, double k) { a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2; }

    void lowpass(double g, double q)  { coefs(g, 1 / q); m0 = 0; m1 = 0; m2 = 1; }
    void highpass(double g, double q) { coefs(g, 1 / q); m0 = 1; m1 = -1 / q; m2 = -1; }
    void bandpass(double g, double q) { coefs(g, 1 / q); m0 = 0; m1 = 1 / q; m2 = 0; }
    void bell(double g, double q, double db) {
        const double A = std::pow(10.0, db / 40.0), k = 1 / (q * A);
        coefs(g, k); m0 = 1; m1 = k * (A * A - 1); m2 = 0;
    }
    void lowShelf(double g, double q, double db) {
        const double A = std::pow(10.0, db / 40.0), k = 1 / q;
        coefs(g / std::sqrt(A), k); m0 = 1; m1 = k * (A - 1); m2 = A * A - 1;
    }
    void highShelf(double g, double q, double db) {
        const double A = std::pow(10.0, db / 40.0), k = 1 / q;
        coefs(g * std::sqrt(A), k); m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A;
    }
    inline double tick(int ch, double x) {
        const double v3 = x - ic2[ch];
        const double v1 = a1 * ic1[ch] + a2 * v3;
        const double v2 = ic2[ch] + a2 * ic1[ch] + a3 * v3;
        ic1[ch] = 2 * v1 - ic1[ch];
        ic2[ch] = 2 * v2 - ic2[ch];
        return m0 * x + m1 * v1 + m2 * v2;
    }
};

// Filter whose settings glide sample by sample to the next target, so moving a knob never steps.
// Call set() once per control chunk with the number of samples until the next one.
struct GlideSvf {
    Svf f; double tgt[6] { 1, 0, 0, 1, 0, 0 }, inc[6] {}; bool moving = false;
    double* c(int i) { double* p[6] { &f.a1, &f.a2, &f.a3, &f.m0, &f.m1, &f.m2 }; return p[i]; }
    void reset() { f.reset(); }
    template <typename Set> void set(Set&& design, int steps, bool jump) {
        Svf t; design(t);
        const double n[6] { t.a1, t.a2, t.a3, t.m0, t.m1, t.m2 };
        moving = false;
        for (int i = 0; i < 6; ++i) {
            *c(i) = jump ? n[i] : tgt[i];              // land exactly on the previous target first
            inc[i] = (n[i] - *c(i)) / steps; tgt[i] = n[i];
            moving = moving || inc[i] != 0;
        }
    }
    inline void step() {
        if (!moving) return;
        f.a1 += inc[0]; f.a2 += inc[1]; f.a3 += inc[2]; f.m0 += inc[3]; f.m1 += inc[4]; f.m2 += inc[5];
    }
    inline void tick(double& l, double& r) { step(); l = f.tick(0, l); r = f.tick(1, r); }
};

// Fixed length delay, two channels.
struct Delay {
    std::vector<float> buf[2];
    int len = 0, pos = 0;
    void prepare(int samples) { len = samples; for (auto& b : buf) b.assign((size_t) std::max(1, len), 0.0f); pos = 0; }
    void reset() { for (auto& b : buf) std::fill(b.begin(), b.end(), 0.0f); pos = 0; }
    inline void tick(float& l, float& r) {
        if (len == 0) return;
        std::swap(l, buf[0][(size_t) pos]);
        std::swap(r, buf[1][(size_t) pos]);
        if (++pos == len) pos = 0;
    }
};

// Linear phase halfband FIR, L = 4k+3 taps, centre c = (L-1)/2 (odd).
struct Halfband {
    int c = 0, n = 0;            // centre, number of even taps
    std::vector<float> h;        // even taps (symmetric), sum = 0.5
    void design(int L, double beta) {
        c = (L - 1) / 2; n = c + 1; h.resize((size_t) n);
        double sum = 0;
        for (int j = 0; j < n; ++j) {
            const double t = 2 * j - c, r = t / c;
            const double v = std::sin(kPi * t / 2) / (kPi * t) * bessel(beta * std::sqrt(std::max(0.0, 1 - r * r)));
            h[(size_t) j] = (float) v; sum += v;
        }
        for (auto& v : h) v = (float) (v * 0.5 / sum);
    }
    static double bessel(double x) {
        double s = 1, t = 1;
        for (int i = 1; i < 60; ++i) { t *= (x / (2 * i)) * (x / (2 * i)); s += t; }
        return s;
    }
};

struct History {
    std::vector<float> b; int n = 0, p = 0;
    void prepare(int size) { n = size; b.assign((size_t) (2 * n), 0.0f); p = 0; }
    void reset() { std::fill(b.begin(), b.end(), 0.0f); p = 0; }
    inline void push(float x) { p = (p == 0 ? n : p) - 1; b[(size_t) p] = b[(size_t) (p + n)] = x; }
    inline float at(int age) const { return b[(size_t) (p + age)]; }
    inline float dot(const float* h) const {
        const float* x = b.data() + p;
        float s[8] {};
        int i = 0;
        for (; i + 8 <= n; i += 8) for (int k = 0; k < 8; ++k) s[k] += h[i + k] * x[i + k];
        float r = 0;
        for (; i < n; ++i) r += h[i] * x[i];
        for (float v : s) r += v;
        return r;
    }
};

struct Upsampler2 {
    const Halfband* hb = nullptr; History x;
    void prepare(const Halfband& f) { hb = &f; x.prepare(f.n); }
    void reset() { x.reset(); }
    inline void tick(float in, float* out) {
        x.push(in);
        out[0] = 2.0f * x.dot(hb->h.data());
        out[1] = x.at((hb->c - 1) / 2);
    }
};

struct Downsampler2 {
    const Halfband* hb = nullptr; History e, o;
    void prepare(const Halfband& f) { hb = &f; e.prepare(f.n); o.prepare(f.n); }
    void reset() { e.reset(); o.reset(); }
    inline float tick(const float* in) {
        e.push(in[0]); o.push(in[1]);
        return e.dot(hb->h.data()) + 0.5f * o.at((hb->c + 1) / 2);
    }
};

} // namespace sl
