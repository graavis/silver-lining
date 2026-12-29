// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// The window: three shapes that are the knobs, four flavor pills and a bypass button.
#pragma once
#include "Processor.h"
#include "Stage.h"
#include "Updates.h"
#include "SilverLiningAssets.h"
#if JUCE_MAC
 #include <objc/message.h>
 #include <objc/runtime.h>
#elif JUCE_WINDOWS
 // declared here because windows.h defines everyday words such as "small" as macros
 extern "C" __declspec(dllimport) int __stdcall SystemParametersInfoW(unsigned, unsigned, void*, unsigned);
#endif

inline bool systemReducesMotion() {
#if JUCE_MAC
    auto send = [](auto target, const char* name) { return ((id (*)(decltype(target), SEL)) objc_msgSend)(target, sel_registerName(name)); };
    if (auto cls = objc_getClass("NSWorkspace"))
        if (auto ws = send((id) cls, "sharedWorkspace"))
            return ((BOOL (*)(id, SEL)) objc_msgSend)(ws, sel_registerName("accessibilityDisplayShouldReduceMotion"));
    return false;
#elif JUCE_WINDOWS
    int on = 1; return SystemParametersInfoW(0x1042 /* SPI_GETCLIENTAREAANIMATION */, 0, &on, 0) && ! on;
#else
    return false;
#endif
}

// Unbounded, weight 500. Sizes are CSS pixels.
struct Type {
    juce::Typeface::Ptr face;
    Type() {
        auto base = juce::Typeface::createSystemTypefaceFor(SilverLiningAssets::Unbounded_ttf, SilverLiningAssets::Unbounded_ttfSize);
        const juce::FontVariableSetting weight[] { { juce::FontFeatureTag("wght"), 500.0f } };
        if (base != nullptr) face = base->cloneWithVariableSettings(weight);
        if (face == nullptr) face = base;
    }
    juce::Font font(float px, float spacingEm = 0) const {
        juce::Font f(juce::FontOptions(face).withPointHeight(px));
        if (spacingEm != 0) f.setExtraKerningFactor(spacingEm * px / f.getHeight());
        return f;
    }
    // text with its baseline at y; anchor 0 = left edge at x, 0.5 = centred on x
    float draw(juce::Graphics& g, const juce::String& s, float px, float x, float y, float anchor, float spacingEm = 0) const {
        juce::GlyphArrangement a; a.addLineOfText(font(px, spacingEm), s, 0, 0);
        const auto box = a.getBoundingBox(0, -1, false);
        a.draw(g, juce::AffineTransform::translation(x - anchor * box.getWidth() - (anchor > 0 ? box.getX() : 0), y));
        return box.getWidth();
    }
    float width(const juce::String& s, float px, float spacingEm = 0) const { juce::GlyphArrangement a; a.addLineOfText(font(px, spacingEm), s, 0, 0); return a.getBoundingBox(0, -1, false).getWidth(); }
};

inline juce::Colour toColour(look::Rgb c, float alpha = 1) { return juce::Colour((juce::uint8) c.r, (juce::uint8) c.g, (juce::uint8) c.b).withAlpha(alpha); }

class Editor : public juce::AudioProcessorEditor {
    // quiet resize handle: three small dots
    struct Corner : juce::LookAndFeel_V4 {
        void drawCornerResizer(juce::Graphics& g, int w, int h, bool over, bool dragging) override {
            g.setColour(look::text.withAlpha(over || dragging ? 0.6f : 0.25f)); const float s = (float) juce::jmin(w, h) / 16.0f;
            for (auto q : { juce::Point<float>(11, 5), juce::Point<float>(11, 11), juce::Point<float>(5, 11) }) g.fillEllipse((q.x - 1.3f) * s, (q.y - 1.3f) * s, 2.6f * s, 2.6f * s);
        }
    };
    // ---- the picture
    struct StageView : juce::Component {
        look::Scene scene; look::Renderer renderer; bool dirty = true, dirtyAll = true; float lastScale = 0;
        StageView() { setOpaque(true); setInterceptsMouseClicks(false, false); setAccessible(false); }
        void paint(juce::Graphics& g) override {
            const float s = juce::jlimit(0.5f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
            const bool all = dirtyAll || std::abs(s - lastScale) > 1e-4f;
            const auto& img = renderer.draw(scene, s, all);
            dirty = dirtyAll = false; lastScale = s;
            g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);   // pixels already match the screen
            g.drawImageTransformed(img, juce::AffineTransform::scale(look::W / (float) img.getWidth(), look::H / (float) img.getHeight()));
        }
        void refresh(bool all) { dirty = true; dirtyAll = dirtyAll || all; if (all) repaint(); else { repaint(look::stageArea.getSmallestIntegerContainer()); if (scene.blob > 0) repaint(look::blobArea.getSmallestIntegerContainer()); } }
    };

    // ---- a shape that is a knob
    struct Knob : juce::Slider {
        Editor& ed; int index; float drag = 0, lastX = 0, lastY = 0; bool ring = false;
        std::unique_ptr<juce::Slider::ScopedDragNotification> gesture;
        Knob(Editor& e, int i) : ed(e), index(i) {
            setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
            setTitle(knobNames[i]); setName(knobNames[i]); setHelpText("Drag up or right to raise, down or left to lower. Double-click for the flavor's own setting.");
            setWantsKeyboardFocus(true); setMouseCursor(juce::MouseCursor::PointingHandCursor); setRepaintsOnMouseActivity(false);
        }
        float shown() const { return ed.stage.scene.k[index]; }
        bool hitTest(int x, int y) override {
            const float dx = (float) x + 0.5f - (float) getWidth() * 0.5f, dy = (float) y + 0.5f - (float) getHeight() * 0.5f, r = look::radius(index, shown());
            return dx * dx + dy * dy <= r * r;
        }
        void mouseDown(const juce::MouseEvent& e) override {
            if (! e.mods.isLeftButtonDown()) return;
            lastX = e.position.x; lastY = e.position.y; drag = (float) getValue(); ring = false;
            gesture = std::make_unique<juce::Slider::ScopedDragNotification>(*this);
        }
        void mouseDrag(const juce::MouseEvent& e) override {
            if (gesture == nullptr) return;
            const float moved = (e.position.x - lastX) - (e.position.y - lastY); lastX = e.position.x; lastY = e.position.y;
            drag = juce::jlimit(0.0f, 100.0f, drag + moved * (100.0f / 180.0f) * (e.mods.isShiftDown() ? 0.12f : 1.0f));
            setValue(drag, juce::sendNotificationSync);
        }
        void mouseUp(const juce::MouseEvent&) override { gesture.reset(); }
        void mouseDoubleClick(const juce::MouseEvent&) override { change(flavorStart[ed.flavor()][index]); drag = (float) getValue(); }
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override {
            const float d = (std::abs(w.deltaX) > std::abs(w.deltaY) ? -w.deltaX : w.deltaY) * (w.isReversed ? -1.0f : 1.0f);
            if (d != 0 && gesture == nullptr) change((float) getValue() + d * 40.0f);
        }
        bool keyPressed(const juce::KeyPress& k) override {
            const float step = k.getModifiers().isShiftDown() ? 10.0f : 1.0f; const int c = k.getKeyCode();
            if (c == juce::KeyPress::upKey || c == juce::KeyPress::rightKey) return change((float) getValue() + step), true;
            if (c == juce::KeyPress::downKey || c == juce::KeyPress::leftKey) return change((float) getValue() - step), true;
            if (c == juce::KeyPress::homeKey) return change(0), true;
            if (c == juce::KeyPress::endKey) return change(100), true;
            return false;
        }
        void change(float v) { const juce::Slider::ScopedDragNotification g(*this); setValue(juce::jlimit(0.0f, 100.0f, v), juce::sendNotificationSync); }
        void focusGained(FocusChangeType t) override { ring = t == focusChangedByTabKey; repaint(); }
        void focusLost(FocusChangeType) override { ring = false; repaint(); }
        void paint(juce::Graphics& g) override {
            static const float big[] { 58, 38, 25 }, small[] { 19, 16, 13 };
            const float cx = (float) getWidth() * 0.5f, cy = (float) getHeight() * 0.5f, cap = 0.70f, a = big[index], b = small[index], gap = 0.85f * b;
            const float top = cy - 0.5f * (cap * a + gap + cap * b);
            g.setColour(look::text);
            ed.type.draw(g, juce::String(juce::roundToInt(getValue())), a, cx, top + cap * a, 0.5f, -0.04f);
            ed.type.draw(g, knobNames[index], b, cx, top + cap * a + gap + cap * b, 0.5f);
            if (ring) { const float r = look::radius(index, shown()) - 5; g.setColour(look::text.withAlpha(0.55f)); g.drawEllipse(cx - r, cy - r, 2 * r, 2 * r, 2); }
        }
    };

    // ---- flavor pill
    struct Pill : juce::Button {
        Editor& ed; int index; float open = 0;
        Pill(Editor& e, int i) : juce::Button(flavorNames[i]), ed(e), index(i) {
            setTitle(juce::String(flavorNames[i]).substring(2) + " flavor"); setRadioGroupId(1, juce::dontSendNotification); setMouseCursor(juce::MouseCursor::PointingHandCursor);
            onClick = [this] { ed.proc.chooseFlavor(index); };
        }
        void paintButton(juce::Graphics& g, bool over, bool down) override {
            const auto r = getLocalBounds().toFloat(); const float on = juce::jlimit(0.0f, 1.0f, open);
            g.setColour(look::colours[0][index].withAlpha(0.5f + 0.5f * on + (over && on < 0.5f ? 0.15f : 0.0f)).darker(down ? 0.05f : 0.0f));
            g.fillRoundedRectangle(r, 24);
            const juce::String letter = juce::String(flavorNames[index]).substring(0, 1), name = juce::String(flavorNames[index]).substring(2);
            const float lw = ed.type.width(letter, 22), nw = ed.type.width(name, 14), gap = 7, x = r.getCentreX() - 0.5f * (lw + on * (gap + nw)), y = r.getCentreY() + 0.35f * 22;
            g.setColour(look::text); ed.type.draw(g, letter, 22, x, y, 0);
            if (on > 0.02f) { g.saveState(); g.reduceClipRegion(getLocalBounds()); g.setColour(look::text.withAlpha(on * on)); ed.type.draw(g, name, 14, x + lw + gap, y - 0.35f * 8, 0); g.restoreState(); }
            if (hasKeyboardFocus(true) && ed.tabbing) { g.setColour(look::text.withAlpha(0.55f)); g.drawRoundedRectangle(r.reduced(3), 21, 2); }
        }
        bool hitTest(int x, int y) override { juce::Path p; p.addRoundedRectangle(getLocalBounds().toFloat(), 24); return p.contains((float) x, (float) y); }
        void focusGained(FocusChangeType t) override { ed.tabbing = t == focusChangedByTabKey; juce::Button::focusGained(t); }
    };

    struct Bypass : juce::Button {
        Editor& ed;
        explicit Bypass(Editor& e) : juce::Button("Bypass"), ed(e) { setTitle("Bypass"); setClickingTogglesState(true); setMouseCursor(juce::MouseCursor::PointingHandCursor); }
        void paintButton(juce::Graphics& g, bool over, bool down) override {
            const auto r = getLocalBounds().toFloat(); const auto on = toColour(ed.stage.scene.colour(1, false));
            g.setColour(on.interpolatedWith(look::off, ed.stage.scene.bypass).darker(down ? 0.08f : over ? 0.03f : 0.0f)); g.fillEllipse(r);
            // power symbol in a 22 px box (24 unit grid)
            const float u = 22.0f / 24.0f; juce::Path p; p.startNewSubPath(12, 3); p.lineTo(12, 11);
            const float gapAngle = 0.72f; p.addCentredArc(12, 13, 8, 8, 0, gapAngle, juce::MathConstants<float>::twoPi - gapAngle, true);
            g.setColour(look::text);
            g.strokePath(p, juce::PathStrokeType(2.6f / u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation(-12, -12).scaled(u).translated(r.getCentreX(), r.getCentreY()));
            if (hasKeyboardFocus(true) && ed.tabbing) { g.setColour(look::text.withAlpha(0.55f)); g.drawEllipse(r.reduced(3), 2); }
        }
        bool hitTest(int x, int y) override { const float d = (float) getWidth() * 0.5f, a = (float) x + 0.5f - d, b = (float) y + 0.5f - d; return a * a + b * b <= d * d; }
        void focusGained(FocusChangeType t) override { ed.tabbing = t == focusChangedByTabKey; juce::Button::focusGained(t); }
    };

    // ---- "new version" notice, lower left. Two lines of text and a button to hide it.
    struct Notice : juce::Component {
        static constexpr float tight = -0.03f; float px = 14;
        struct Link : juce::Button {
            Editor& ed; const float& px; Link(Editor& e, const float& size) : juce::Button("Download"), ed(e), px(size) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
            void paintButton(juce::Graphics& g, bool over, bool down) override {
                g.setColour(look::text.withAlpha(down ? 0.6f : over ? 0.8f : 1.0f));
                const float base = 12 + 0.35f * px, w = ed.type.draw(g, "Download", px, 0, base, 0, tight); g.fillRect(0.0f, base + 4, w, 2.0f);
                if (hasKeyboardFocus(true) && ed.tabbing) { g.setColour(look::text.withAlpha(0.55f)); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 4, 1); }
            }
            void focusGained(FocusChangeType t) override { ed.tabbing = t == focusChangedByTabKey; juce::Button::focusGained(t); }
        };
        struct Close : juce::Button {
            Editor& ed; explicit Close(Editor& e) : juce::Button("Hide"), ed(e) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
            void paintButton(juce::Graphics& g, bool over, bool down) override {
                const auto c = getLocalBounds().toFloat().getCentre(); const float r = 12, a = 0.5f * 9 - 1.1f;
                g.setColour(juce::Colour(0xffff6f6f).darker(down ? 0.12f : over ? 0.05f : 0.0f)); g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
                juce::Path p; p.startNewSubPath(c.x - a, c.y - a); p.lineTo(c.x + a, c.y + a); p.startNewSubPath(c.x + a, c.y - a); p.lineTo(c.x - a, c.y + a);
                g.setColour(look::text); g.strokePath(p, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                if (hasKeyboardFocus(true) && ed.tabbing) { g.setColour(look::text.withAlpha(0.55f)); g.drawEllipse(getLocalBounds().toFloat().reduced(0.75f), 1.5f); }
            }
            void focusGained(FocusChangeType t) override { ed.tabbing = t == focusChangedByTabKey; juce::Button::focusGained(t); }
        };
        Editor& ed; Link link; Close close; juce::String version;
        explicit Notice(Editor& e) : ed(e), link(e, px), close(e) {
            setInterceptsMouseClicks(false, true); addAndMakeVisible(link); addAndMakeVisible(close);
            link.onClick = [this] { ed.updates->openPage(); }; close.onClick = [this] { ed.updates->dismiss(); };
        }
        void show(const juce::String& v) {
            version = v; setVisible(v.isNotEmpty()); if (v.isEmpty()) return;
            // the blob may grow to about x 258; past that the text shrinks
            constexpr float room = 95, most = 22; px = 14; const float full = ed.type.width(v + " is out", px, tight); if (full > room + most) px *= (room + most) / full;
            ed.stage.scene.blobWider = juce::jlimit(0.0f, most, full - room);
            const int a = (int) std::ceil(ed.type.width(v + " is out", px, tight)), b = (int) std::ceil(ed.type.width("Download", px, tight)), w = juce::jmax(a, b);
            setBounds(55, 438, w + 8 + 32, 48); link.setBounds(0, 24, b, 24); close.setBounds(w + 8, 8, 32, 32);
            setTitle("Version " + v + " is out"); link.setTitle("Download version " + v); close.setTitle("Hide the notice about version " + v); repaint();
        }
        void paint(juce::Graphics& g) override { g.setColour(look::text); ed.type.draw(g, version + " is out", px, 0, 12 + 0.35f * px, 0, tight); }
    };

    struct Title : juce::Component {
        Editor& ed; explicit Title(Editor& e) : ed(e) { setInterceptsMouseClicks(false, false); setTitle("Silver Lining");
            getProperties().set("fontLicence", juce::String::fromUTF8(SilverLiningAssets::OFL_txt, SilverLiningAssets::OFL_txtSize)); }   // the licence travels with the font
        void paint(juce::Graphics& g) override { g.setColour(look::text); ed.type.draw(g, "Silver Lining", 27, 0, 24 + 0.35f * 27, 0, -0.05f); }
    };

public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p), proc(p) {
        setOpaque(true); addAndMakeVisible(root); root.setInterceptsMouseClicks(false, true); root.setBounds(0, 0, (int) look::W, (int) look::H);
        root.addAndMakeVisible(stage); stage.setBounds(root.getLocalBounds());
        root.addAndMakeVisible(title); title.setBounds(55, 34, 400, 48); title.setBufferedToImage(true);
        for (int i = 0; i < 3; ++i) {
            auto& k = knob[i]; root.addAndMakeVisible(k); k.setBufferedToImage(true); const int r = (int) std::ceil(look::disc[i].r + look::disc[i].grow) + 1;
            k.setBounds((int) look::disc[i].x - r, (int) look::disc[i].y - r, 2 * r, 2 * r);
            link[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, knobIds[i], k);
            stage.scene.k[i] = (float) k.getValue() / 100;
        }
        for (auto& b : pill) root.addAndMakeVisible(b);
        root.addAndMakeVisible(bypass); bypass.setBounds(739, 34, 48, 48);
        bypassLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state, "bypass", bypass);
        root.addChildComponent(notice); updates->windowOpened(); showNotice();
        const int f = flavor(); for (int i = 0; i < 4; ++i) { stage.scene.weight[i] = i == f ? 1.0f : 0.0f; pill[i].open = i == f ? 1.0f : 0.0f; pill[i].setToggleState(i == f, juce::dontSendNotification); }
        shownFlavor = f; stage.scene.bypass = bypass.getToggleState() ? 1.0f : 0.0f; layoutPills();
        reduced = systemReducesMotion();
        const int w = p.uiWidth.load();      // read first: setting the limits below already resizes the window
        setLookAndFeel(&corner); getConstrainer()->setFixedAspectRatio(look::W / look::H); setResizable(true, true); setResizeLimits(632, 390, 1684, 1040);
        setSize(w, juce::roundToInt((float) w * look::H / look::W));
        proc.windowOpen = true;
        vblank = juce::VBlankAttachment(this, [this](double now) { frame(now); });
    }
    ~Editor() override { vblank = {}; proc.windowOpen = false; setLookAndFeel(nullptr); }

    void paint(juce::Graphics& g) override { g.fillAll(juce::Colours::white); }
    void resized() override {
        root.setTransform(juce::AffineTransform::scale((float) getWidth() / look::W, (float) getHeight() / look::H));
        proc.uiWidth = getWidth(); stage.refresh(true);
    }
    int flavor() const { return juce::jlimit(0, 3, (int) std::lround(proc.state.getRawParameterValue("flavor")->load())); }

    // One step of the animation. Called by the display while the window is on screen (and by tests).
    void frame(double now) {
        const bool lively = busy > 0 || knob[0].gesture || knob[1].gesture || knob[2].gesture;
        const double since = now - lastFrame;
        if (lastFrame > 0 && since < (lively ? 1 / 62.0 : 1 / 31.5)) return;    // about 60 while something is changing, 30 otherwise
        const float dt = lastFrame > 0 ? (float) juce::jmin(0.1, since) : 0.0f; lastFrame = now;
        if (now - lastCheck > 2) { reduced = systemReducesMotion(); lastCheck = now; }
        if (updates->change != seenChange) showNotice();
        auto& s = stage.scene; bool changed = false;
        auto approach = [&](float& v, float goal, float time) { if (v == goal) return; v = reduced ? goal : v + (goal - v) * (1 - std::exp(-dt / time)); if (std::abs(goal - v) < 0.0008f) v = goal; changed = true; };

        for (int i = 0; i < 3; ++i) approach(s.k[i], (float) knob[i].getValue() / 100, 0.045f);
        const int f = flavor();
        if (f != shownFlavor) { shownFlavor = f; ease = 0; for (int i = 0; i < 4; ++i) { fromOpen[i] = pill[i].open; fromWeight[i] = s.weight[i]; pill[i].setToggleState(i == f, juce::dontSendNotification); } }
        if (ease < 1) {
            ease = reduced ? 1.0f : juce::jmin(1.0f, ease + dt / 0.35f); const float e = bezier(ease), c = ease * ease * (3 - 2 * ease);
            for (int i = 0; i < 4; ++i) { const float goal = i == f ? 1.0f : 0.0f; pill[i].open = fromOpen[i] + (goal - fromOpen[i]) * (ease >= 1 ? 1 : e); s.weight[i] = fromWeight[i] + (goal - fromWeight[i]) * c; pill[i].repaint(); }
            layoutPills(); bypass.repaint(); changed = true;
        }
        const float was = s.bypass; approach(s.bypass, bypass.getToggleState() ? 1.0f : 0.0f, 0.09f); if (was != s.bypass) bypass.repaint();
        const float want = notice.isVisible() ? 1.0f : 0.0f;
        if (blobAt != want) { blobAt = reduced ? want : juce::jlimit(0.0f, 1.0f, blobAt + (want > blobAt ? dt : -dt) / 0.3f); s.blob = blobAt * blobAt * (3 - 2 * blobAt); stage.refresh(true); changed = true; }
        busy = changed ? 6 : juce::jmax(0, busy - 1);

        // real output level: quick up, calm down, and to rest when the host stops sending audio
        const unsigned n = proc.blocks.load(std::memory_order_relaxed); if (n != lastBlocks) { lastBlocks = n; quiet = 0; } else quiet += dt;
        const float db = juce::Decibels::gainToDecibels(quiet > 0.15f ? 0.0f : proc.level.load(std::memory_order_relaxed), -100.0f), goal = reduced ? 0.0f : juce::jlimit(0.0f, 1.0f, (db + 42) / 34);
        s.level += (goal - s.level) * (1 - std::exp(-dt / (goal > s.level ? 0.045f : 0.28f)));
        if (reduced) { s.level = 0; if (changed) stage.refresh(false); return; }
        s.time += dt; if (s.time > 6283.185f) s.time = 0;
        grainClock += dt; const bool grain = grainClock > 1 / 9.0f; if (grain) { grainClock = 0; ++s.grain; }
        stage.refresh(grain);
    }
    look::Scene& scene() { return stage.scene; }

private:
    void showNotice() { seenChange = updates->change; notice.show(updates->notice()); }
    static float bezier(float x) { // cubic-bezier(.3, 1.3, .5, 1)
        float t = x; for (int i = 0; i < 8; ++i) { const float u = 1 - t, v = 3 * u * u * t * 0.3f + 3 * u * t * t * 0.5f + t * t * t - x, d = 3 * u * u * 0.3f + 6 * u * t * 0.2f + 3 * t * t * 0.5f; if (std::abs(d) < 1e-5f) break; t = juce::jlimit(0.0f, 1.0f, t - v / d); }
        const float u = 1 - t; return 3 * u * u * t * 1.3f + 3 * u * t * t + t * t * t;
    }
    void layoutPills() {
        float x = 274; for (auto& p : pill) { const float w = 48 + 78 * p.open; const int a = juce::roundToInt(x), b = juce::roundToInt(x + w); p.setBounds(a, 438, b - a, 48); x += w + 8; }
    }

    Corner corner; Processor& proc; Type type; juce::Component root; StageView stage; Title title { *this };
    Knob knob[3] { { *this, 0 }, { *this, 1 }, { *this, 2 } };
    Pill pill[4] { { *this, 0 }, { *this, 1 }, { *this, 2 }, { *this, 3 } }; Bypass bypass { *this };
    juce::SharedResourcePointer<updates::Checker> updates; Notice notice { *this }; int seenChange = 0; float blobAt = 0;   // one checker for all windows in this host
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> link[3];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassLink;
    bool reduced = false, tabbing = false; int shownFlavor = 0, busy = 0; unsigned lastBlocks = 0;
    float ease = 1, fromOpen[4] {}, fromWeight[4] {}, grainClock = 0, quiet = 1; double lastFrame = 0, lastCheck = 0;
    juce::VBlankAttachment vblank;
};
