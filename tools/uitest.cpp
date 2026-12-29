// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Draws the window in many states and checks its behaviour.  uitest <folder for pictures>
#include "../src/plugin/Processor.h"
#include "../src/plugin/Editor.h"
#include <cstdio>
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
static int bad = 0; static void check(bool ok, const char* what) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", what); bad += ! ok; }
template <typename T> static T* findChild(juce::Component& c, const juce::String& title) { for (auto* k : c.getChildren()) { if (auto* t = dynamic_cast<T*>(k)) if (t->getTitle() == title) return t; if (auto* d = findChild<T>(*k, title)) return d; } return nullptr; }
int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui; Processor p; p.prepareToPlay(48000, 512); std::unique_ptr<Editor> e(dynamic_cast<Editor*>(p.createEditor())); double now = 1;
    auto run = [&](double s) { for (int i = 0; i < s * 60; ++i) e->frame(now += 1 / 60.0); };
    auto shot = [&](const juce::String& name, float scale = 2.0f) { if (argc < 2) return; juce::File o(juce::File(argv[1]).getChildFile(name + ".png")); o.deleteFile(); juce::FileOutputStream s(o); juce::PNGImageFormat().writeImageToStream(e->createComponentSnapshot(e->getLocalBounds(), true, scale), s); };
    auto val = [&](int i) { return p.state.getRawParameterValue(knobIds[i])->load(); };
    auto level = [&](float l) { for (int i = 0; i < 40; ++i) { p.level = l; ++p.blocks; run(0.034); } };
    const char* names[] { "Warm", "Punch", "Shine", "Dirt" }; bool start = true;
    for (int f : { 1, 2, 3, 0 }) { findChild<juce::Button>(*e, juce::String(names[f]) + " flavor")->onClick(); for (int i = 0; i < 3; ++i) start = start && std::abs(val(i) - flavorStart[f][i]) < 1e-3f; run(0.12); if (f == 1) shot("mid-change"); run(1); level(0.2f); shot(juce::String(names[f]).toLowerCase()); }
    check(start, "clicking a flavor sets its start values");
    for (float v : { 0.0f, 100.0f }) { for (auto* id : knobIds) p.set(id, v); run(1); level(v > 0 ? 0.3f : 0.0f); shot(v > 0 ? "all-100" : "all-0"); }
    p.chooseFlavor(2); p.set("bypass", 1); run(1); shot("bypassed"); p.set("bypass", 0); run(1);
    // mouse, keys, automation
    auto* clean = findChild<juce::Slider>(*e, "Clean"); auto* heat = findChild<juce::Slider>(*e, "Heat"); auto src = juce::Desktop::getInstance().getMainMouseSource();
    auto ev = [&](juce::Component* c, float x, float y, int mods, int clicks = 1) { return juce::MouseEvent(src, { x, y }, juce::ModifierKeys(mods), 1, 0, 0, 0, 0, c, c, juce::Time::getCurrentTime(), { x, y }, juce::Time::getCurrentTime(), clicks, false); };
    const int L = juce::ModifierKeys::leftButtonModifier, S = L | juce::ModifierKeys::shiftModifier;
    p.set("clean", 20); clean->mouseDown(ev(clean, 100, 100, L)); clean->mouseDrag(ev(clean, 100, 10, L)); check(std::abs(val(0) - 70) < 0.1f, "90 px up is half the range"); clean->mouseDrag(ev(clean, 82, 10, L)); check(std::abs(val(0) - 60) < 0.1f, "left lowers"); clean->mouseDrag(ev(clean, 82, 28, S)); check(std::abs(val(0) - 58.8f) < 0.1f, "shift is fine"); clean->mouseUp(ev(clean, 82, 28, L));
    clean->mouseDoubleClick(ev(clean, 82, 28, L, 2)); check(std::abs(val(0) - flavorStart[2][0]) < 1e-3f, "double-click resets to the flavor's start value");
    clean->keyPressed(juce::KeyPress(juce::KeyPress::upKey)); check(std::abs(val(0) - flavorStart[2][0] - 1) < 1e-3f, "arrow key steps by 1");
    juce::MouseWheelDetails w {}; w.deltaY = 0.1f; clean->mouseWheelMove(ev(clean, 100, 100, 0), w); check(val(0) > flavorStart[2][0] + 3, "scroll wheel works");
    p.set("heat", 80); run(1); check(std::abs(e->scene().k[1] - 0.8f) < 0.01f, "automation moves the shape");
    e->setVisible(true);
    auto at = [&](float x, float y) { auto* c = e->getComponentAt(juce::Point<int>((int) x, (int) y)); return c ? c->getTitle() : juce::String(); };
    check(at(326, 246) == "Clean" && at(455, 280) == "Heat" && at(570, 252) == "Air" && ! (at(200, 130) == "Clean"), "round hit areas, topmost shape wins");
    p.level = 0; run(0.1); level(0); const float calm = e->scene().level; level(0.3f); if (systemReducesMotion()) check(calm == 0 && e->scene().level == 0, "stands still, because this computer asks for less motion"); else check(calm < 0.01f && e->scene().level > 0.6f, "follows the level and rests in silence"); run(3); check(e->scene().level < 0.01f, "rests when the host stops");
    // on the desktop the display drives the clock, so this comes after everything that uses the simulated one
    e->setTopLeftPosition(40, 60); e->addToDesktop(0); e->setVisible(true); juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
    bool named = true; for (auto* n : { "Clean", "Heat", "Air" }) { auto* s = findChild<juce::Slider>(*e, n); named = named && s->getAccessibilityHandler() && s->getAccessibilityHandler()->getTitle() == n; } check(named && heat != nullptr, "controls have accessible names");
    e->removeFromDesktop();
    // size is kept with the session
    e->setSize(1263, 780); run(0.2); if (argc > 1) shot("large", 1.0f); juce::MemoryBlock m; p.getStateInformation(m); e.reset(); Processor q; q.setStateInformation(m.getData(), (int) m.getSize()); e.reset(dynamic_cast<Editor*>(q.createEditor())); check(e->getWidth() == 1263 && e->getHeight() == 780, "window size comes back with the session"); e->setSize(632, 390); now += 1; if (argc > 1) shot("small", 1.0f); e.reset();
    for (int i = 0; i < 60; ++i) { std::unique_ptr<Editor> x(dynamic_cast<Editor*>(p.createEditor())); x->frame(1); x->frame(1.1); x->createComponentSnapshot(x->getLocalBounds()); } check(true, "opened and closed 60 times");
    // update notice
    check(findChild<juce::Button>(*std::unique_ptr<Editor>(dynamic_cast<Editor*>(p.createEditor())), "Download version 0.5.0") == nullptr, "no notice normally");
   #if ! JUCE_WINDOWS
    for (auto* v : { "0.5.0", "10.12.3" }) {
        setenv("SILVERLINING_FAKE_UPDATE", v, 1); e.reset(dynamic_cast<Editor*>(p.createEditor())); auto* get = findChild<juce::Button>(*e, juce::String("Download version ") + v); auto* hide = findChild<juce::Button>(*e, juce::String("Hide the notice about version ") + v);
        const bool there = get != nullptr && hide != nullptr; const int right = there ? hide->getParentComponent()->getRight() : 999; printf("  notice %s ends at x %d\n", v, right); check(there && right < 250, "notice is there and clear of the presets");
        run(0.5); for (int f = 0; f < 4; ++f) { p.chooseFlavor(f); run(0.6); level(0.2f); if (f == 2 || v[0] == '0') shot(juce::String("notice-") + v + "-" + juce::String(names[f])); }
        p.set("bypass", 1); run(0.6); if (v[0] == '0') shot("notice-bypassed"); p.set("bypass", 0); run(0.6); if (there) { auto* box = hide->getParentComponent(); hide->onClick(); e->frame(now += 1); check(! box->isVisible() && (e->scene().blob > 0 || systemReducesMotion()), "x hides the text at once"); run(0.5); check(e->scene().blob == 0, "and the blob shrinks away"); } e.reset();
    }
    unsetenv("SILVERLINING_FAKE_UPDATE");
   #endif
    // drawing cost
    e.reset(dynamic_cast<Editor*>(p.createEditor())); juce::Image pic(juce::Image::ARGB, 1684, 1040, true); const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < 90; ++i) { p.level = 0.2f; ++p.blocks; e->frame(now += 1 / 30.0); juce::Graphics g(pic); g.addTransform(juce::AffineTransform::scale(2)); e->paintEntireComponent(g, true); }
    printf("  drawing one full Retina frame: %.2f ms\n", (juce::Time::getMillisecondCounterHiRes() - t0) / 90); e.reset();
    printf("window: %d failed\n", bad); return bad;
}
