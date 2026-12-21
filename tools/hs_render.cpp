/* HEULSUSE's panel without a DAW: hs_render <out.png> [scale] [preset] [seconds of a held chord] [a control that learns]: the panel as a
 * picture, and the panel's tests (nothing overlaps, the first window's size, the state, what the window costs) */
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"

/* (menus inside the editor: a headless screen has no window manager for them) */
struct InsideMenus : juce::LookAndFeel_V4
{
    juce::Component *home = nullptr;
    juce::Component *getParentComponentForMenuOptions(const juce::PopupMenu::Options &) override { return home; }
};

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::String out = argc > 1 ? argv[1] : "panel.png";
    const double scale = argc > 2 ? juce::String(argv[2]).getDoubleValue() : 1.0;
    const int preset = argc > 3 ? juce::String(argv[3]).getIntValue() : 0;
    const float play = argc > 4 ? juce::String(argv[4]).getFloatValue() : 0.0f;
    int failures = 0;
    auto fail = [&](const juce::String &s) { failures++; printf("FAIL: %s\n", s.toRawUTF8()); };
    {
        HeulsuseProcessor proc;
        proc.setCurrentProgram(preset);
        proc.prepareToPlay(48000, 512);
        {
            std::unique_ptr<juce::AudioProcessorEditor> first(proc.createEditor());
            if (first->getWidth() > hs_ui::Panel::W) fail("the first window is larger than 100 %");
        }
        proc.uiScale = scale;
        std::unique_ptr<HeulsuseEditor> ed(dynamic_cast<HeulsuseEditor *>(proc.createEditor()));
        ed->setSize((int)std::lround(hs_ui::Panel::W * scale), (int)std::lround(hs_ui::Panel::H * scale));
        auto &panel = ed->panel;
        panel.sharp((float)scale);
        juce::AudioBuffer<float> b(2, 480); juce::MidiBuffer m;
        double cost = 0; int frames = 0, most = 0;
        const int chord[] = { 45, 52, 60, 64, 71 };
        for (float t = 0; t < play; t += 0.04f) {
            int k = (int)(t / 0.3f);
            if (k < 5 && std::fmod(t, 0.3f) < 0.0399f) m.addEvent(juce::MidiMessage::noteOn(1, chord[k], (juce::uint8)100), 0);
            for (int i = 0; i < 4; i++) { proc.processBlock(b, m); m.clear(); }
            auto t0 = juce::Time::getMillisecondCounterHiRes(); panel.tick(0.04f); cost += juce::Time::getMillisecondCounterHiRes() - t0;
            frames++; most = juce::jmax(most, panel.window.running());
        }
        if (frames) {
            printf("the window while playing: %.2f ms a frame, up to %d drops\n", cost / frames, most);
            if (cost / frames > 8.0) fail("the window costs too much");
            if (most == 0) fail("no drops although notes sound");
        }
        if (argc > 5) { proc.midiLearn.learn(proc.param(juce::String(argv[5]).getIntValue())->getParameterIndex()); panel.tick(0.3f); }
        auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        if (!juce::PNGImageFormat().writeImageToStream(img, os)) fail("could not write the picture");
        os.flush();
        /* nothing on the panel touches its neighbour, nothing sticks out of the editor (the ? and Ko-fi included) */
        juce::Array<juce::Component *> all;
        for (auto *c : panel.getChildren()) if (c != &panel.omen) all.add(c);
        for (auto *c : ed->getChildren()) if (c != &panel && dynamic_cast<juce::TooltipWindow *>(c) == nullptr && c->isVisible() && c->getWidth() < 60) all.add(c);
        auto box = [&](juce::Component *c) { return ed->getLocalArea(c, c->getLocalBounds()).toFloat().reduced(dynamic_cast<hs_ui::Knob *>(c) ? 0.0f : 6.0f * (float)scale); };
        for (int i = 0; i < all.size(); i++) {
            if (!ed->getLocalBounds().toFloat().expanded(1).contains(box(all[i]))) fail("something sticks out of the window");
            for (int j = i + 1; j < all.size(); j++) if (box(all[i]).intersects(box(all[j]))) fail("two controls overlap: " + box(all[i]).toString() + " / " + box(all[j]).toString());
        }
        /* a click left / right on the glass: the preset before / after */
        panel.step(1); if (proc.getCurrentProgram() != (preset + 1) % heul::NPRESETS) fail("the next preset");
        panel.step(-1); if (proc.getCurrentProgram() != preset) fail("the preset before");
        /* MIDI Learn: a right click on every control opens the menu; learnt, a controller moves it, all of them at once */
        auto spin = [](int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); };
        auto rightClick = [&](juce::Component &c, const char *what) {
            auto now = juce::Time::getCurrentTime(); auto mid = c.getLocalBounds().getCentre().toFloat();
            c.mouseDown(juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), mid, juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier), 0, 0, 0, 0, 0, &c, &c, now, mid, now, 1, false));
            if (!juce::PopupMenu::dismissAllActiveMenus()) fail(juce::String("no menu on a right click: ") + what);
            spin(20);
        };
        InsideMenus inside; inside.home = ed.get(); juce::LookAndFeel::setDefaultLookAndFeel(&inside);
        for (auto *k : panel.knobs) rightClick(*k, hs::NAME[k->param]);
        rightClick(panel.looming, "looming"); rightClick(panel.altDown, "altitude"); rightClick(panel.altUp, "altitude"); rightClick(panel.paradigm, "paradigm");
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
        auto send = [&](int cc, int v) { m.addEvent(juce::MidiMessage::controllerEvent(1, cc, v), 0); proc.processBlock(b, m); m.clear(); };
        for (int i = 0; i < hs::NPARAM; i++) {
            proc.midiLearn.learn(proc.param(i)->getParameterIndex());
            if (!panel.learning(i)) fail(juce::String("does not show that it waits: ") + hs::NAME[i]);
            send(20 + i, 10);
        }
        for (int v : { 127, 0, 127 }) {
            for (int i = 0; i < hs::NPARAM; i++) send(20 + i, v);
            spin(120);
            for (int i = 0; i < hs::NPARAM; i++) if (std::abs(proc.param(i)->getValue() - (float)v / 127.0f) > 0.01f) fail(juce::String("its controller does not move it: ") + hs::NAME[i]);
        }
        {
            juce::MemoryBlock keep; proc.getStateInformation(keep);
            HeulsuseProcessor again; again.setStateInformation(keep.getData(), (int)keep.getSize());
            for (int i = 0; i < hs::NPARAM; i++) if (again.midiLearn.ccFor(again.param(i)->getParameterIndex()) != 20 + i) fail(juce::String("its controller was not saved: ") + hs::NAME[i]);
        }
        proc.setCurrentProgram(preset);
        /* the state comes back as it was */
        proc.setValue(hs::DARKNESS, 0.37f);
        juce::MemoryBlock mb; proc.getStateInformation(mb);
        HeulsuseProcessor other; other.setStateInformation(mb.getData(), (int)mb.getSize());
        if (std::abs(other.value(hs::DARKNESS) - 0.37f) > 0.01f || other.getCurrentProgram() != preset) fail("the state did not come back");
    }
    printf(failures ? "FAILED\n" : "ok\n");
    return failures ? 1 : 0;
}
