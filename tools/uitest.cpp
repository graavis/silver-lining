// Draws the window to a PNG and checks that flavor buttons set the knobs.  uitest out.png
#include "../src/plugin/Plugin.cpp"
#include <cstdio>
int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui; Processor p; p.prepareToPlay(48000, 512); int bad = 0;
    std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
    for (int f : { 3, 0, 2, 1 }) {
        for (auto* c : e->getChildren()) if (auto* b = dynamic_cast<juce::TextButton*>(c)) if (b->getButtonText() == flavorNames[f]) b->onClick();
        for (int i = 0; i < 3; ++i) if (std::abs(p.state.getRawParameterValue(knobIds[i])->load() - flavorStart[f][i]) > 1e-4f) ++bad;
        if ((int) p.state.getRawParameterValue("flavor")->load() != f) ++bad;
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
    if (argc > 1) { juce::File o(argv[1]); o.deleteFile(); juce::FileOutputStream s(o); juce::PNGImageFormat().writeImageToStream(e->createComponentSnapshot(e->getLocalBounds(), true, 2.0f), s); }
    printf("flavor buttons: %d wrong values\n", bad); return bad;
}
