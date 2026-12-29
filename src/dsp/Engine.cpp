// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include <cstdint>
#if defined(__SSE2__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif

namespace sl {

// Flush denormals to zero for the duration of a block.
struct DenormalGuard {
#if defined(__SSE2__) || defined(_M_X64)
    unsigned old = _mm_getcsr();
    DenormalGuard() { _mm_setcsr(old | 0x8040); }
    ~DenormalGuard() { _mm_setcsr(old); }
#elif defined(__aarch64__) && !defined(_MSC_VER)
    uint64_t old;
    DenormalGuard() { asm volatile("mrs %0, fpcr" : "=r"(old)); const uint64_t v = old | (1ull << 24); asm volatile("msr fpcr, %0" : : "r"(v)); }
    ~DenormalGuard() { asm volatile("msr fpcr, %0" : : "r"(old)); }
#endif
};

void Engine::prepare(double sampleRate) {
    sr = sampleRate;
    hb1.design(95, 8.0); hb2.design(31, 8.0);
    for (int c = 0; c < 2; ++c) { up1[c].prepare(hb1); dn1[c].prepare(hb1); up2[c].prepare(hb2); dn2[c].prepare(hb2); }
    osLatency = (2 * hb1.c + hb2.c + 1) / 2;    // one extra 2x sample makes this a whole number
    osDelay.prepare(osLatency); refDelay.prepare(osLatency); subDelay.prepare(osLatency);
    an.prepare(sr); cl.prepare(sr); col.prepare(sr); match.prepare(sr); lim.prepare(sr);
    bypassDelay.prepare(latency());
    gLow = Svf::warp(110, sr); gHigh = Svf::warp(8000, sr); gAir = Svf::warp(10000, sr);
    widthHp.highpass(Svf::warp(5000, sr), 0.7071);
    comp.prepare(sr); smash.prepare(sr); keeper.prepare(sr); fakeSub.prepare(sr); diffuse.prepare(sr);
    auto k = [&](double t) { return 1 - std::exp(-1.0 / (t * sr)); };
    kFa = k(0.001); kFr = k(0.05); kSa = k(0.03); kSr = k(0.12); kP = k(0.0015);
    reset();
}

void Engine::reset() {
    for (int c = 0; c < 2; ++c) { up1[c].reset(); up2[c].reset(); dn1[c].reset(); dn2[c].reset(); hold[c] = 0; }
    osDelay.reset(); refDelay.reset(); subDelay.reset(); smash.reset(); keeper.reset(); fakeSub.reset(); bypassDelay.reset();
    an.reset(); cl.reset(); col.reset(target.flavor); match.reset(); lim.reset();
    for (GlideSvf* f : { &toneLow, &toneLowMid, &toneMid, &toneHigh, &airShelf }) f->reset();
    widthHp.reset(); comp.reset(); diffuse.reset();
    envFast = envSlow = punch = 0; airDrive = 0; pos = 0; fresh = true;
}

void Engine::control() {
    const bool jump = fresh;
    const double dt = kChunk / sr;
    auto glide = [&](double& v, double t) {
        t = clamp01(t);
        if (fresh || std::abs(t - v) < 1e-4) v = t; else v += (1 - std::exp(-dt / 0.03)) * (t - v);
    };
    col.endChunk(heat, airDrive);
    const double was = clean + heat + air;
    glide(clean, target.clean / 100); glide(heat, target.heat / 100); glide(air, target.air / 100);

    an.update(kChunk, sr);

    // blended flavor character
    double low = 0, lowMid = 0, lowMidF = 0, mid = 0, midF = 0, high = 0, shelf = 0, punchW = 0, airW = 0, widthW = 0, sum = 0, cp[3] {}, from = 0, bend = 0, leave = 0, cuts = 0, sm = 0, keep = 0, trim = 0, snap = 0, sub = 0;
    bool moving = clean + heat + air != was;
    for (int f = 0; f < NumFlavors; ++f) {
        const double goal = f == target.flavor ? 1 : 0;
        if (jump || std::abs(goal - toneW[f]) < 1e-4) toneW[f] = goal;
        else { toneW[f] += (1 - std::exp(-dt / 0.03)) * (goal - toneW[f]); moving = true; }
        const auto& vo = voice(f); const double w = toneW[f];
        low += w * vo.low; lowMid += w * vo.lowMid; lowMidF += w * vo.lowMidF; mid += w * vo.mid; midF += w * vo.midF; high += w * vo.high;
        shelf += w * vo.airShelf; punchW += w * vo.punch; airW += w * vo.air; widthW += w * vo.width; sum += w;
        from += w * vo.airFrom; bend += w * vo.airBend; leave += w * vo.leaveAlone; cuts += w * vo.cuts;
        sm += w * vo.smash; keep += w * vo.keep; trim += w * vo.trim; snap += w * vo.snap; sub += w * vo.sub;
        for (int i = 0; i < 3; ++i) cp[i] += w * vo.comp[i];
    }
    cl.update(an, std::pow(clean, 0.75), dt, kChunk, jump, leave, cuts);     // audible early on the knob
    match.update(kChunk, sr, clean == 0 && heat == 0 && air == 0, moving);

    const double guard = 1 - 0.45 * an.harshness;           // loosened: the top is tamed, never cancelled
    const double airEff = air * (from + bend * air) * guard;
    airDrive = 2.4 * airW * airEff;
    const double ref = match.refIn > 1e-9 ? dbToGain(std::min(9.0, std::max(-9.0, -14.0 - match.inputLufs()))) : 1.0;
    col.update(target.flavor, heat, airDrive, ref, kChunk);

    // compression follows Heat, with a smaller part from the overall character
    const double character = std::pow(0.5 * heat + 0.25 * clean + 0.25 * air, 0.72);
    const double squeeze = 0.78 * std::pow(heat, 0.8) + 0.22 * character;
    for (double& c : cp) c = std::min(1.0, c * squeeze);
    comp.update(cp, kChunk, sr, an.active);

    // hidden helpers, all off at Heat 0
    const double h = std::pow(heat, 0.8);
    smash.update(sm * h, kChunk, sr, an.active, jump);
    keeper.update(keep * std::min(1.0, 2 * h), trim * std::min(1.0, 2 * h), snap * h, kChunk, sr);
    fakeSub.update(sub * h, kChunk, jump);

    const double tone = 1.35 * character;
    toneLow.set([&](Svf& s) { s.lowShelf(gLow, 0.7071, low * tone); }, kChunk, jump);
    toneLowMid.set([&](Svf& s) { s.bell(Svf::warp(lowMidF / sum, sr), 0.7, lowMid * tone); }, kChunk, jump);
    toneMid.set([&](Svf& s) { s.bell(Svf::warp(midF / sum, sr), 0.6, mid * tone); }, kChunk, jump);
    toneHigh.set([&](Svf& s) { s.highShelf(gHigh, 0.6, high * tone); }, kChunk, jump);
    airShelf.set([&](Svf& s) { s.highShelf(gAir, 0.6, shelf * airEff); }, kChunk, jump);
    const double wide = widthW * airEff;
    widthNow = jump ? wide : widthTgt; widthTgt = wide; widthInc = (widthTgt - widthNow) / kChunk;
    punchAmt = 0.8 * heat * punchW;

    wetStep = ((target.bypass ? -1.0 : 1.0)) / (0.02 * sr);
    if (fresh) wet = target.bypass ? 0 : 1;
    fresh = false;
}

inline void Engine::sample(float& l, float& r, bool stereo) {
    if (!(std::abs(l) < 1e4f)) l = 0;     // also catches NaN and inf
    if (!(std::abs(r) < 1e4f)) r = 0;
    float dryL = l, dryR = r;
    bypassDelay.tick(dryL, dryR);

    // aligned input for loudness matching
    float refL = l, refR = r;
    refDelay.tick(refL, refR);
    double x[2] { l, r };
    an.push(x[0], x[1]);
    cl.tick(x[0], x[1]);
    const double in[2] { x[0], x[1] };
    comp.tick(x[0], x[1]);
    smash.tick(in[0], in[1], x[0], x[1]);
    keeper.tick(in[0], in[1], x[0], x[1]);
    float bass = (float) fakeSub.tick(0.5 * (in[0] + in[1])), unused = 0;
    subDelay.tick(bass, unused);

    // Punch flavor: lift attacks a little before saturation
    const double p = std::max(std::abs(x[0]), std::abs(x[1]));
    envFast += (p > envFast ? kFa : kFr) * (p - envFast);
    envSlow += (p > envSlow ? kSa : kSr) * (p - envSlow);
    punch += kP * (std::min(1.0, std::max(0.0, envFast / (envSlow + 1e-4) - 1.2)) * punchAmt - punch);
    const double pg = 1 + punch;
    float s[2] { (float) (x[0] * pg), (float) (x[1] * pg) };

    // saturation + exciter at 4x, difference signal only
    float a[2][2], b[2][4], d[2][4], e[2][2], diff[2];
    for (int c = 0; c < 2; ++c) { up1[c].tick(s[c], a[c]); up2[c].tick(a[c][0], b[c]); up2[c].tick(a[c][1], b[c] + 2); }
    for (int i = 0; i < 4; ++i) col.tick(b[0][i], b[1][i], d[0][i], d[1][i]);
    for (int c = 0; c < 2; ++c) {
        e[c][0] = dn2[c].tick(d[c]); e[c][1] = dn2[c].tick(d[c] + 2);
        const float shifted[2] { hold[c], e[c][0] }; hold[c] = e[c][1];
        diff[c] = dn1[c].tick(shifted);
    }
    osDelay.tick(s[0], s[1]);
    double y[2] { (double) s[0] + diff[0] + bass, (double) s[1] + diff[1] + bass };
    toneLow.tick(y[0], y[1]); toneLowMid.tick(y[0], y[1]); toneMid.tick(y[0], y[1]); toneHigh.tick(y[0], y[1]); airShelf.tick(y[0], y[1]);

    // width: only the side signal of the highs changes, so the mono sum stays the same
    widthNow += widthInc;
    if (stereo) {
        const double m = 0.5 * (y[0] + y[1]), sd = 0.5 * (y[0] - y[1]);
        const double add = widthNow * (2.6 * widthHp.tick(0, sd) + 0.40 * diffuse.tick(widthHp.tick(1, m)));
        y[0] += add; y[1] -= add;
    }

    match.push(refL, refR, y[0], y[1]);
    const double g = match.tick();
    float ol = (float) (y[0] * g), orr = (float) (y[1] * g);
    lim.tick(ol, orr);

    wet = clamp01(wet + wetStep);
    l = wet >= 1 ? ol : wet <= 0 ? dryL : (float) (dryL + wet * (ol - dryL));
    r = wet >= 1 ? orr : wet <= 0 ? dryR : (float) (dryR + wet * (orr - dryR));
}

void Engine::process(float* left, float* right, int n) {
    DenormalGuard guard;
    for (int i = 0; i < n; ++i) {
        if (pos == 0) control();
        float l = left[i], r = right ? right[i] : left[i];
        sample(l, r, right != nullptr);
        left[i] = l; if (right) right[i] = r;
        if (++pos == kChunk) pos = 0;
    }
}

Engine::Meters Engine::meters() const {
    Meters m;
    m.matchDb = 20 * std::log10(match.gain);
    m.limiterDb = 20 * std::log10(lim.sum / lim.N);
    m.mudDb = std::min({ cl.appD[0], cl.appD[1], cl.appD[2] });
    m.harshDb = std::min({ cl.appD[3], cl.appD[4], cl.appD[5] });
    return m;
}

} // namespace sl
