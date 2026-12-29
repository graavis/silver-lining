// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Draws the three living shapes: true multiply overprint on white, halo, bubbles and film grain.
// Works on plain pixels, so it looks the same on every platform.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace look {

constexpr float W = 842, H = 520;
struct Disc { float x, y, r, grow; };
constexpr Disc disc[3] { { 326, 246, 100, 44 }, { 500, 294, 62, 27 }, { 607, 252, 42, 14 } };
inline float radius(int i, float v) { return disc[i].r + disc[i].grow * v; }
inline const juce::Rectangle<float> stageArea { 120, 40, 606, 412 };      // everything that moves lies in here

inline const juce::Rectangle<float> blobArea { 8, 404, 254, 116 };        // the update notice's blob, only while it shows
inline const juce::Colour text { 0xff3b3a4a }, off { 0xffd5d4dc };
inline const juce::Colour colours[3][4] {
    { juce::Colour(0xffffe08a), juce::Colour(0xffffb8d2), juce::Colour(0xffb2ebcf), juce::Colour(0xffffcaa1) },
    { juce::Colour(0xffffb3a7), juce::Colour(0xffffc78f), juce::Colour(0xffa8dcf8), juce::Colour(0xffc6dba2) },
    { juce::Colour(0xffa9d8f7), juce::Colour(0xffcbbaf7), juce::Colour(0xfff4c3e6), juce::Colour(0xffabc4f0) },
};
struct Rgb { float r = 255, g = 255, b = 255; };

struct Scene {
    float k[3] { 0.5f, 0.5f, 0.5f };   // knob values 0..1
    float weight[4] { 1, 0, 0, 0 };    // flavor crossfade
    float level = 0, time = 0, bypass = 0;
    int grain = 0;
    float blob = 0, blobWider = 0;     // update notice: size 0..1, extra width for long version numbers
    Rgb colour(int shape, bool greyed = true) const {
        Rgb c { 0, 0, 0 };
        for (int f = 0; f < 4; ++f) { const auto q = colours[shape][f]; c.r += weight[f] * q.getRed(); c.g += weight[f] * q.getGreen(); c.b += weight[f] * q.getBlue(); }
        if (greyed) {   // bypassed: down to 12% saturation
            const float y = 0.299f * c.r + 0.587f * c.g + 0.114f * c.b, s = 1 - 0.88f * bypass;
            c = { y + s * (c.r - y), y + s * (c.g - y), y + s * (c.b - y) };
        }
        return c;
    }
};

class Renderer {
public:
    // Redraws the moving part, or the whole picture when the grain has moved. Returns the finished image.
    const juce::Image& draw(const Scene& s, float pixelScale, bool everything) {
        const int w = juce::roundToInt(W * pixelScale), h = juce::roundToInt(H * pixelScale);
        const bool blob = s.blob > 0;
        if (image.isNull() || blob != withBlob || w != image.getWidth() || h != image.getHeight()) {
            scale = pixelScale; withBlob = blob;
            image = juce::Image(juce::Image::ARGB, w, h, false);
            area = ((blob ? stageArea.getUnion(blobArea) : stageArea) * scale).getSmallestIntegerContainer().getIntersection({ w, h });
            work.assign((size_t) (area.getWidth() * area.getHeight() * 4), 255);
            makeGrain();
            everything = true;
        }
        std::fill(work.begin(), work.end(), (uint8_t) 255);
        shapes(s); notice(s);
        composite(s.grain, everything);
        return image;
    }

private:
    using Px = juce::PixelARGB;
    juce::Image image; juce::Rectangle<int> area; float scale = 1; bool withBlob = false;
    std::vector<uint8_t> work;                // moving part before grain, 4 bytes per pixel
    static constexpr int G = 512;
    std::vector<uint8_t> grainMul, grainAdd;  // G x G x 4

    static void order(Rgb c, uint8_t* o, uint8_t alpha) {
        o[Px::indexR] = (uint8_t) juce::roundToInt(c.r); o[Px::indexG] = (uint8_t) juce::roundToInt(c.g); o[Px::indexB] = (uint8_t) juce::roundToInt(c.b); o[Px::indexA] = alpha;
    }
    static inline uint8_t div255(unsigned v) { v += 128; return (uint8_t) ((v + (v >> 8)) >> 8); }

    void makeGrain() {
        // white speckle over 46% of the cells, faint purple-grey over 26%, in cells of 0.75 design pixels
        grainMul.resize(G * G * 4); grainAdd.resize(G * G * 4);
        juce::Random rnd(20260);
        const float cell = juce::jmax(1.0f, 0.75f * scale); const int n = (int) std::ceil(G / cell) + 1;
        std::vector<float> white((size_t) (n * n)), dark((size_t) (n * n));
        for (auto& v : white) v = rnd.nextFloat() < 0.46f ? rnd.nextFloat() * 0.84f : 0.0f;
        for (auto& v : dark) v = rnd.nextFloat() < 0.26f ? rnd.nextFloat() * 0.18f : 0.0f;
        for (int y = 0; y < G; ++y) for (int x = 0; x < G; ++x) {
            const size_t c = (size_t) ((int) (y / cell) * n + (int) (x / cell)), p = (size_t) ((y * G + x) * 4);
            const float a = white[c], d = dark[c], m = (1 - a) * (1 - d) * 255;
            order({ m, m, m }, &grainMul[p], 255);
            order({ 255 * a * (1 - d) + 90 * d, 255 * a * (1 - d) + 80 * d, 255 * a * (1 - d) + 120 * d }, &grainAdd[p], 0);
            for (size_t i = p; i < p + 4; ++i) grainAdd[i] = (uint8_t) juce::jmin((int) grainAdd[i], 255 - grainMul[i]);   // so the sum never overflows
        }
    }

    template <typename Fn> juce::Path blob(float cx, float cy, int points, Fn&& radiusAt) const {
        juce::Path p; p.preallocateSpace(points * 3 + 8);
        for (int i = 0; i < points; ++i) {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) points, r = radiusAt(a);
            const juce::Point<float> q { (cx + r * std::cos(a)) * scale - (float) area.getX(), (cy + r * std::sin(a)) * scale - (float) area.getY() };
            if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
        }
        p.closeSubPath(); return p;
    }

    // Visits only the covered spans of a shape. Multiply: pixel * (1 - coverage * dark). Normal: blend towards the colour.
    struct Spans {
        uint8_t* base; int width; uint8_t col[4], dark[4]; bool multiply; uint8_t* line = nullptr;
        void setEdgeTableYPos(int y) { line = base + (size_t) (y * width) * 4; }
        void handleEdgeTablePixel(int x, int cov) { handleEdgeTableLine(x, 1, cov); }
        void handleEdgeTablePixelFull(int x) { handleEdgeTableLine(x, 1, 255); }
        void handleEdgeTableLineFull(int x, int n) { handleEdgeTableLine(x, n, 255); }
        void handleEdgeTableLine(int x, int n, int cov) {
            uint8_t mul[4], add[4];
            for (int i = 0; i < 4; ++i) { mul[i] = (uint8_t) (255 - (multiply ? div255((unsigned) (cov * dark[i])) : cov)); add[i] = multiply ? 0 : juce::jmin(div255((unsigned) (cov * col[i])), (uint8_t) (255 - mul[i])); }
            uint8_t* d = line + 4 * x;
            for (int k = 0; k < n; ++k, d += 4) for (int i = 0; i < 4; ++i) d[i] = (uint8_t) (div255((unsigned) d[i] * mul[i]) + add[i]);
        }
    };
    void stamp(const juce::Path& p, Rgb c, float alpha, bool multiply) {
        const juce::Rectangle<int> whole { area.getWidth(), area.getHeight() };
        const auto box = p.getBounds().getSmallestIntegerContainer().expanded(1).getIntersection(whole);
        if (box.isEmpty() || alpha <= 0) return;
        Spans sp { work.data(), area.getWidth(), {}, {}, multiply }; order(c, sp.col, 255);
        for (int i = 0; i < 4; ++i) sp.dark[i] = (uint8_t) juce::roundToInt((255 - sp.col[i]) * alpha);
        juce::EdgeTable(box, p, {}).iterate(sp);
    }

    void shapes(const Scene& s) {
        const float t = s.time, lv = s.level;
        auto wob = [t](float a) { return 0.5f * std::sin(2 * a + 0.7f * t) + 0.35f * std::sin(3 * a - 0.9f * t); };
        {
            const float k = s.k[0], R = radius(0, k), loose = 12 * (1 - k); const auto c = s.colour(0); const auto& q = disc[0];
            const auto body = blob(q.x, q.y, 220, [&](float a) { return R + 2 * lv + loose * wob(a); });
            stamp(body, c, 1, true);
            const float extra[3] { 34, 21, 13 }, alpha[3] { 0.16f, 0.28f, 0.40f };
            for (int i = 0; i < 3; ++i) {     // a ring: the outline with the body cut out
                auto ring = blob(q.x, q.y, 220, [&](float a) { return R + extra[i] * (0.75f + 0.5f * lv) + loose * wob(a); });
                ring.addPath(body); ring.setUsingNonZeroWinding(false); stamp(ring, c, alpha[i] * (0.35f + 0.65f * k), true);
            }
        }
        {
            const float k = s.k[1], R = radius(1, k); const auto& q = disc[1];
            stamp(blob(q.x, q.y, 320, [&](float a) { return R + 2 * lv + (3 + 11 * k) * std::cos(8 * a + 0.25f * t) * (0.75f + 0.35f * lv); }), s.colour(1), 1, true);
        }
        {
            const float k = s.k[2], R = radius(2, k); const auto c = s.colour(2); const auto& q = disc[2];
            stamp(blob(q.x, q.y, 160, [&](float) { return R + 1.5f * lv; }), c, 1, true);
            juce::Path dots;
            auto frac = [](float v) { return v - std::floor(v); };
            for (int i = 0; i < 13; ++i) {
                const float z = frac(0.618034f * (float) i), seen = juce::jlimit(0.0f, 1.0f, k * 14 - (float) i);
                const float a = 2.39996f * (float) i + t * (0.1f + 0.08f * z), far = R + 13 + 30 * z + 3 * std::sin(1.3f * t + (float) i);
                const float size = (2.5f + 5.5f * frac(0.381966f * (float) i)) * seen * (0.85f + 0.3f * lv);
                if (size > 0.05f) dots.addEllipse(((q.x + far * std::cos(a) - size) * scale) - (float) area.getX(), ((q.y + far * std::sin(a) - size) * scale) - (float) area.getY(), 2 * size * scale, 2 * size * scale);
            }
            stamp(dots, c, 1, false);
        }
    }

    void notice(const Scene& s) {
        if (s.blob <= 0) return;
        const float t = s.time, z = s.blob, cx = 123 + 0.5f * s.blobWider, half = 97 + 0.5f * s.blobWider;
        auto soft = [](float v) { return std::copysign(std::pow(std::abs(v), 0.79f), v); };
        for (const auto& [e, alpha] : { std::pair { 8.0f, 0.20f }, std::pair { 0.0f, 0.50f } }) {
            juce::Path p;
            for (int i = 0; i < 200; ++i) {
                const float a = juce::MathConstants<float>::twoPi * (float) i / 200, c = std::cos(a), n = std::sin(a);
                const float w = 5.5f * (0.5f * std::sin(2 * a + 0.7f * t + 4) + 0.35f * std::sin(3 * a - 0.9f * t + 8)) + 1.2f * s.level + e;
                const juce::Point<float> q { (cx + (half * soft(c) + w * c) * z) * scale - (float) area.getX(), (462 + (40 * soft(n) + w * n) * z) * scale - (float) area.getY() };
                if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
            }
            p.closeSubPath(); stamp(p, s.colour(2), alpha * juce::jmin(1.0f, 1.5f * z), true);
        }
    }

    void composite(int grainStep, bool everything) {
        juce::Random r(grainStep * 7919 + 13); const int ox = r.nextInt(G), oy = r.nextInt(G);
        const auto box = everything ? image.getBounds() : area;
        juce::Image::BitmapData out(image, box.getX(), box.getY(), box.getWidth(), box.getHeight(), juce::Image::BitmapData::writeOnly);
        for (int y = box.getY(); y < box.getBottom(); ++y) {
            uint8_t* d = out.getLinePointer(y - box.getY());
            const bool inside = y >= area.getY() && y < area.getBottom();
            row(d, box.getX(), inside ? area.getX() : box.getRight(), y, ox, oy, nullptr);
            if (inside) {
                row(d + 4 * (area.getX() - box.getX()), area.getX(), area.getRight(), y, ox, oy, &work[(size_t) ((y - area.getY()) * area.getWidth() * 4)]);
                row(d + 4 * (area.getRight() - box.getX()), area.getRight(), box.getRight(), y, ox, oy, nullptr);
            }
        }
    }
    void row(uint8_t* d, int x0, int x1, int y, int ox, int oy, const uint8_t* src) const {
        const size_t line = (size_t) ((y + oy) % G) * G * 4;
        for (int x = x0; x < x1;) {
            const int gx = (x + ox) % G, n = juce::jmin(G - gx, x1 - x) * 4;
            const uint8_t* m = &grainMul[line + (size_t) gx * 4]; const uint8_t* a = &grainAdd[line + (size_t) gx * 4];
            if (src != nullptr) { for (int i = 0; i < n; ++i) d[i] = (uint8_t) (div255((unsigned) src[i] * m[i]) + a[i]); src += n; }
            else for (int i = 0; i < n; ++i) d[i] = (uint8_t) (m[i] + a[i]);
            d += n; x += n / 4;
        }
    }
};

} // namespace look
