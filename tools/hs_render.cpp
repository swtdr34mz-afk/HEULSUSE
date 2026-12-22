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
        for (auto *c : panel.getChildren()) if (c != &panel.pulse) all.add(c);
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
        rightClick(panel.closer, "closer"); rightClick(panel.altDown, "octave"); rightClick(panel.altUp, "octave"); rightClick(panel.mood, "mood"); rightClick(panel.deep, "deep");
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
        auto send = [&](int cc, int v) { m.addEvent(juce::MidiMessage::controllerEvent(1, cc, v), 0); proc.processBlock(b, m); m.clear(); };
        for (int i = 0; i < hs::NPARAM; i++) {
            proc.midiLearn.learn(proc.param(i)->getParameterIndex());
            if (!panel.learning(i)) fail(juce::String("does not show that it waits: ") + hs::NAME[i]);
            send(40 + i, 10);
        }
        for (int v : { 127, 0, 127 }) {
            for (int i = 0; i < hs::NPARAM; i++) send(40 + i, v);
            spin(120);
            for (int i = 0; i < hs::NPARAM; i++) if (std::abs(proc.param(i)->getValue() - (float)v / 127.0f) > 0.01f) fail(juce::String("its controller does not move it: ") + hs::NAME[i]);
        }
        {
            juce::MemoryBlock keep; proc.getStateInformation(keep);
            HeulsuseProcessor again; again.setStateInformation(keep.getData(), (int)keep.getSize());
            for (int i = 0; i < hs::NPARAM; i++) if (again.midiLearn.ccFor(again.param(i)->getParameterIndex()) != 40 + i) fail(juce::String("its controller was not saved: ") + hs::NAME[i]);
        }
        proc.setCurrentProgram(preset);
        /* every knob reaches the sound; OCTAVE and MOOD do what they say */
        auto sound = [&](int p, float v) {
            HeulsuseProcessor one; one.setNonRealtime(true); if (p >= 0) one.setValue(p, v);
            one.prepareToPlay(48000, 480); std::vector<float> o; m.addEvent(juce::MidiMessage::noteOn(1, 57, (juce::uint8)100), 0);
            for (int i = 0; i < 150; i++) { if (i == 80) m.addEvent(juce::MidiMessage::noteOff(1, 57), 0); one.processBlock(b, m); m.clear(); for (int k = 0; k < 480; k++) o.push_back(b.getSample(0, k)); }
            return o;
        };
        const auto plain = sound(-1, 0);
        for (int p = hs::SINK; p <= hs::CLOSER; p++) {
            auto o = sound(p, p == hs::CLOSER ? 0.3f : 0.8f); double d = 0, e = 0;
            for (size_t i = 0; i < o.size(); i++) { d += (o[i] - plain[i]) * (o[i] - plain[i]); e += plain[i] * plain[i]; }
            if (d < 0.05 * e) fail(juce::String("does nothing: ") + hs::NAME[p]);
        }
        for (int p : { (int)hs::GAIN, (int)hs::VOL }) {
            auto o = sound(p, p == hs::VOL ? 0.2f : 1.0f); double d = 0, e = 0;
            for (size_t i = 0; i < o.size(); i++) { d += (o[i] - plain[i]) * (o[i] - plain[i]); e += plain[i] * plain[i]; }
            if (d < 0.05 * e) fail(juce::String("does nothing: ") + hs::NAME[p]);
        }
        proc.setValue(hs::OCTAVE, 2); m.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0); proc.processBlock(b, m); m.clear();
        if (proc.lastNote != 84) fail("octave"); proc.setValue(hs::OCTAVE, 0);
        /* MOOD: held with a key: that key's instrument, in every octave; a click alone: the next one, and no note is lost */
        auto press = [&](bool on) {
            auto now = juce::Time::getCurrentTime(); auto mid = panel.mood.getLocalBounds().getCentre().toFloat();
            juce::MouseEvent e(juce::Desktop::getInstance().getMainMouseSource(), mid, juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0, &panel.mood, &panel.mood, now, mid, now, 1, false);
            if (on) panel.mood.mouseDown(e); else panel.mood.mouseUp(e);
        };
        for (int n = 24; n < 108; n++) {
            press(true); m.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8)100), 0); proc.processBlock(b, m); m.clear(); spin(5); press(false);
            if (proc.getCurrentProgram() != n % 12) fail("mood: key " + juce::String(n));
        }
        proc.setCurrentProgram(11); press(true); press(false);
        if (proc.getCurrentProgram() != 0 || proc.mood.load()) fail("mood: a click is the next instrument");
        {   /* and it is heard, live (not only written on the glass): the same key before and after the click */
            HeulsuseProcessor live; live.prepareToPlay(48000, 480);
            auto listen = [&] {
                std::vector<double> o; m.addEvent(juce::MidiMessage::allSoundOff(1), 0); for (int i = 0; i < 600; i++, m.clear()) live.processBlock(b, m);
                m.addEvent(juce::MidiMessage::noteOn(1, 48, (juce::uint8)100), 0);
                for (int i = 0; i < 150; i++) { live.processBlock(b, m); m.clear(); for (int k = 0; k < 480; k++) o.push_back(b.getSample(0, k)); }
                m.addEvent(juce::MidiMessage::noteOff(1, 48), 0); live.processBlock(b, m); m.clear(); return o;
            };
            auto wait = [&] { for (int i = 0; i < 150; i++) { live.processBlock(b, m); juce::Thread::sleep(20); } };
            wait(); auto was = listen();
            for (int i = 1; i <= heul::NPRESETS; i++) {
                live.setCurrentProgram(i % heul::NPRESETS); wait(); auto is = listen(); double d = 0, e = 0, f = 0;
                for (size_t k = 0; k < is.size(); k++) { d += (is[k] - was[k]) * (is[k] - was[k]); e += was[k] * was[k]; f += is[k] * is[k]; }
                if (f < 1e-3 || d < 0.2 * e) fail("mood: not heard, instrument " + juce::String(i % heul::NPRESETS));
                was = is;
            }
        }
        proc.setCurrentProgram(preset);
        /* the state comes back as it was */
        proc.setValue(hs::SINK, 0.37f);
        juce::MemoryBlock mb; proc.getStateInformation(mb);
        HeulsuseProcessor other; other.setStateInformation(mb.getData(), (int)mb.getSize());
        {   /* a project saved with 1.0: its preset 18 (Thousand Voices then) opens as the choir now */
            auto xml = juce::AudioProcessor::getXmlFromBinary(mb.getData(), (int)mb.getSize()); auto t = juce::ValueTree::fromXml(*xml); t.removeProperty("players", nullptr);
            for (auto c : t) if (c.getProperty("id").toString() == hs::ID[hs::PRESET]) c.setProperty("value", 18.0f, nullptr);
            juce::MemoryBlock old; auto x2 = t.createXml(); juce::AudioProcessor::copyXmlToBinary(*x2, old);
            HeulsuseProcessor ten; ten.setStateInformation(old.getData(), (int)old.getSize());
            if (juce::String(ten.getProgramName(ten.getCurrentProgram())) != "Thousand Voices") fail("a project of 1.0 lost its preset");
        }
        if (std::abs(other.value(hs::SINK) - 0.37f) > 0.01f || other.getCurrentProgram() != preset) fail("the state did not come back");
    }
    printf(failures ? "FAILED\n" : "ok\n");
    return failures ? 1 : 0;
}
