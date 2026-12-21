/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
#pragma once
#include "PluginProcessor.h"
#include "SwtdHelp.h"
#include <memory>

namespace hs_ui {

struct Fonts {
    juce::Typeface::Ptr bold, regular;
    static Fonts &get();
    static void release();
    juce::Font label(float h) const;
    juce::Font heavy(float h) const;
};
/* the fonts and the materials' pictures: kept while an editor is open, freed with the last one */
struct UiResources { ~UiResources(); };

class Panel;

class Control : public juce::Component
{
public:
    Control(Panel &p, int param);
    float value() const;
    void setValue(float v);
    int param;
protected:
    Panel &panel;
    bool hostMenu(const juce::MouseEvent &e);
    void begin(); void end();
    float startV = 0;
    bool menuClick = false;
};

class Knob : public Control
{
public:
    Knob(Panel &p, int param, juce::uint32 variant);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    static constexpr float D = 60.0f;
private:
    juce::uint32 variant;
};

class Fader : public Control         /* LOOMING: pulled towards you (down) is louder */
{
public:
    Fader(Panel &p, int param) : Control(p, param) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    static constexpr float TRAVEL = 150.0f;
};

class Arrow : public juce::Component  /* ALTITUDE: one of the two triangles */
{
public:
    Arrow(Panel &p, int dir) : panel(p), dir(dir) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    bool down = false;
private:
    Panel &panel; int dir;
};

class RoundButton : public juce::Component   /* PARADIGM */
{
public:
    explicit RoundButton(Panel &p) : panel(p) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    bool down = false;
private:
    Panel &panel;
};

class Lamp : public juce::Component  /* OMEN */
{
public:
    explicit Lamp(Panel &p) : panel(p) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &) override;
    float shown = -1;
private:
    Panel &panel;
};

class Keys : public juce::Component, private juce::MidiKeyboardState::Listener
{
public:
    explicit Keys(Panel &p);
    ~Keys() override;
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    static constexpr int LOW = 48, N = 25;
private:
    Panel &panel;
    int mouseNote = -1;
    bool lit[128] = {};
    int noteAt(juce::Point<float> p) const;
    juce::Rectangle<float> keyRect(int n) const;
    static bool black(int n) { int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
    void handleNoteOn(juce::MidiKeyboardState *, int, int, float) override;
    void handleNoteOff(juce::MidiKeyboardState *, int, int, float) override;
};

class Label : public juce::Component  /* the preset's name on a strip of embossed label tape */
{
public:
    explicit Label(Panel &p) : panel(p) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
private:
    Panel &panel;
};

class Panel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1500, H = 720, CHEEK = 70;
    explicit Panel(HeulsuseProcessor &p);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void touched(int param);
    void step(int dir);              /* the preset: one on */
    HeulsuseProcessor &proc;
    juce::OwnedArray<Knob> knobs;
    Fader looming;
    Arrow down, up;
    RoundButton paradigm;
    Lamp omen;
    Keys keys;
    Label label;
    juce::uint32 lastArrow = 0; int lastArrowDir = 0;
private:
    void timerCallback() override;
    void paintBackground(juce::Graphics &g);
    float drawn[hs::NPARAM] {};
};

} // namespace hs_ui

class HeulsuseEditor : public juce::AudioProcessorEditor
{
public:
    explicit HeulsuseEditor(HeulsuseProcessor &);
    ~HeulsuseEditor() override;
    void paint(juce::Graphics &) override {}
    void resized() override;
private:
    HeulsuseProcessor &proc;
    juce::SharedResourcePointer<hs_ui::UiResources> res;
    hs_ui::Panel panel;
    swtd::HelpButton help { "heulsuse" };
    std::unique_ptr<swtd::Tips> tips;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeulsuseEditor)
};
