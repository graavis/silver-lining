// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// The plugin itself: parameters, session state and the hand-over to the sound engine in src/dsp.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

static const char* const flavorNames[] { "A Warm", "B Punch", "C Shine", "D Dirt" };
static const float flavorStart[4][3] { { 60, 65, 50 }, { 45, 55, 40 }, { 55, 35, 50 }, { 55, 55, 55 } };
static const char* const knobIds[] { "clean", "heat", "air" };
static const char* const knobNames[] { "Clean", "Heat", "Air" };

class Processor : public juce::AudioProcessor {
public:
    Processor()
        : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          state(*this, nullptr, "SilverLining", layout()) {
        for (int i = 0; i < 3; ++i) knobs[i] = state.getRawParameterValue(knobIds[i]);
        flavor = state.getRawParameterValue("flavor");
        bypass = state.getRawParameterValue("bypass");
    }
    static juce::AudioProcessorValueTreeState::ParameterLayout layout() {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        for (int i = 0; i < 3; ++i)
            l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { knobIds[i], 1 }, knobNames[i],
                juce::NormalisableRange<float>(0.0f, 100.0f), flavorStart[0][i],
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return juce::String(juce::roundToInt(v)); })));
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "flavor", 1 }, "Flavor",
            juce::StringArray(flavorNames, 4), 0));
        l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { "bypass", 1 }, "Bypass", false));
        return l;
    }
    // Only a click in our window moves the knobs. Automation and session loading never pass through here,
    // so saved knob values always come back exactly.
    void chooseFlavor(int f) {
        set("flavor", (float) f);
        for (int i = 0; i < 3; ++i) set(knobIds[i], flavorStart[f][i]);
    }
    void set(const juce::String& id, float value) {
        auto* p = state.getParameter(id);
        p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(value)); p->endChangeGesture();
    }

    void push() {
        sl::Params p;
        p.clean = knobs[0]->load(); p.heat = knobs[1]->load(); p.air = knobs[2]->load();
        p.flavor = (int) std::lround(flavor->load()); p.bypass = bypass->load() > 0.5f;
        engine.setParams(p);
    }
    void prepareToPlay(double rate, int) override { push(); engine.prepare(rate); setLatencySamples(engine.latency()); }
    void reset() override { push(); engine.reset(); }
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override {
        push();
        const int ch = b.getNumChannels();
        if (ch > 0) engine.process(b.getWritePointer(0), ch > 1 ? b.getWritePointer(1) : nullptr, b.getNumSamples());
        if (ch > 0 && windowOpen.load(std::memory_order_relaxed))      // a number for the drawing, nothing else
            level.store(b.getRMSLevel(0, 0, b.getNumSamples()), std::memory_order_relaxed), blocks.fetch_add(1, std::memory_order_relaxed);
    }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        const auto o = l.getMainOutputChannelSet();
        return o == l.getMainInputChannelSet() && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
    }
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    void getStateInformation(juce::MemoryBlock& m) override {
        if (auto xml = state.copyState().createXml()) { xml->setAttribute("uiWidth", uiWidth.load()); copyXmlToBinary(*xml, m); }
    }
    void setStateInformation(const void* d, int n) override {
        if (auto xml = getXmlFromBinary(d, n))
            if (xml->hasTagName(state.state.getType())) {
                uiWidth = juce::jlimit(632, 1684, xml->getIntAttribute("uiWidth", 842));
                state.replaceState(juce::ValueTree::fromXml(*xml));
            }
    }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Silver Lining"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> level { 0 };          // latest output level, read by the window
    std::atomic<unsigned> blocks { 0 };      // tells the window whether audio is still running
    std::atomic<bool> windowOpen { false };
    std::atomic<int> uiWidth { 842 };
private:
    std::atomic<float>*knobs[3] {}, *flavor = nullptr, *bypass = nullptr;
    sl::Engine engine;
};
