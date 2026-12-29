// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Heat (saturation) and Air (exciter). Runs at 4x. Produces only the *difference* to the clean signal,
// so with the knobs at zero the path contributes exactly nothing.
#pragma once
#include "Filters.h"

namespace sl {

enum Flavor { Warm = 0, Punch, Shine, Dirt, NumFlavors };

// Everything that makes a flavor a flavor. Tone values are dB at full character.
struct FlavorVoice {
    double driveDb, crunchDb;            // drive at Heat 100, extra drive that only arrives in the top quarter
    double blend;                        // how much of the saturated signal is mixed in (parallel)
    double preDb, smoothHz;              // treble tilt into the shaper, upper limit of the added harmonics
    double low, lowMid, lowMidF, mid, midF, high;
    double comp[3], punch;               // compression per band, attack lift
    double air, evenAir, airFreq, airShelf, width;
    double airFrom, airBend;             // knob curve of Air: a * (airFrom + airBend * a)
    double leaveAlone;                   // Clean's tonal balance ignores deviations up to this many dB
    double cuts;                         // depth of Clean's mud and harshness cuts
    double smash, keep, trim, snap, sub; // hidden helpers on Heat: parallel smash, lost attack given back,
                                         // exaggerated attack reined in, extra attack dB, fake sub
};
inline const FlavorVoice& voice(int f) {
    static const FlavorVoice v[NumFlavors] {
        // Warm: thick lows and low mids, rounded top
        { 15,  0, 0.85, -1.0, 11000,   3.8,  5.0, 340,  4.2, 2000, -1.0,  { 1.10, 1.30, 1.25 }, 0.0,  0.42, 0.75, 4000, 1.8, 1.3,  0.70, 0.30, 2.5, 0.4,  0.45, 0.9, 1.3, 0.0, 0.75 },
        // Punch: tight lows, forward mids, attacks jump out
        { 13,  0, 0.75,  0.0,  9000,   1.0, -3.0, 280,  4.0, 2300,  1.0,  { 1.00, 1.00, 0.85 }, 1.0,  0.85, 0.45, 4000, 6.0, 1.6,  0.70, 0.30, 0.0, 1.0,  0.25, 1.0, 0.0, 1.0, 0.42 },
        // Shine: bright, wide, open
        {  9,  0, 0.70,  3.0, 14000,  -1.0, -2.5, 380,  0.5, 3200,  1.3,  { 0.75, 0.80, 0.90 }, 0.2,  0.76, 0.60, 5000, 2.6, 2.6,  1.10, -0.50, 0.0, 1.0,  0.15, 0.9, 0.5, 0.0, 0.22 },
        // Dirt: dense and thick, crunch only at the very top of Heat
        {  9, 20, 0.50, -1.5,  6000,   1.0,  5.0, 480,  3.3,  950, -0.1,  { 1.00, 1.15, 1.10 }, 0.3,  0.85, 0.70, 4200, 6.5, 1.8,  0.70, 0.30, 0.0, 1.0,  0.50, 0.9, 1.3, 0.0, 0.70 },
    };
    return v[f];
}

inline float shape(int f, float x) {
    switch (f) {
        case Warm:  { constexpr float b = 0.35f, tb = 0.33637554f, k = 1.0f / (1.0f - tb * tb); return (std::tanh(x + b) - tb) * k; }
        case Punch: return std::tanh(x);
        case Shine: { constexpr float b = 0.12f, sb = 0.11914524f; const float t = x + b; return (t / std::sqrt(1.0f + t * t) - sb) * 1.0216774f; }
        default:    { constexpr float b = 0.25f, tb = 0.24491866f, k = 1.0f / (1.0f - tb * tb); return (std::tanh(x + b) - tb) * k; }
    }
}

struct Colour {
    double sr4 = 192000;
    // per flavor filters
    struct Voice {
        Svf pre, post, smooth;      // tilt before the shaper, inverse tilt after, harmonics limit
        double weight = 0, drive = 1, driveStep = 0, makeup = 1, makeupStep = 0;
        bool idle = true;
    } v[NumFlavors];
    Svf low, dc, airOut;
    GlideSvf airHp1, airHp2;
    double level = 0, accIn = 0;    // slow level of what enters the shaper
    double env = 0, envA = 0, envR = 0;
    double mix = 0, mixStep = 0, air = 0, airStep = 0, even = 0.5, weightStep = 0;
    int flavor = 0;

    void prepare(double sr) {
        sr4 = sr * 4;
        for (int f = 0; f < NumFlavors; ++f) {
            v[f].pre.highShelf(Svf::warp(3000, sr4), 0.7071, voice(f).preDb);
            v[f].smooth.lowpass(Svf::warp(voice(f).smoothHz, sr4), 0.6);
            v[f].post.highShelf(Svf::warp(3000, sr4), 0.7071, -voice(f).preDb * 0.8);
        }
        low.highpass(Svf::warp(120, sr4), 0.7071);
        dc.highpass(Svf::warp(100, sr4), 0.7071);
        airOut.highpass(Svf::warp(6500, sr4), 0.7071);
        envA = 1 - std::exp(-1.0 / (0.002 * sr4)); envR = 1 - std::exp(-1.0 / (0.05 * sr4));
        weightStep = 1.0 / (0.05 * sr4);
        reset(0);
    }
    void clearVoice(Voice& x) { x.pre.reset(); x.post.reset(); x.smooth.reset(); x.driveStep = x.makeupStep = 0; }
    void reset(int f) {
        flavor = f;
        for (int i = 0; i < NumFlavors; ++i) { clearVoice(v[i]); v[i].weight = i == f ? 1 : 0; v[i].idle = i != f; v[i].drive = 0; v[i].makeup = 1; }
        level = accIn = 0; low.reset(); dc.reset(); airHp1.reset(); airHp2.reset(); airOut.reset(); env = 0; mix = mixStep = air = airStep = 0;
        setAirFreq(voice(f).airFreq, 1, true); even = voice(f).evenAir;
    }
    void setAirFreq(double f, int steps, bool jump) {
        const double g = Svf::warp(f, sr4);
        airHp1.set([&](Svf& s) { s.highpass(g, 0.54); }, steps, jump);
        airHp2.set([&](Svf& s) { s.highpass(g, 1.31); }, steps, jump);
    }

    // Gain that restores the level the shaper takes away, for a signal of the given rms (Gaussian estimate).
    // Follows the drive instantly, so moving a knob never leaves a stale gain behind.
    static double makeupFor(int f, double drive, double rms) {
        const double s = drive * rms;
        if (s < 1e-4) return 1.0;
        double w = 0, m = 0, e = 0;
        for (int i = -8; i <= 8; ++i) {
            const double z = 0.4 * i, p = std::exp(-0.5 * z * z), y = shape(f, (float) (s * z));
            w += p; m += p * y; e += p * y * y;
        }
        m /= w; e = e / w - m * m;
        return std::min(24.0, std::max(0.7, s / std::sqrt(std::max(1e-12, e))));
    }

    // called once per control chunk of n base-rate samples. heat, airAmt 0..1; ref = level reference gain
    void update(int newFlavor, double heat, double airAmt, double ref, int n) {
        const double steps = 4.0 * n;
        if (newFlavor != flavor) {
            flavor = newFlavor;
            if (v[flavor].idle) { clearVoice(v[flavor]); v[flavor].idle = false; v[flavor].drive = 0; }
        }
        const double k = 1 - std::exp(-(n * 4.0 / sr4) / 0.35);
        const double in = accIn / (2 * steps); accIn = 0;
        if (in > 1e-7) level += k * (in - level);   // hold during silence
        const double rms = std::sqrt(level);
        double af = 0, ev = 0, ws = 0;
        for (int f = 0; f < NumFlavors; ++f) {
            auto& x = v[f];
            const double w = x.weight + 1e-9; af += w * voice(f).airFreq; ev += w * voice(f).evenAir; ws += w;
            if (x.idle) continue;
            const double top = clamp01((heat - 0.72) / 0.28);
            const double d = dbToGain(voice(f).driveDb * heat + voice(f).crunchDb * top * top) * ref;
            const double m = makeupFor(f, d, rms);
            if (x.drive <= 0) { x.drive = d; x.makeup = m; }
            x.driveStep = (d - x.drive) / steps;
            x.makeupStep = (m - x.makeup) / steps;
        }
        setAirFreq(af / ws, 4 * n, false); even = ev / ws;
        const double mt = std::min(1.0, heat * 2.5); // fades the shaper in over the first part of the knob
        mixStep = (mt - mix) / steps; airStep = (airAmt - air) / steps;
        if (mt == mix) mixStep = 0;
    }
    void endChunk(double heat, double airAmt) { mix = std::min(1.0, heat * 2.5); air = airAmt; } // remove rounding drift

    inline void tick(float inL, float inR, float& outL, float& outR) {
        double hl = 0, hr = 0;
        const double bl = low.tick(0, inL), br = low.tick(1, inR);
        accIn += bl * bl + br * br;
        for (int f = 0; f < NumFlavors; ++f) {
            auto& x = v[f];
            if (x.idle) continue;
            x.weight = f == flavor ? std::min(1.0, x.weight + weightStep) : x.weight - weightStep;
            if (x.weight <= 0) { x.weight = 0; x.idle = true; continue; }
            x.drive += x.driveStep; x.makeup += x.makeupStep;
            const double id = 1.0 / x.drive;
            const double sl = x.post.tick(0, shape(f, (float) (x.drive * x.pre.tick(0, bl))) * id);
            const double sr = x.post.tick(1, shape(f, (float) (x.drive * x.pre.tick(1, br))) * id);
            const double w = x.weight * voice(f).blend;
            hl += w * x.smooth.tick(0, x.makeup * sl - bl); hr += w * x.smooth.tick(1, x.makeup * sr - br);
        }
        mix += mixStep;
        hl = mix * dc.tick(0, hl); hr = mix * dc.tick(1, hr);

        double al = inL + hl, ar = inR + hr;
        airHp1.tick(al, ar); airHp2.tick(al, ar);
        const double p = std::max(std::abs(al), std::abs(ar));
        env += (p > env ? envA : envR) * (p - env);
        const double ie = 1.0 / (1.5 * env + 1e-6);
        air += airStep;
        const double g = 0.9 * air * env;   // air can exceed 1 at the top of the knob
        hl += airOut.tick(0, excite(al * ie)) * g;
        hr += airOut.tick(1, excite(ar * ie)) * g;
        outL = (float) hl; outR = (float) hr;
    }
    inline double excite(double u) const {
        const double t = u / std::sqrt(1 + u * u);
        return even * t * t + (1 - even) * (u - t);  // new harmonics only: 2nd-type and 3rd-type parts
    }
};

} // namespace sl
