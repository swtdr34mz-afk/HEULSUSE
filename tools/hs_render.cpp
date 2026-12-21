/* HEULSUSE's panel as a picture, without a DAW: hs_render <out.png> [scale] [preset] */
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"
#include <juce_gui_basics/juce_gui_basics.h>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::String out = argc > 1 ? argv[1] : "panel.png";
    double scale = argc > 2 ? juce::String(argv[2]).getDoubleValue() : 1.0;
    int preset = argc > 3 ? juce::String(argv[3]).getIntValue() : 0;
    int failures = 0;
    {
        HeulsuseProcessor proc;
        proc.setCurrentProgram(preset);
        proc.uiScale = scale;
        proc.prepareToPlay(48000, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
        ed->setSize((int)std::lround(hs_ui::Panel::W * scale), (int)std::lround(hs_ui::Panel::H * scale));
        auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat png;
        if (!png.writeImageToStream(img, os)) { failures++; printf("could not write %s\n", out.toRawUTF8()); }
        /* the state comes back as it was */
        proc.setValue(hs::DARKNESS, 0.37f);
        juce::MemoryBlock mb; proc.getStateInformation(mb);
        HeulsuseProcessor other; other.setStateInformation(mb.getData(), (int)mb.getSize());
        if (std::abs(other.value(hs::DARKNESS) - 0.37f) > 0.01f || other.getCurrentProgram() != preset) { failures++; printf("FAIL: the state did not come back\n"); }
        /* a block of audio with a note: finite */
        juce::AudioBuffer<float> b(2, 512); juce::MidiBuffer m; m.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);
        for (int i = 0; i < 200; i++) { proc.processBlock(b, m); m.clear(); }
        for (int c = 0; c < 2; c++) for (int i = 0; i < 512; i++) if (!std::isfinite(b.getSample(c, i))) { failures++; c = 2; break; }
        ed.reset();
    }
    printf(failures ? "FAILED\n" : "ok\n");
    return failures ? 1 : 0;
}
