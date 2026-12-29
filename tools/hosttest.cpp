// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Loads the finished plugin like a DAW does.  hosttest <AudioUnit|VST3> <path or identifier>
#include <juce_audio_utils/juce_audio_utils.h>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <thread>
using Inst = juce::AudioPluginInstance;
static int fails = 0;
static void check(bool ok, const juce::String& what) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); if (!ok) ++fails; }
static juce::AudioProcessorParameter* par(Inst& p, const char* name) { for (auto* q : p.getParameters()) if (q->getName(64) == name) return q; return nullptr; }
static juce::AudioBuffer<float> music(double sr, double secs) {
    juce::AudioBuffer<float> b(2, (int) (sr * secs)); juce::Random r(3); double lp = 0;
    for (int i = 0; i < b.getNumSamples(); ++i) { const double t = i / sr, p = std::fmod(t, 0.5); lp += 0.05 * ((r.nextDouble() * 2 - 1) - lp);
        const double x = 0.4 * std::exp(-p * 9) * std::sin(320 * p) + 0.4 * lp + 0.1 * std::sin(2 * 3.14159265 * 440 * t);
        b.setSample(0, i, (float) x); b.setSample(1, i, (float) (x * 0.8 + 0.02 * std::sin(9000 * t))); }
    return b;
}
static juce::AudioBuffer<float> run(Inst& p, const juce::AudioBuffer<float>& in, int block) {
    juce::AudioBuffer<float> out; out.makeCopyOf(in); juce::MidiBuffer m;
    for (int i = 0; i < in.getNumSamples(); i += block) { const int n = juce::jmin(block, in.getNumSamples() - i);
        float* c[2] { out.getWritePointer(0, i), out.getWritePointer(1, i) }; juce::AudioBuffer<float> v(c, 2, n); p.processBlock(v, m); }
    return out;
}
static double diff(const juce::AudioBuffer<float>& o, const juce::AudioBuffer<float>& in, int lat, int from) {
    double d = 0; for (int c = 0; c < 2; ++c) for (int i = juce::jmax(from, lat); i < o.getNumSamples(); ++i) d = juce::jmax(d, (double) std::abs(o.getSample(c, i) - in.getSample(c, i - lat))); return 20 * std::log10(d + 1e-20);
}
static const char* const knobTitle[] { "Clean", "Heat", "Air" };
bool captureWindow(void* nativeView, const char* pngPath);   // capture.mm
struct Win : juce::DocumentWindow { Win() : DocumentWindow("Silver Lining test", juce::Colours::white, 0) { setUsingNativeTitleBar(true); } };
static double threadSeconds() {      // processor time of this thread; not measured on Windows
   #if JUCE_WINDOWS
    return 0;
   #else
    timespec ts; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts); return (double) ts.tv_sec + (double) ts.tv_nsec * 1e-9;
   #endif
}
static double cpuSeconds() { return (double) clock() / CLOCKS_PER_SEC; }

// Opens the real plugin window, takes pictures in every state, measures what the window costs, then opens and closes it repeatedly.
static int window(Inst& p, const juce::File& folder) {
    auto loop = [](int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); };
    std::atomic<bool> stop { false }; std::atomic<float> loud { 1 }; std::atomic<double> audioCpu { 0 };
    std::thread audio([&] { const auto in = music(48000, 4); int at = 0; juce::MidiBuffer m; auto next = std::chrono::steady_clock::now(); while (! stop) { juce::AudioBuffer<float> b(2, 512); for (int c = 0; c < 2; ++c) b.copyFrom(c, 0, in, c, at, 512); b.applyGain(loud); at = (at + 512) % (in.getNumSamples() - 512); p.processBlock(b, m); audioCpu = threadSeconds(); next += std::chrono::microseconds(10667); std::this_thread::sleep_until(next); } });
    struct Use { double audio, rest; };
    auto usage = [&](int ms) { const double a = cpuSeconds(), b = audioCpu, t = juce::Time::getMillisecondCounterHiRes(); loop(ms); const double s = (juce::Time::getMillisecondCounterHiRes() - t) / 1000, x = audioCpu - b; return Use { 100 * x / s, 100 * (cpuSeconds() - a - x) / s }; };
    loop(500); const auto closed = usage(4000); loud = 0; loop(1500); const auto closedSilent = usage(3000); loud = 1;
    Win w; w.setContentOwned(p.createEditorIfNeeded(), true); w.setTopLeftPosition(60, 60); w.setVisible(true); loop(800);
    const auto open = usage(4000); loud = 0; loop(1500); const auto silent = usage(3000); loud = 1;
    printf("  %% of one core      audio thread   everything else\n");
    printf("  closed, playing      %5.1f          %5.1f\n  closed, silent       %5.1f          %5.1f\n  open, playing        %5.1f          %5.1f\n  open, silent         %5.1f          %5.1f\n", closed.audio, closed.rest, closedSilent.audio, closedSilent.rest, open.audio, open.rest, silent.audio, silent.rest);
    check(open.rest - closed.rest < 25, "window stays light");
    const float start[4][3] { { 60, 65, 50 }, { 45, 55, 40 }, { 55, 35, 50 }, { 55, 55, 55 } }; const char* nm[] { "a-warm", "b-punch", "c-shine", "d-dirt" }; bool shots = true;
    auto set = [&](int f, const float* v, float byp) { par(p, "Flavor")->setValue((float) f / 3); for (int i = 0; i < 3; ++i) par(p, knobTitle[i])->setValue(v[i] / 100); par(p, "Bypass")->setValue(byp); loop(1200); };
    auto snap = [&](const juce::String& n) { shots = captureWindow(w.getWindowHandle(), folder.getChildFile(n + ".png").getFullPathName().toRawUTF8()) && shots; };
    for (int f = 0; f < 4; ++f) { set(f, start[f], 0); snap(nm[f]); }
    const float zero[3] { 0, 0, 0 }, full[3] { 100, 100, 100 }; set(0, zero, 0); snap("knobs-0"); set(0, full, 0); snap("knobs-100"); set(1, start[1], 1); snap("bypassed"); set(0, start[0], 0);
    check(shots, "pictures of the real window"); w.clearContentComponent();
    for (int i = 0; i < 25; ++i) { w.setContentOwned(p.createEditorIfNeeded(), true); loop(40); w.clearContentComponent(); loop(5); } check(p.getActiveEditor() == nullptr, "opened and closed 25 times while playing");
    stop = true; audio.join(); return fails;
}
int main(int argc, char** argv) {
    if (argc < 3) return 2;
    juce::ScopedJuceInitialiser_GUI gui; juce::AudioPluginFormatManager fm; juce::addDefaultFormatsToManager(fm);
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* f : fm.getFormats()) if (f->getName() == argv[1]) f->findAllTypesForFile(found, juce::String::fromUTF8(argv[2]));
    check(found.size() == 1, "found in " + juce::String(argv[1])); if (found.isEmpty()) return 1;
    printf("  name '%s', maker '%s', version %s\n", found[0]->name.toRawUTF8(), found[0]->manufacturerName.toRawUTF8(), found[0]->version.toRawUTF8());
    auto make = [&](double sr) { juce::String err; auto p = fm.createPluginInstance(*found[0], sr, 512, err); if (!p) printf("  %s\n", err.toRawUTF8()); else p->prepareToPlay(sr, 512); return p; };
    if (argc == 5 && juce::String(argv[3]) == "--render") {   // audio through the plugin, to compare versions bit by bit
        juce::File f(juce::String::fromUTF8(argv[4])); f.deleteFile(); juce::FileOutputStream out(f);
        for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int fl = 0; fl < 4; ++fl) { auto p = make(sr); const float v[] { 0.6f, 0.55f + 0.1f * (float) fl, 0.5f }; for (int i = 0; i < 3; ++i) par(*p, knobTitle[i])->setValue(v[i]); par(*p, "Flavor")->setValue((float) fl / 3.0f);
            const auto in = music(sr, 4); juce::MessageManager::getInstance()->runDispatchLoopUntil(60); run(*p, in.getNumSamples() > 0 ? music(sr, 0.1) : in, 512); p->prepareToPlay(sr, 512); auto o = run(*p, in, 512); for (int c = 0; c < 2; ++c) out.write(o.getReadPointer(c), sizeof(float) * (size_t) o.getNumSamples()); }
        return 0;
    }
    if (argc == 5 && juce::String(argv[3]) == "--sizes") {    // the real window at 75, 100 and 200 %
        auto p = make(48000); Win w; auto* e = p->createEditorIfNeeded(); w.setContentOwned(e, true); w.setTopLeftPosition(20, 40); w.setVisible(true); bool ok = true;
        for (int width : { 632, 842, 1684 }) { e->setSize(width, juce::roundToInt(width * 520.0 / 842)); juce::MessageManager::getInstance()->runDispatchLoopUntil(500); ok = captureWindow(w.getWindowHandle(), juce::File(juce::String::fromUTF8(argv[4])).getChildFile("size-" + juce::String(width) + ".png").getFullPathName().toRawUTF8()) && ok; }
        check(ok, "pictures at three sizes"); w.clearContentComponent(); return fails;
    }
    if (argc == 5 && juce::String(argv[3]) == "--window") return window(*make(48000), juce::File(juce::String::fromUTF8(argv[4])));
    // --save FILE / --load FILE: carry a session from one plugin version to the next
    if (argc == 5) {
        const char* ids[] { "Clean", "Heat", "Air", "Flavor" }; const float v[] { 0.37f, 0.81f, 0.123f, 1.0f / 3.0f }; const juce::File f(juce::String::fromUTF8(argv[4])); auto p = make(48000); if (!p) return 1; juce::MemoryBlock m;
        const auto in = music(48000, 0.2);
        if (juce::String(argv[3]) == "--save") { for (int i = 0; i < 4; ++i) par(*p, ids[i])->setValue(v[i]); run(*p, in, 512); juce::MessageManager::getInstance()->runDispatchLoopUntil(150); p->getStateInformation(m); f.replaceWithData(m.getData(), m.getSize()); return 0; }
        f.loadFileAsData(m); p->setStateInformation(m.getData(), (int) m.getSize()); juce::MessageManager::getInstance()->runDispatchLoopUntil(150); run(*p, in, 512);
        double w = 0; for (int i = 0; i < 4; ++i) w = juce::jmax(w, (double) std::abs(par(*p, ids[i])->getValue() - v[i])); check(m.getSize() > 0 && w < 1e-6, "opens a session saved by the older version, largest error " + juce::String(w, 9)); return fails;
    }
    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        auto p = make(sr); if (!p) return 1; const auto in = music(sr, 4); const int lat = p->getLatencySamples(), from = (int) sr;
        const int want = sr < 45000 ? 120 : sr < 50000 ? 126 : 198; check(lat == want, juce::String(sr) + " Hz latency reported " + juce::String(lat));
        auto o = run(*p, in, 512); check(o.getMagnitude(0, o.getNumSamples()) <= 0.8913f && diff(o, in, lat, from) > -60, "processes audio, stays under the ceiling");
        par(*p, "Bypass")->setValue(1); run(*p, in, 512); // settle
        p->reset(); o = run(*p, in, 333); check(diff(o, in, lat, from) < -140, "bypass nulls: " + juce::String(diff(o, in, lat, from), 0) + " dB");
        par(*p, "Bypass")->setValue(0); for (auto* k : { "Clean", "Heat", "Air" }) par(*p, k)->setValue(0);
        run(*p, in, 512); p->reset(); o = run(*p, in, 64); check(diff(o, in, lat, from) < -120, "knobs at 0 null: " + juce::String(diff(o, in, lat, from), 0) + " dB"); }
    // session save and reload: odd knob values together with a flavor whose starting points differ
    auto a = make(48000), b = make(48000); const char* ids[] { "Clean", "Heat", "Air", "Flavor", "Bypass" };
    const float vals[2][5] { { 0.1234567f, 0.7654321f, 0.0314159f, 1.0f, 0 }, { 0.99f, 0.01f, 0.5f, 2.0f / 3.0f, 1 } };
    for (auto& v : vals) {
        for (int i = 0; i < 5; ++i) par(*a, ids[i])->setValue(v[i]);
        const auto in = music(48000, 0.2); run(*a, in, 512); juce::MessageManager::getInstance()->runDispatchLoopUntil(150);
        juce::MemoryBlock m; a->getStateInformation(m); b->setStateInformation(m.getData(), (int) m.getSize()); juce::MessageManager::getInstance()->runDispatchLoopUntil(150); run(*b, in, 512);
        double worst = 0; for (int i = 0; i < 5; ++i) worst = juce::jmax(worst, (double) std::abs(par(*b, ids[i])->getValue() - v[i]));
        check(worst < 1e-6, "save and reload, largest parameter error " + juce::String(worst, 9)); }
    // automating the flavor must leave the knobs alone
    const float h = par(*b, "Heat")->getValue(); par(*b, "Flavor")->setValue(1.0f); run(*b, music(48000, 0.2), 512); juce::MessageManager::getInstance()->runDispatchLoopUntil(150);
    check(std::abs(par(*b, "Heat")->getValue() - h) < 1e-6, "automated flavor change keeps knob values");
    { std::unique_ptr<juce::AudioProcessorEditor> e(b->createEditorIfNeeded()); check(e != nullptr && e->getWidth() > 100, "window opens"); }
    printf("  %d failed\n", fails); return fails ? 1 : 0;
}
