// Silver Lining plugin wrapper with a deliberately plain window. The sound lives in src/dsp.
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
    }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        const auto o = l.getMainOutputChannelSet();
        return o == l.getMainInputChannelSet() && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
    }
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    void getStateInformation(juce::MemoryBlock& m) override {
        if (auto xml = state.copyState().createXml()) copyXmlToBinary(*xml, m);
    }
    void setStateInformation(const void* d, int n) override {
        if (auto xml = getXmlFromBinary(d, n))
            if (xml->hasTagName(state.state.getType())) state.replaceState(juce::ValueTree::fromXml(*xml));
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
private:
    std::atomic<float>*knobs[3] {}, *flavor = nullptr, *bypass = nullptr;
    sl::Engine engine;
};

class Editor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p), proc(p), bypassLink(p.state, "bypass", bypassButton) {
        for (int i = 0; i < 3; ++i) {
            auto& s = knob[i];
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 20);
            addAndMakeVisible(s);
            link[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, knobIds[i], s);
            label[i].setText(knobNames[i], juce::dontSendNotification);
            label[i].setJustificationType(juce::Justification::centred);
            addAndMakeVisible(label[i]);
        }
        for (int f = 0; f < 4; ++f) {
            flavorButton[f].setButtonText(flavorNames[f]);
            flavorButton[f].onClick = [this, f] { proc.chooseFlavor(f); };
            flavorButton[f].setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff42a2c8));
            addAndMakeVisible(flavorButton[f]);
        }
        bypassButton.setButtonText("Bypass");
        addAndMakeVisible(bypassButton);
        setSize(460, 260);
        startTimerHz(15);
        timerCallback();
    }
    void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xff25282d)); }
    void resized() override {
        auto r = getLocalBounds().reduced(14);
        auto top = r.removeFromTop(32);
        bypassButton.setBounds(top.removeFromRight(90));
        for (auto& b : flavorButton) b.setBounds(top.removeFromLeft(82).reduced(2));
        r.removeFromTop(12);
        const int w = r.getWidth() / 3;
        for (int i = 0; i < 3; ++i) { auto c = r.removeFromLeft(w); label[i].setBounds(c.removeFromTop(24)); knob[i].setBounds(c); }
    }
private:
    void timerCallback() override {
        const int now = (int) std::lround(proc.state.getRawParameterValue("flavor")->load());
        for (int f = 0; f < 4; ++f) flavorButton[f].setToggleState(f == now, juce::dontSendNotification);
    }
    Processor& proc;
    juce::Slider knob[3];
    juce::Label label[3];
    juce::TextButton flavorButton[4];
    juce::ToggleButton bypassButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> link[3];
    juce::AudioProcessorValueTreeState::ButtonAttachment bypassLink;
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
