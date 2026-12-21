/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "BinaryData.h"
#include "Art.h"
#include "TipsText.h"
#include "WindowSize.h"
#include <cmath>

using namespace hs_ui;
using juce::Colour;
using P2 = juce::Point<float>;

namespace {
constexpr float PI = 3.14159265f;
constexpr float ART = 2.0f;                       /* the materials' pixels per unit */
const Colour INK(0xff151515), OMEN(0xffcfe4ff);
constexpr float FACE_X = (float)Panel::CHEEK, FACE_W = (float)(Panel::W - 2 * Panel::CHEEK);
/* the well the keys sit in */
const juce::Rectangle<float> WELL(255.0f, 330.0f, 1020.0f, 372.0f);
/* where things are (measured on the hardware's photos, scaled to this panel) */
const P2 KNOB_AT[8] = { { 520, 135 }, { 620, 135 }, { 720, 135 }, { 820, 135 },
                        { 570, 225 }, { 670, 225 }, { 770, 225 }, { 870, 225 } };
const int KNOB_PARAM[8] = { hs::DARKNESS, hs::CONTEXT, hs::WAITING, hs::LINGER, hs::CLOUDING, hs::STRESS, hs::WEIGHT, hs::FOCUS };
constexpr float FADER_X = 270.0f, FADER_TOP = 70.0f;
constexpr float LABEL_Y = 268.0f;                 /* the bottom row of names */
const P2 OMEN_AT(160.0f, 430.0f), PARADIGM_AT(160.0f, 535.0f);
const juce::Rectangle<float> TAPE(990.0f, 26.0f, 330.0f, 34.0f);
} // namespace

/* ------------------------------------------------------------------------------------ fonts --- */
static Fonts *fonts = nullptr;
Fonts &Fonts::get()
{
    if (fonts == nullptr) {
        fonts = new Fonts();
        fonts->bold = juce::Typeface::createSystemTypefaceFor(BinaryData::LiberationSansBold_ttf, BinaryData::LiberationSansBold_ttfSize);
        fonts->regular = juce::Typeface::createSystemTypefaceFor(BinaryData::LiberationSansRegular_ttf, BinaryData::LiberationSansRegular_ttfSize);
    }
    return *fonts;
}
void Fonts::release() { delete fonts; fonts = nullptr; }
juce::Font Fonts::label(float h) const { return juce::Font(juce::FontOptions(regular).withHeight(h)); }
juce::Font Fonts::heavy(float h) const { return juce::Font(juce::FontOptions(bold).withHeight(h)); }
static juce::Image *backgroundCache = nullptr;
UiResources::~UiResources() { Fonts::release(); fb_art::releaseCaches(); delete backgroundCache; backgroundCache = nullptr; }

/* ---------------------------------------------------------------------------------- control --- */
Control::Control(Panel &p, int pr) : param(pr), panel(p) {}
float Control::value() const { return panel.proc.value(param); }
void Control::setValue(float v)
{
    auto *p = panel.proc.param(param);
    auto r = p->getNormalisableRange();
    p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(r.start, r.end, v)));
    panel.touched(param);
}
bool Control::hostMenu(const juce::MouseEvent &e)
{
    menuClick = e.mods.isPopupMenu();
    if (!menuClick) return false;
    if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto *host = ed->getHostContext())
            if (auto menu = host->getContextMenuForParameter(panel.proc.param(param)))
                menu->showNativeMenu(ed->getMouseXYRelative());
    return true;
}
void Control::begin() { swtd::gestureBegin(panel.proc.param(param)); }
void Control::end() { swtd::gestureEnd(panel.proc.param(param)); }

/* ------------------------------------------------------------------------------------- knob --- */
Knob::Knob(Panel &p, int pr, juce::uint32 v) : Control(p, pr), variant(v) {}
void Knob::paint(juce::Graphics &g)
{
    auto c = getBounds().toFloat().getCentre();
    auto imgs = fb_art::knob(D, c, variant, ART);
    float size = imgs.size;
    juce::Rectangle<float> r(((float)getWidth() - size) * 0.5f, ((float)getHeight() - size) * 0.5f, size, size);
    g.setOpacity(1.0f); g.drawImage(imgs.body, r, juce::RectanglePlacement::stretchToFit);
    /* the pointer: a white line over the top and its edge, each one a little differently worn */
    float a = -0.75f * PI + 1.5f * PI * value(), R = D * 0.5f, cx = r.getCentreX(), cy = r.getCentreY();
    float sx = std::sin(a), sy = -std::cos(a), wear = (float)((variant >> 7) & 255) / 255.0f, w = D * 0.07f;
    g.setColour(Colour(0x60000000));
    g.drawLine(cx + sx * R * 0.16f, cy + sy * R * 0.16f + 0.5f, cx + sx * R * 0.8f, cy + sy * R * 0.8f + 0.5f, w + 0.8f);
    Colour paint = Colour(0xfff3f2ec).interpolatedWith(Colour(0xffe2dccb), wear * 0.7f);
    juce::Path ptr; ptr.startNewSubPath(cx + sx * R * 0.16f, cy + sy * R * 0.16f); ptr.lineTo(cx + sx * R * 0.71f, cy + sy * R * 0.71f);
    g.setColour(paint.withAlpha(0.93f));
    g.strokePath(ptr, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(paint.withMultipliedBrightness(0.62f).withAlpha(0.85f - 0.4f * wear));
    g.drawLine(cx + sx * R * 0.71f, cy + sy * R * 0.71f, cx + sx * R * 0.8f, cy + sy * R * 0.8f, w * 0.9f);
    g.setOpacity(1.0f); g.drawImage(imgs.gloss, r, juce::RectanglePlacement::stretchToFit);
}
void Knob::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = value(); begin(); }
void Knob::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    setValue(startV - (float)e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f));
}
void Knob::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Knob::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    auto *p = panel.proc.param(param);
    begin(); p->setValueNotifyingHost(p->getDefaultValue()); end();
}
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    int st = swtd::wheelSteps(this, w);
    if (st == 0) return;
    swtd::gestureTouch(this, panel.proc.param(param));
    setValue(value() + (float)st * 0.02f);
}

/* ------------------------------------------------------------------------------------ fader --- */
void Fader::paint(juce::Graphics &g)
{
    /* LOOMING: all the way down (towards the player) is the loudest */
    float cy = 17.0f + value() * TRAVEL;
    auto img = fb_art::faderCap(getBounds().toFloat().getCentre(), 3u, ART);
    g.setOpacity(1.0f);
    g.drawImage(img, juce::Rectangle<float>((float)getWidth() * 0.5f - 22.0f, cy - 15.0f, 44.0f, 34.0f), juce::RectanglePlacement::stretchToFit);
}
void Fader::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = value(); begin(); }
void Fader::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    setValue(startV + (float)e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? TRAVEL * 4.0f : TRAVEL));
}
void Fader::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Fader::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    auto *p = panel.proc.param(param);
    begin(); p->setValueNotifyingHost(p->getDefaultValue()); end();
}
void Fader::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    int st = swtd::wheelSteps(this, w);
    if (st == 0) return;
    swtd::gestureTouch(this, panel.proc.param(param));
    setValue(value() - (float)st * 0.02f);
}

/* ----------------------------------------------------------------------------- altitude arrow --- */
void Arrow::paint(juce::Graphics &g)
{
    /* a black rubber triangle, a little raised: its shadow on the metal, a soft sheen on its slope */
    auto r = getLocalBounds().toFloat().reduced(10.0f);
    juce::Path t;
    float o = down ? 0.8f : 0.0f;
    if (dir < 0) t.addTriangle(r.getX(), r.getCentreY() + o, r.getRight(), r.getY() + o, r.getRight(), r.getBottom() + o);
    else t.addTriangle(r.getRight(), r.getCentreY() + o, r.getX(), r.getY() + o, r.getX(), r.getBottom() + o);
    juce::Path sh(t);
    for (int i = 6; i >= 1; i--) {
        g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.05f));
        g.fillPath(sh, juce::AffineTransform::translation(1.0f + (float)i * 0.6f, 1.5f + (float)i * 0.9f));
    }
    juce::ColourGradient body(Colour(0xff2a2a2a), r.getX(), r.getY(), Colour(0xff0c0c0c), r.getRight(), r.getBottom(), false);
    g.setGradientFill(body); g.fillPath(t);
    /* the slope's rim catching the lamp (top left) */
    g.setColour(Colour(0x40ffffff)); g.strokePath(t, juce::PathStrokeType(1.0f));
    juce::Path inner(t);
    inner.applyTransform(juce::AffineTransform::scale(0.72f, 0.72f, r.getCentreX(), r.getCentreY()));
    juce::ColourGradient top(Colour(0xff303030), r.getX(), r.getY(), Colour(0xff151515), r.getRight(), r.getBottom(), false);
    g.setGradientFill(top); g.fillPath(inner);
    if (down) { g.setColour(Colour(0x30000000)); g.fillPath(t); }
}
void Arrow::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    down = true; repaint();
    auto *p = panel.proc.param(hs::ALTITUDE);
    auto now = juce::Time::getMillisecondCounter();
    float v = panel.proc.value(hs::ALTITUDE);
    /* both together (the other one held, or pressed just before): back to the middle */
    bool both = (dir < 0 ? panel.up.down : panel.down.down) || (panel.lastArrowDir == -dir && now - panel.lastArrow < 250);
    float nv = both ? 0.0f : juce::jlimit(-3.0f, 3.0f, v + (float)dir);
    swtd::gestureBegin(p); p->setValueNotifyingHost(p->convertTo0to1(nv)); swtd::gestureEnd(p);
    panel.lastArrow = now; panel.lastArrowDir = dir;
}
void Arrow::mouseUp(const juce::MouseEvent &) { down = false; repaint(); }

/* --------------------------------------------------------------------------------- paradigm --- */
void RoundButton::paint(juce::Graphics &g)
{
    auto c = getLocalBounds().toFloat().getCentre();
    const float d = 34.0f;
    auto img = fb_art::buttonCap(d, getPosition().toFloat() + c, 7u, ART);
    float size = d + 18.0f;
    g.setOpacity(1.0f);
    g.drawImage(img, juce::Rectangle<float>(c.x - size * 0.5f, c.y - size * 0.5f + (down ? 0.7f : 0.0f), size, size), juce::RectanglePlacement::stretchToFit);
    if (panel.proc.paradigm.load()) {           /* armed: a faint ring of the lamp's light around it */
        g.setColour(OMEN.withAlpha(0.35f)); g.drawEllipse(c.x - d * 0.5f - 3, c.y - d * 0.5f - 3, d + 6, d + 6, 1.5f);
    }
}
void RoundButton::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    down = true;
    panel.proc.paradigm = !panel.proc.paradigm.load();
    repaint();
}
void RoundButton::mouseUp(const juce::MouseEvent &) { down = false; repaint(); }

/* ------------------------------------------------------------------------------------- omen --- */
void Lamp::paint(juce::Graphics &g)
{
    fb_art::led(g, getLocalBounds().toFloat().getCentre(), 5.0f, juce::jlimit(0.0f, 1.0f, shown), OMEN);
}

/* ------------------------------------------------------------------------------------- keys --- */
Keys::Keys(Panel &p) : panel(p) { panel.proc.keys.addListener(this); }
Keys::~Keys() { panel.proc.keys.removeListener(this); }
juce::Rectangle<float> Keys::keyRect(int n) const
{
    const float ww = (float)getWidth() / 15.0f;
    int white = 0;
    for (int k = LOW; k < n; k++) if (!black(k)) white++;
    if (!black(n)) return { (float)white * ww, 0.0f, ww, (float)getHeight() };
    const float bw = ww * 0.58f;
    return { (float)white * ww - bw * 0.5f, 0.0f, bw, (float)getHeight() * 0.58f };
}
int Keys::noteAt(juce::Point<float> p) const
{
    for (int n = LOW; n < LOW + N; n++) if (black(n) && keyRect(n).contains(p)) return n;
    for (int n = LOW; n < LOW + N; n++) if (!black(n) && keyRect(n).contains(p)) return n;
    return -1;
}
void Keys::paint(juce::Graphics &g)
{
    juce::Random rnd(0x4E55);
    /* the white keys: matt, each a hair different (some yellowed, some rubbed), pressed ones sink and darken */
    for (int n = LOW; n < LOW + N; n++) {
        if (black(n)) continue;
        auto r = keyRect(n).reduced(1.2f, 0.0f);
        float dy = lit[n] ? 3.0f : 0.0f, tone = rnd.nextFloat();
        r = r.withTrimmedTop(dy);
        Colour base = Colour(0xffd9d9d4).interpolatedWith(Colour(0xffd8d2c2), tone * 0.5f);
        if (lit[n]) base = base.darker(0.12f);
        juce::ColourGradient kg(base.brighter(0.05f), r.getX(), r.getY(), base.darker(0.10f), r.getX(), r.getBottom(), false);
        kg.addColour(0.92, base);
        g.setGradientFill(kg); g.fillRoundedRectangle(r.withTrimmedBottom(-3.0f), 3.0f);
        /* the front edge, rounded, catching the lamp */
        g.setColour(Colour(0x55ffffff)); g.drawHorizontalLine((int)(r.getBottom() - 6), r.getX() + 2, r.getRight() - 2);
        g.setColour(Colour(0x35000000)); g.drawVerticalLine((int)r.getRight(), r.getY(), r.getBottom());
        /* where fingers go: a smoother, slightly shinier patch */
        g.setColour(Colour(0x06ffffff)); g.fillRoundedRectangle(r.getX() + r.getWidth() * 0.25f, r.getBottom() - r.getHeight() * 0.28f, r.getWidth() * 0.5f, r.getHeight() * 0.16f, 6.0f);
    }
    /* the shadow of the case's lip over the back of the keys */
    juce::ColourGradient lip(Colour(0x90000000), 0, 0, Colour(0x00000000), 0, 26.0f, false);
    g.setGradientFill(lip); g.fillRect(0.0f, 0.0f, (float)getWidth(), 26.0f);
    /* the black keys: glossy, bevelled, with their shadow on the whites */
    for (int n = LOW; n < LOW + N; n++) {
        if (!black(n)) continue;
        auto r = keyRect(n);
        float dy = lit[n] ? 2.0f : 0.0f;
        g.setColour(Colour(0x50000000)); g.fillRoundedRectangle(r.translated(3.0f, 4.0f), 3.0f);
        auto k = r.withTrimmedTop(dy);
        juce::ColourGradient bg(Colour(0xff141414), k.getX(), k.getY(), Colour(0xff050505), k.getX(), k.getBottom(), false);
        g.setGradientFill(bg); g.fillRoundedRectangle(k, 3.0f);
        auto top = k.reduced(k.getWidth() * 0.14f, 0.0f).withTrimmedBottom(k.getHeight() * 0.12f);
        juce::ColourGradient tg(Colour(lit[n] ? 0xff202020 : 0xff2c2c2c), top.getX(), top.getY(), Colour(0xff0e0e0e), top.getRight(), top.getBottom(), false);
        g.setGradientFill(tg); g.fillRoundedRectangle(top, 2.0f);
        g.setColour(Colour(0x30ffffff)); g.drawLine(top.getX() + 2, top.getY() + 6, top.getX() + 2, top.getBottom() - 4, 1.2f);
        g.setColour(Colour(0x22ffffff)); g.drawHorizontalLine((int)(k.getBottom() - 3), k.getX() + 3, k.getRight() - 3);
    }
}
void Keys::mouseDown(const juce::MouseEvent &e)
{
    int n = noteAt(e.position);
    if (n < 0) return;
    mouseNote = n;
    panel.proc.keys.noteOn(1, n, 0.87f);
}
void Keys::mouseDrag(const juce::MouseEvent &e)
{
    int n = noteAt(e.position);
    if (n == mouseNote || n < 0) return;
    if (mouseNote >= 0) panel.proc.keys.noteOff(1, mouseNote, 0.0f);
    mouseNote = n;
    panel.proc.keys.noteOn(1, n, 0.87f);
}
void Keys::mouseUp(const juce::MouseEvent &)
{
    if (mouseNote >= 0) panel.proc.keys.noteOff(1, mouseNote, 0.0f);
    mouseNote = -1;
}
void Keys::handleNoteOn(juce::MidiKeyboardState *, int, int n, float)
{
    juce::MessageManager::callAsync([sp = juce::Component::SafePointer<Keys>(this), n] { if (sp) { sp->lit[n & 127] = true; sp->repaint(); } });
}
void Keys::handleNoteOff(juce::MidiKeyboardState *, int, int n, float)
{
    juce::MessageManager::callAsync([sp = juce::Component::SafePointer<Keys>(this), n] { if (sp) { sp->lit[n & 127] = false; sp->repaint(); } });
}

/* ------------------------------------------------------------------------- the preset's label --- */
void Label::paint(juce::Graphics &g)
{
    /* embossed label tape: black, a hair crooked, white raised letters, the edges a little lifted */
    auto r = getLocalBounds().toFloat().reduced(4.0f);
    g.addTransform(juce::AffineTransform::rotation(-0.006f, r.getCentreX(), r.getCentreY()));
    g.setColour(Colour(0x40000000)); g.fillRoundedRectangle(r.translated(1.5f, 2.0f), 2.0f);
    juce::ColourGradient tg(Colour(0xff1d1f22), r.getX(), r.getY(), Colour(0xff0f1012), r.getX(), r.getBottom(), false);
    g.setGradientFill(tg); g.fillRoundedRectangle(r, 2.0f);
    g.setColour(Colour(0x30ffffff)); g.drawHorizontalLine((int)r.getY() + 1, r.getX() + 2, r.getRight() - 2);
    int idx = juce::jlimit(0, heul::NPRESETS - 1, (int)std::lround(panel.proc.value(hs::PRESET)));
    const auto &P = heul::PRESETS[idx];
    juce::String txt = juce::String(P.name).toUpperCase();
    auto &F = Fonts::get();
    g.setFont(F.heavy(15.0f).withExtraKerningFactor(0.12f));
    auto tr = r.reduced(26.0f, 0.0f);
    g.setColour(Colour(0x70000000)); g.drawText(txt, tr.translated(0.6f, 0.8f), juce::Justification::centred);
    g.setColour(Colour(0xffe9e8e2)); g.drawText(txt, tr, juce::Justification::centred);
    g.setFont(F.heavy(13.0f));
    g.setColour(Colour(0xffb9b8b2));
    g.drawText("<", r.withWidth(22.0f), juce::Justification::centred);
    g.drawText(">", r.withTrimmedLeft(r.getWidth() - 22.0f), juce::Justification::centred);
}
void Label::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) {
        juce::PopupMenu m;
        int cur = (int)std::lround(panel.proc.value(hs::PRESET));
        for (int k = 0; k < 6; k++) {
            m.addSectionHeader(heul::KINDS[k]);
            for (int i = 0; i < heul::NPRESETS; i++)
                if (heul::PRESETS[i].kind == k) m.addItem(i + 1, heul::PRESETS[i].name, true, i == cur);
        }
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int r) {
            if (r > 0) { auto *p = panel.proc.param(hs::PRESET); swtd::gestureBegin(p); p->setValueNotifyingHost(p->convertTo0to1((float)(r - 1))); swtd::gestureEnd(p); }
        });
        return;
    }
    panel.step(e.position.x < (float)getWidth() * 0.5f ? -1 : 1);
}

/* ------------------------------------------------------------------------------------ panel --- */
Panel::Panel(HeulsuseProcessor &p)
    : proc(p), looming(*this, hs::LOOMING), down(*this, -1), up(*this, 1), paradigm(*this), omen(*this), keys(*this), label(*this)
{
    for (int i = 0; i < 8; i++) {
        auto *k = knobs.add(new Knob(*this, KNOB_PARAM[i], (juce::uint32)(i * 2654435761u >> 9) ^ (juce::uint32)(i * 97 + 13)));
        float s = Knob::D + 34.0f;
        k->setBounds(juce::Rectangle<float>(s, s).withCentre(KNOB_AT[i]).toNearestInt());
        addAndMakeVisible(k);
    }
    looming.setBounds((int)FADER_X - 26, (int)FADER_TOP - 4, 52, (int)Fader::TRAVEL + 40);
    addAndMakeVisible(looming);
    down.setBounds(366, 196, 64, 58); up.setBounds(440, 196, 64, 58);
    addAndMakeVisible(down); addAndMakeVisible(up);
    paradigm.setBounds(juce::Rectangle<float>(64, 64).withCentre(PARADIGM_AT).toNearestInt());
    omen.setBounds(juce::Rectangle<float>(30, 30).withCentre(OMEN_AT).toNearestInt());
    addAndMakeVisible(paradigm); addAndMakeVisible(omen);
    keys.setBounds(WELL.reduced(8.0f, 0.0f).withTrimmedTop(16.0f).withTrimmedBottom(6.0f).toNearestInt());
    addAndMakeVisible(keys);
    label.setBounds(TAPE.toNearestInt());
    addAndMakeVisible(label);
    for (auto &d : drawn) d = -99;
    startTimerHz(30);
}
Panel::~Panel() = default;

void Panel::touched(int) {}
void Panel::step(int dir)
{
    auto *p = proc.param(hs::PRESET);
    int cur = (int)std::lround(proc.value(hs::PRESET));
    int nv = (cur + dir + heul::NPRESETS) % heul::NPRESETS;
    swtd::gestureBegin(p); p->setValueNotifyingHost(p->convertTo0to1((float)nv)); swtd::gestureEnd(p);
}
void Panel::timerCallback()
{
    for (int i = 0; i < 8; i++) {
        float v = proc.value(knobs[i]->param);
        if (v != drawn[knobs[i]->param]) { drawn[knobs[i]->param] = v; knobs[i]->repaint(); }
    }
    float lv = proc.value(hs::LOOMING);
    if (lv != drawn[hs::LOOMING]) { drawn[hs::LOOMING] = lv; looming.repaint(); }
    float pv = proc.value(hs::PRESET);
    if (pv != drawn[hs::PRESET]) { drawn[hs::PRESET] = pv; label.repaint(); }
    float o = proc.omen.load();
    if (std::abs(o - omen.shown) > 0.01f) { omen.shown = o; omen.repaint(); }
    static bool lastArmed = false;
    bool armed = proc.paradigm.load();
    if (armed != lastArmed) { lastArmed = armed; paradigm.repaint(); }
}

void Panel::paintBackground(juce::Graphics &g)
{
    auto &F = Fonts::get();
    /* the face: pale ground aluminium, polished where hands go, a few fingerprints */
    {
        std::vector<juce::Rectangle<float>> wear = { { 180, 330, 70, 300 }, { 460, 90, 460, 170 }, { 230, 60, 80, 200 } };
        std::vector<fb_art::Print> pr = { { { 300, 250 }, 9.0f, 0.5f, 31 }, { { 980, 300 }, 8.5f, -0.4f, 32 }, { { 120, 610 }, 9.0f, 1.0f, 33 },
                                          { { 1340, 470 }, 8.0f, 0.7f, 34 }, { { 700, 300 }, 8.0f, -1.1f, 35 } };
        for (auto &p : pr) p.at.x -= FACE_X;
        for (auto &w : wear) w.translate(-FACE_X, 0);
        auto fc = fb_art::groundMetal((int)FACE_W, Panel::H, ART, Colour(0xffaaadaf), 0x4EA1u, FACE_X, 0.0f, wear, pr);
        g.setOpacity(1.0f); g.drawImage(fc, juce::Rectangle<float>(FACE_X, 0, FACE_W, (float)H), juce::RectanglePlacement::stretchToFit);
        fb_art::scratches(g, { FACE_X, 0, FACE_W, (float)H }, 0x5C5Du, Colour(0x50ffffff), Colour(0x30000000));
    }
    /* the keys' well: a step down into the case, its back wall in shadow */
    {
        auto w = WELL;
        g.setColour(Colour(0xff2c2d2f)); g.fillRect(w);
        juce::ColourGradient back(Colour(0xff111214), w.getX(), w.getY(), Colour(0xff4a4c4f), w.getX(), w.getY() + 18.0f, false);
        g.setGradientFill(back); g.fillRect(w.withHeight(18.0f));
        g.setColour(Colour(0x99ffffff)); g.drawHorizontalLine((int)w.getY() - 1, w.getX() - 6, w.getRight() + 6);
        g.setColour(Colour(0x70000000)); g.drawVerticalLine((int)w.getX() - 1, w.getY(), w.getBottom());
        g.setColour(Colour(0x50ffffff)); g.drawVerticalLine((int)w.getRight() + 1, w.getY(), w.getBottom());
        /* the case's top rim over the keys (the lip they slide under) */
        juce::ColourGradient lipg(Colour(0xffd0d2d3), 0, w.getY() - 10.0f, Colour(0xff8e9194), 0, w.getY() + 4.0f, false);
        g.setGradientFill(lipg); g.fillRect(w.getX() - 6.0f, w.getY() - 10.0f, w.getWidth() + 12.0f, 14.0f);
        g.setColour(Colour(0x40000000)); g.drawHorizontalLine((int)w.getY() + 4, w.getX() - 6, w.getRight() + 6);
    }
    /* the print: black, lowercase, a heavy grotesque, as on the hardware */
    auto name = [&](const juce::String &s, P2 c, float h = 16.0f) {
        g.setFont(F.heavy(h)); g.setColour(INK.withAlpha(0.88f));
        g.drawText(s, juce::Rectangle<float>(c.x - 70.0f, c.y, 140.0f, h + 4.0f), juce::Justification::centredTop);
    };
    const char *names[8] = { "darkness", "context", "waiting", "linger", "clouding", "stress", "weight", "focus" };
    for (int i = 0; i < 4; i++) name(names[i], { KNOB_AT[i].x, KNOB_AT[i].y + 38.0f });
    for (int i = 4; i < 8; i++) name(names[i], { KNOB_AT[i].x, LABEL_Y });
    name("looming", { FADER_X, LABEL_Y });
    name("altitude", { 435.0f, LABEL_Y });
    /* the fader's slot */
    {
        juce::Rectangle<float> slot(FADER_X - 3.0f, FADER_TOP + 12.0f, 6.0f, Fader::TRAVEL + 10.0f);
        g.setColour(Colour(0xff0b0b0b)); g.fillRoundedRectangle(slot, 3.0f);
        g.setColour(Colour(0x70ffffff)); g.drawLine(slot.getRight() + 0.5f, slot.getY() + 2, slot.getRight() + 0.5f, slot.getBottom() - 2, 0.8f);
    }
    /* the left strip: engraved lines, omen and paradigm between them */
    auto engraved = [&](float x0, float x1, float y) {
        g.setColour(Colour(0x70000000)); g.drawLine(x0, y, x1, y, 1.1f);
        g.setColour(Colour(0x50ffffff)); g.drawLine(x0, y + 1.1f, x1, y + 1.1f, 0.8f);
    };
    for (float y : { 380.0f, 470.0f, 580.0f }) {
        float gap = y == 470.0f ? 30.0f : (y == 580.0f ? 52.0f : 0.0f);
        if (gap > 0) { engraved(FACE_X, OMEN_AT.x - gap, y); engraved(OMEN_AT.x + gap, WELL.getX() - 8, y); }
        else engraved(FACE_X, WELL.getX() - 8, y);
    }
    for (int i = 0; i < 6; i++) engraved(FACE_X, WELL.getX() - 8, 640.0f + (float)i * (7.0f - (float)i * 0.6f) * 1.4f);
    name("omen", { OMEN_AT.x, 461.0f }, 13.0f);
    name("paradigm", { PARADIGM_AT.x, 571.0f }, 15.0f);
    /* the right strip: the same lines */
    for (float y : { 380.0f, 470.0f, 580.0f }) engraved(WELL.getRight() + 8, FACE_X + FACE_W, y);
    for (int i = 0; i < 6; i++) engraved(WELL.getRight() + 8, FACE_X + FACE_W, 640.0f + (float)i * (7.0f - (float)i * 0.6f) * 1.4f);
    /* the drawing: a reel of tape, the big moon it unwinds towards, a tear on its way down, the wordmark */
    {
        g.setColour(INK.withAlpha(0.85f));
        P2 reel(1040.0f, 165.0f);
        for (int i = 0; i < 6; i++) { float r = 22.0f + (float)i * 9.0f; g.drawEllipse(reel.x - r + (float)i * 2.5f, reel.y - r, 2 * r, 2 * r, 1.0f); }
        g.fillEllipse(reel.x - 4, reel.y - 4, 8, 8);
        g.drawLine(reel.x, reel.y, reel.x + 30, reel.y, 1.2f);
        P2 moon(1160.0f, 160.0f);
        g.drawEllipse(moon.x - 82, moon.y - 82, 164, 164, 2.2f);
        /* the tear, falling right: an outline, a hairline of a path behind it */
        juce::Path tear;
        P2 tc(1335.0f, 118.0f);
        tear.startNewSubPath(tc.x, tc.y - 34);
        tear.cubicTo(tc.x + 6, tc.y - 14, tc.x + 22, tc.y + 2, tc.x + 22, tc.y + 16);
        tear.cubicTo(tc.x + 22, tc.y + 30, tc.x + 12, tc.y + 38, tc.x, tc.y + 38);
        tear.cubicTo(tc.x - 12, tc.y + 38, tc.x - 22, tc.y + 30, tc.x - 22, tc.y + 16);
        tear.cubicTo(tc.x - 22, tc.y + 2, tc.x - 6, tc.y - 14, tc.x, tc.y - 34);
        g.strokePath(tear, juce::PathStrokeType(1.6f));
        g.drawLine(tc.x, tc.y + 40, tc.x, 262.0f, 1.4f);
        g.drawLine(tc.x, 262.0f, 1210.0f, 262.0f, 1.4f);
        g.drawLine(1210.0f, 262.0f, 1210.0f, 255.0f, 1.4f);
        /* hatching under the moon, and the box with the name */
        for (int i = 0; i < 12; i++) g.drawLine(1230.0f + (float)i * 6.0f, 190.0f, 1230.0f + (float)i * 6.0f, 250.0f, 0.8f);
        juce::Rectangle<float> box(960.0f, 222.0f, 248.0f, 52.0f);
        g.drawLine(box.getX(), box.getY() - 52.0f, box.getX(), box.getBottom(), 1.6f);
        g.drawLine(box.getX(), box.getBottom(), box.getRight(), box.getBottom(), 1.6f);
        g.drawLine(box.getX(), box.getY() - 52.0f, reel.x - 30.0f, box.getY() - 52.0f, 1.6f);
        g.setFont(F.heavy(22.0f).withExtraKerningFactor(0.55f));
        g.drawText("heulsuse", box.reduced(10.0f, 4.0f).translated(0, 8.0f), juce::Justification::centredLeft);
        g.drawEllipse(box.getRight() - 30.0f, box.getBottom() - 32.0f, 22.0f, 22.0f, 1.6f);
        for (int i = 0; i < 6; i++) g.drawLine(box.getRight() - 4.0f + (float)i * 4.0f, box.getBottom() - 34.0f, box.getRight() - 4.0f + (float)i * 4.0f, box.getBottom() - 8.0f, 0.8f);
    }
    /* the maker's tag: bottom right on the right strip */
    {
        auto tag = juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
        if (tag.isValid()) {
            float tw = 110.0f, th = tw * (float)tag.getHeight() / (float)tag.getWidth();
            g.setOpacity(0.8f);
            g.drawImage(tag, juce::Rectangle<float>(FACE_X + FACE_W - tw - 22.0f, (float)H - th - 18.0f, tw, th), juce::RectanglePlacement::centred);
            g.setOpacity(1.0f);
        }
    }
    /* screws */
    for (P2 s : { P2(FACE_X + 26, 26), P2(FACE_X + FACE_W - 26, 26), P2(FACE_X + FACE_W * 0.5f, 26), P2(FACE_X + 26, (float)H - 26), P2(FACE_X + FACE_W - 26, (float)H - 50) })
        fb_art::screw(g, s, 5.0f, (juce::uint32)(s.x * 3 + s.y), false);
    /* the cheeks: old floorboards, and their shadow on the face */
    auto cl = fb_art::woodCheek(CHEEK, H, ART, false, 0.0f);
    auto cr = fb_art::woodCheek(CHEEK, H, ART, true, (float)(W - CHEEK));
    for (int s = 0; s < 2; s++) {
        float x0 = s ? (float)(W - CHEEK) : (float)CHEEK;
        juce::ColourGradient sh(Colour(0xa0000000), x0, 0, Colour(0x00000000), x0 + (s ? -16.0f : 16.0f), 0, false);
        g.setGradientFill(sh);
        g.fillRect(s ? juce::Rectangle<float>(x0 - 16, 0, 16, (float)H) : juce::Rectangle<float>(x0, 0, 16, (float)H));
    }
    g.setOpacity(1.0f); g.drawImage(cl, juce::Rectangle<float>(0, 0, (float)CHEEK, (float)H), juce::RectanglePlacement::stretchToFit);
    g.setOpacity(1.0f); g.drawImage(cr, juce::Rectangle<float>((float)(W - CHEEK), 0, (float)CHEEK, (float)H), juce::RectanglePlacement::stretchToFit);
    /* old floorboards: darker, browner than fresh oak */
    g.setColour(Colour(0x8a2a160a));
    g.fillRect(0, 0, CHEEK, H); g.fillRect(W - CHEEK, 0, CHEEK, H);
}

void Panel::paint(juce::Graphics &g)
{
    if (backgroundCache == nullptr) {
        backgroundCache = new juce::Image(juce::Image::RGB, (int)(W * ART), (int)(H * ART), true, juce::SoftwareImageType());
        juce::Graphics bg(*backgroundCache);
        bg.addTransform(juce::AffineTransform::scale(ART));
        paintBackground(bg);
    }
    g.drawImage(*backgroundCache, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}

/* ----------------------------------------------------------------------------------- editor --- */
HeulsuseEditor::HeulsuseEditor(HeulsuseProcessor &p) : AudioProcessorEditor(p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    addAndMakeVisible(help);
    tips = std::make_unique<swtd::Tips>(this, "heulsuse", kTips);
    tips->setFinder([this](juce::Component &c, juce::Point<int>) {
        swtd::Found f;
        if (auto *ctl = dynamic_cast<hs_ui::Control *>(&c)) f.param = proc.param(ctl->param);
        else if (dynamic_cast<hs_ui::Arrow *>(&c)) f.label = "ALTITUDE";
        else if (dynamic_cast<hs_ui::RoundButton *>(&c)) f.label = "PARADIGM";
        else if (dynamic_cast<hs_ui::Label *>(&c)) f.label = "LABEL";
        return f;
    });
    const double ratio = (double)hs_ui::Panel::W / hs_ui::Panel::H;
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio(ratio);
    setResizeLimits(600, (int)(600 / ratio), 3000, (int)(3000 / ratio));
    /* the first size: the last one used, at most the standard size and 70 % of the screen */
    double s = proc.uiScale > 0.1 ? proc.uiScale : winsize::last(0.9);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
        auto a = d->userArea;
        s = juce::jmin(s, 0.7 * a.getWidth() / hs_ui::Panel::W, 0.7 * a.getHeight() / hs_ui::Panel::H);
        if (proc.uiScale <= 0.1) s = juce::jmin(s, 1.0);
    }
    s = juce::jmax(0.4, s);
    setSize((int)std::lround(hs_ui::Panel::W * s), (int)std::lround(hs_ui::Panel::H * s));
}
HeulsuseEditor::~HeulsuseEditor()
{
    double s = (double)getWidth() / hs_ui::Panel::W;
    proc.uiScale = s;
    winsize::remember(s);
}
void HeulsuseEditor::resized()
{
    float s = (float)getWidth() / (float)hs_ui::Panel::W;
    panel.setBounds(0, 0, hs_ui::Panel::W, hs_ui::Panel::H);
    panel.setTransform(juce::AffineTransform::scale(s));
    /* the ? and the Ko-fi button: on the right strip, level with omen and paradigm on the left */
    help.kofiAt((float)(hs_ui::Panel::W - (hs_ui::Panel::CHEEK + 80)) / hs_ui::Panel::W, 535.0f / hs_ui::Panel::H);
    help.place((float)(hs_ui::Panel::W - (hs_ui::Panel::CHEEK + 80)) / hs_ui::Panel::W, 430.0f / hs_ui::Panel::H, 26.0f / hs_ui::Panel::W);
}
