// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Silver Lining audio engine. prepare() allocates; process() never allocates or locks.
#pragma once
#include "Clean.h"
#include "Colour.h"
#include "Dynamics.h"
#include "Output.h"
#include "Tricks.h"

namespace sl {

struct Params { double clean = 60, heat = 65, air = 50; int flavor = Warm; bool bypass = false; };

class Engine {
public:
    void prepare(double sampleRate);
    void reset();                                       // clears history and jumps to the current parameters
    void setParams(const Params& p) { target = p; target.flavor = std::min(3, std::max(0, p.flavor)); }
    void process(float* left, float* right, int n);     // right may be null (mono)
    int latency() const { return osLatency + lim.delay; }

    struct Meters { double matchDb = 0, limiterDb = 0, mudDb = 0, harshDb = 0; };
    Meters meters() const;

private:
    static constexpr int kChunk = 32;
    void control();
    void sample(float& l, float& r, bool stereo);

    double sr = 48000;
    Params target;
    bool fresh = true;
    int pos = 0;
    double clean = 0, heat = 0, air = 0, wet = 1, wetStep = 0, widthNow = 0, widthTgt = 0, widthInc = 0, punchAmt = 0, airDrive = 0;
    double toneW[NumFlavors] {};

    Halfband hb1, hb2;
    Upsampler2 up1[2], up2[2];
    Downsampler2 dn1[2], dn2[2];
    float hold[2] {};
    int osLatency = 0;
    Delay osDelay, refDelay, subDelay, bypassDelay;

    Analyser an; Clean cl; MultiComp comp; Diffuser diffuse; Smash smash; PunchKeeper keeper; FakeSub fakeSub; Colour col; LoudnessMatch match; Limiter lim;
    GlideSvf toneLow, toneLowMid, toneMid, toneHigh, airShelf;
    Svf widthHp;
    double gLow = 0, gHigh = 0, gAir = 0;
    double envFast = 0, envSlow = 0, punch = 0, kFa = 0, kFr = 0, kSa = 0, kSr = 0, kP = 0;
};

} // namespace sl
