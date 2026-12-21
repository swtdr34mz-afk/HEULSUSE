/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "Heul.h"
#include "SwtdMidiLearn.h"

/* the parameters (their IDs never change after a release) */
namespace hs {
enum Param { DARKNESS, CONTEXT, WAITING, LINGER, CLOUDING, STRESS, WEIGHT, FOCUS, LOOMING, ALTITUDE, PRESET, NPARAM };
inline const char *const ID[NPARAM] = { "darkness", "context", "waiting", "linger", "clouding", "stress", "weight", "focus", "looming", "altitude", "preset" };
inline const char *const NAME[NPARAM] = { "darkness", "context", "waiting", "linger", "clouding", "stress", "weight", "focus", "looming", "altitude", "paradigm" };
}

class HeulsuseProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    swtd::MidiLearn midiLearn;              /* right click on a control, move a controller: it is that control's */
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    HeulsuseProcessor();
    ~HeulsuseProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "HEULSUSE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return heul::NPRESETS; }
    int getCurrentProgram() override { return (int)apvts.getRawParameterValue("preset")->load(); }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::RangedAudioParameter *param(int p) { return params[p]; }
    float value(int p) const { return params[p]->convertFrom0to1(params[p]->getValue()); }
    void setValue(int p, float v);

    /* what the panel shows */
    std::atomic<bool> paradigm { false };     /* armed: the next key chooses a preset */
    std::atomic<float> omen { 0.0f };          /* the lamp: how much is sounding (a flash when a note gives way) */
    std::atomic<int> held { 0 };
    std::atomic<int> notes { 0 }, lastNote { 60 };     /* every note counts one up: a drop on the window */
    double uiScale = 0.0;                      /* the window's size in this project (0: not set yet) */

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    juce::SharedResourcePointer<heul::Library> tapes;       /* (one library for all instances) */
    heul::Engine engine;
    juce::RangedAudioParameter *params[hs::NPARAM] {};
    std::vector<float> mono, right;
    int mapped[128] {};
    bool sustain = false;
    std::vector<int> sustained;
    void handle(const juce::MidiMessage &m);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeulsuseProcessor)
};
