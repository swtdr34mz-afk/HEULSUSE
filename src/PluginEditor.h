/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
/* The panel: a rain-wet window set in night-blue piano lacquer. The panel, the knobs, the fader's cap and the lamp are
 * pictures of a 3D scene (tools/design); the window is alive: the preset's name is written on the fogged pane with a
 * finger, and every note sends a drop down the glass. */
#pragma once
#include "PluginProcessor.h"
#include "SwtdHelp.h"
#include <memory>
#include "../common/SwtdPicture.h"

namespace hs_ui {

/* the pictures and fonts: kept while an editor is open, freed with the last one */
struct Art {
    Art();
    juce::Image panel, knobs, fader, tag, deep;     /* 2 pixels a unit; knobs: 8 rows, one ridge's turn in 8 steps */
    juce::Image fog, night, drops;                  /* the window: 1.5 pixels a unit */
    juce::Typeface::Ptr hand;
};

class Panel;

class Control : public juce::Component
{
public:
    Control(Panel &p, int param);
    float value() const;
    void setValue(float v);
    const int param;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
protected:
    Panel &panel;
    bool hostMenu(const juce::MouseEvent &e);
    void begin(); void end();
    void wheel(const juce::MouseWheelDetails &w, float dir);
    float startV = 0;
    bool menuClick = false, open = false;
};

class Knob : public Control
{
public:
    Knob(Panel &p, int param, int index);
    void paint(juce::Graphics &) override;
    bool hitTest(int x, int y) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    static constexpr int SIZE = 104;
private:
    const int index;
};

class Fader : public Control         /* CLOSER: pulled towards you (down) is louder */
{
public:
    Fader(Panel &p, int param) : Control(p, param) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    static constexpr int TRAVEL = 160, CAP_H = 120;
};

class Button : public juce::Component       /* OCTAVE's two triangles (dir -1, 1) and MOOD (dir 0) */
{
public:
    Button(Panel &p, int d) : dir(d), panel(p) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    const int dir;
    bool down = false;
private:
    Panel &panel;
};

class Switch : public juce::Component       /* DEEP: a toggle (the panel's picture shows it down, the sprite up) */
{
public:
    explicit Switch(Panel &p) : panel(p) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
private:
    Panel &panel;
};

class Lamp : public juce::Component         /* PULSE */
{
public:
    explicit Lamp(Panel &p) : panel(p) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &) override;
    float shown = 0;
private:
    Panel &panel;
};

/* the pane: fog over the night; where it is wiped (the writing, the drops' tracks) the night shows clear */
class Window : public juce::Component
{
public:
    explicit Window(Panel &p);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void write(const juce::String &name, bool atOnce);
    void drop(float across);                /* a drop lets go (0..1: where) */
    void step(float dt);                    /* moves what moves, redraws only that */
    int running() const { return (int)runs.size(); }
    static constexpr int PW = 1704, PH = 549;
private:
    struct Run { float x, y, end, r, speed, phase, age; bool resting; };
    struct Track { juce::Rectangle<int> area; float left; };
    void compose(juce::Rectangle<int> area);
    void bead(const Run &d, juce::Rectangle<int> clip);
    void redraw(juce::Rectangle<int> area);
    static juce::Rectangle<int> around(const Run &d);
    Panel &panel;
    juce::Image view;
    std::vector<juce::uint8> fog, night, drops, text, before, track;
    std::vector<Run> runs;
    std::vector<Track> tracks;
    float reveal = 1, sinceFade = 0;
    juce::Random rnd;
};

class Panel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1500, H = 820;
    explicit Panel(HeulsuseProcessor &p);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void step(int dir);                     /* the preset: one on */
    void choose(int preset);
    void tick(float dt);
    void sharp(float pixelsPerUnit);        /* the sprites and the panel at the screen's own size */
    HeulsuseProcessor &proc;
    juce::SharedResourcePointer<Art> art;
    juce::OwnedArray<Knob> knobs;
    Fader closer;
    Button altDown, altUp, mood;
    Switch deep;
    Lamp pulse;
    Window window;
    bool learning(int param) const;         /* MIDI Learn waits for a controller for it */
    float breath = 0;
    juce::uint32 lastArrow = 0; int lastArrowDir = 0;
    static constexpr int KNOBS = 10;
    juce::Image knobSprite[KNOBS][8], bg;
    float scale = 0;
private:
    void timerCallback() override;
    float drawn[hs::NPARAM] {};
    bool armed = false;
    int seenNotes = 0, waited = -1;
    float untilDrop = 1;
    juce::Random rnd;
};

} // namespace hs_ui

class HeulsuseEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HeulsuseEditor(HeulsuseProcessor &);
    ~HeulsuseEditor() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0a1018)); }
    void resized() override;
    hs_ui::Panel panel;
private:
    void timerCallback() override;
    HeulsuseProcessor &proc;
    swtd::HelpButton help { "heulsuse" };
    std::unique_ptr<swtd::Tips> tips;
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeulsuseEditor)
};
