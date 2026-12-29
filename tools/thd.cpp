// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Distortion of a steady tone at a realistic level: all harmonics up to 20 kHz, and the part above 7 kHz.  thd "c h a,c h a,c h a,c h a"
#include "Engine.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace sl;
int main(int, char** v) {
    const double sr = 48000; const int n = 48000, from = 48000 * 4; const char* nm[] { "Warm", "Punch", "Shine", "Dirt" };
    const char* p = v[1]; double start[4][3]; char* e; for (auto& f : start) { for (double& k : f) { k = strtod(p, &e); p = e; } if (*p == ',') ++p; }
    for (int f = 0; f < 4; ++f) for (int s = 0; s < 3; ++s) {
        printf("%-6s %-5s", nm[f], s == 0 ? "start" : s == 1 ? "50" : "100");
        for (double hz : { 100.0, 250.0, 1000.0 }) {
            Engine en; Params q; const double k = s == 1 ? 50 : 100; q.clean = s ? k : start[f][0]; q.heat = s ? k : start[f][1]; q.air = s ? k : start[f][2]; q.flavor = f; en.setParams(q); en.prepare(sr);
            std::vector<float> x((size_t) (from + n)); for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (0.28 * std::sin(2 * kPi * hz * i / sr));
            std::vector<float> y = x; en.process(x.data(), y.data(), (int) x.size());
            auto amp = [&](double h) { double a = 0, b = 0; for (int i = 0; i < n; ++i) { a += x[(size_t) (from + i)] * std::cos(2 * kPi * h * i / sr); b += x[(size_t) (from + i)] * std::sin(2 * kPi * h * i / sr); } return a * a + b * b; };
            const double a1 = amp(hz); double all = 0, top = 0; for (int h = 2; h * hz < 20000; ++h) { const double a = amp(h * hz); all += a; if (h * hz > 7000) top += a; }
            printf(" | %4.0f Hz: %5.1f %%  >7k %5.2f %%", hz, 100 * std::sqrt(all / a1), 100 * std::sqrt(top / a1));
        }
        printf("\n");
    }
}
