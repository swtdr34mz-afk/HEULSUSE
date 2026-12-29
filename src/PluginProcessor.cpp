/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace hs;

juce::AudioProcessorValueTreeState::ParameterLayout HeulsuseProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto knob = [&](int p, float def) {
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { ID[p], 1 }, NAME[p], juce::NormalisableRange<float>(0.0f, 1.0f), def));
    };
    knob(SINK, 0.0f); knob(WOBBLE, 0.0f); knob(ARRIVE, 0.0f); knob(STAY, 0.3f);
    knob(REVERB, 0.0f); knob(CHORUS, 0.0f); knob(DST, 0.0f); knob(DROWN, 0.0f);
    knob(CLOSER, 0.8f);
    l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { ID[OCTAVE], 1 }, NAME[OCTAVE], -3, 3, 0));
    juce::StringArray names;
    for (int i = 0; i < heul::NPRESETS; i++) names.add(heul::PRESETS[i].name);
    l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { ID[PRESET], 1 }, NAME[PRESET], names, 0));
    l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { ID[DEEP], 1 }, NAME[DEEP], true));
    knob(GAIN, 0.0f); knob(VOL, 0.5f);
    return l;
}

HeulsuseProcessor::HeulsuseProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "HEULSUSE", layout())
{
    for (int p = 0; p < NPARAM; p++) params[p] = apvts.getParameter(ID[p]);
}

bool HeulsuseProcessor::isBusesLayoutSupported(const BusesLayout &l) const
{
    auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo();
}

void HeulsuseProcessor::prepareToPlay(double sr, int block)
{
    engine.c.preset = (int)std::lround(value(PRESET));
    engine.c.deep = value(DEEP) > 0.5f ? 1.0f : 0.0f;
    engine.prepare((float)sr, *tapes);
    mono.assign((size_t)juce::jmax(block, 512), 0.0f);
    right.assign((size_t)juce::jmax(block, 512), 0.0f);
    for (int i = 0; i < 128; i++) mapped[i] = i;
}

void HeulsuseProcessor::setValue(int p, float v)
{
    auto *pr = params[p];
    pr->setValueNotifyingHost(pr->convertTo0to1(v));
}

void HeulsuseProcessor::setCurrentProgram(int index)
{
    setValue(PRESET, (float)juce::jlimit(0, heul::NPRESETS - 1, index));
}
const juce::String HeulsuseProcessor::getProgramName(int index)
{
    return index >= 0 && index < heul::NPRESETS ? heul::PRESETS[index].name : "";
}

void HeulsuseProcessor::handle(const juce::MidiMessage &m)
{
    if (m.isNoteOn()) {
        int n = m.getNoteNumber();
        if (mood.load()) {
            /* MOOD held: the key chooses the preset, twelve keys for twelve of them, the same in every octave */
            static_assert(heul::NPRESETS == 12, "MOOD: a preset for every key of an octave");
            auto *pr = params[PRESET];
            float v = pr->convertTo0to1((float)(n % heul::NPRESETS));
            juce::MessageManager::callAsync([pr, v] { pr->setValueNotifyingHost(v); });
            mood = false;
            return;
        }
        int live = engine.sounding();
        int alt = (int)std::lround(value(OCTAVE));
        int sn = juce::jlimit(0, 127, n + 12 * alt);       /* OCTAVE: octaves */
        mapped[n & 127] = sn;
        engine.noteOn(sn, m.getFloatVelocity());
        lastNote = sn; notes++;
        if (live >= heul::MAX_NOTES) pulse = 1.0f;          /* a note gave way: the lamp flickers */
        sustained.erase(std::remove(sustained.begin(), sustained.end(), sn), sustained.end());
    } else if (m.isNoteOff()) {
        int sn = mapped[m.getNoteNumber() & 127];
        if (sustain) sustained.push_back(sn);
        else engine.noteOff(sn);
    } else if (m.isPitchWheel()) {
        engine.c.bend = juce::jlimit(-1.0f, 1.0f, ((float)m.getPitchWheelValue() - 8192.0f) / 8192.0f);
    } else if (m.isSustainPedalOn()) {
        sustain = true;
    } else if (m.isSustainPedalOff() || m.isResetAllControllers()) {
        sustain = false;
        for (int n : sustained) engine.noteOff(n);
        sustained.clear();
    } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
        engine.allOff(); sustained.clear();
    }
}

void HeulsuseProcessor::processBlock(juce::AudioBuffer<float> &buf, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    auto &c = engine.c;
    c.sink = value(SINK); c.wobble = value(WOBBLE); c.arrive = value(ARRIVE); c.stay = value(STAY);
    c.reverb = value(REVERB); c.chorus = value(CHORUS); c.dst = value(DST); c.drown = value(DROWN);
    c.gain = value(GAIN); c.vol = value(VOL);
    c.closer = value(CLOSER); c.preset = (int)std::lround(value(PRESET)); c.deep = value(DEEP) > 0.5f ? 1.0f : 0.0f;
    if ((int)mono.size() < n) mono.assign((size_t)n, 0.0f);
    if ((int)right.size() < n) right.assign((size_t)n, 0.0f);
    int pos = 0;
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) { engine.render(mono.data() + pos, right.data() + pos, at - pos); pos = at; }
        const auto msg = meta.getMessage();
        if (!midiLearn.handle(msg, *this)) handle(msg);
    }
    if (isNonRealtime()) engine.load(true);
    if (pos < n) engine.render(mono.data() + pos, right.data() + pos, n - pos);
    if (buf.getNumChannels() >= 2) { buf.copyFrom(0, 0, mono.data(), n); buf.copyFrom(1, 0, right.data(), n); }
    else { for (int i = 0; i < n; i++) mono[(size_t)i] = 0.5f * (mono[(size_t)i] + right[(size_t)i]); buf.copyFrom(0, 0, mono.data(), n); }
    for (int ch = 2; ch < buf.getNumChannels(); ch++) buf.clear(ch, 0, n);
    float o = pulse.load();
    float lvl = juce::jlimit(0.0f, 1.0f, (float)engine.sounding() / (float)heul::MAX_NOTES);
    pulse = o > lvl ? o * 0.85f : lvl;
    held = engine.sounding();
}

juce::AudioProcessorEditor *HeulsuseProcessor::createEditor() { return new HeulsuseEditor(*this); }

void HeulsuseProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    auto st = apvts.copyState();
    st.setProperty("uiScale", uiScale, nullptr);
    st.setProperty("players", heul::NPRESETS, nullptr);         /* (from 2.0 on: which list of presets this is) */
    midiLearn.save(st, *this);
    if (auto xml = st.createXml()) copyXmlToBinary(*xml, dest);
}
void HeulsuseProcessor::setStateInformation(const void *data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) {
            auto t = juce::ValueTree::fromXml(*xml);
            uiScale = (double)t.getProperty("uiScale", 0.0);
            if (!t.hasProperty("players"))          /* a project of version 1.0: 19 presets then, the nearest one now */
                for (auto c : t) if (c.getProperty("id").toString() == ID[PRESET]) c.setProperty("value", (float)heul::presetOf10((int)std::lround((double)c.getProperty("value"))), nullptr);
            midiLearn.load(t, *this);
            apvts.replaceState(t);
        }
}

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new HeulsuseProcessor(); }
