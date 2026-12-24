/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz (HEULSUSE) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include "BinaryData.h"
#include "TipsText.h"
#include "WindowSize.h"
#include <cmath>
#include "../common/SwtdPicture.h"

using namespace hs_ui;
using juce::Colour;
using P2 = juce::Point<float>;
using IRect = juce::Rectangle<int>;

namespace {
constexpr float PI = 3.14159265f;
/* where things are (panel units, as in the 3D scene) */
constexpr int KNOBS = Panel::KNOBS;           /* eight in the row; GAIN and VOL beside the window, over OCTAVE */
constexpr float KNOB_X[KNOBS] = { 260, 393, 526, 659, 800, 933, 1066, 1199, 1365, 1365 }, KNOB_Y[KNOBS] = { 615, 615, 615, 615, 615, 615, 615, 615, 158, 338 };
constexpr float SPRITE_X[KNOBS] = { 60, 184, 308, 432, 572, 696, 820, 944, 1060, 1180 };      /* in knobs.jpg */
const int KNOB_PARAM[KNOBS] = { hs::SINK, hs::WOBBLE, hs::ARRIVE, hs::STAY, hs::REVERB, hs::CHORUS, hs::DST, hs::DROWN, hs::GAIN, hs::VOL };
constexpr int FADER_X = 145, FADER_TOP = 535;
const IRect WINDOW(102, 85, 1136, 366);
const P2 ALT_DOWN(1321, 580), ALT_UP(1409, 580), MOOD_AT(1330, 695), DEEP_AT(1405, 692), PULSE_AT(1365, 580);
constexpr float BASE_Y = 788;               /* the wordmark's line: the ?, the Ko-fi button and the maker's tag sit on it */
const Colour INK(0xffd3d9e0), AMBER(0xffffa24a);
juce::Image picture(const char *data, int size) { return swtd::soft(juce::ImageFileFormat::loadFrom(data, (size_t)size)); }
}

Art::Art()
{
    panel = picture(BinaryData::panel_jpg, BinaryData::panel_jpgSize);
    deep = picture(BinaryData::deep_png, BinaryData::deep_pngSize);
    knobs = picture(BinaryData::knobs_jpg, BinaryData::knobs_jpgSize);
    fader = picture(BinaryData::fader_png, BinaryData::fader_pngSize);
    tag = picture(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
    fog = picture(BinaryData::fog_jpg, BinaryData::fog_jpgSize);
    night = picture(BinaryData::night_jpg, BinaryData::night_jpgSize);
    drops = picture(BinaryData::drops_png, BinaryData::drops_pngSize);
    hand = juce::Typeface::createSystemTypefaceFor(BinaryData::ReenieBeanie_ttf, BinaryData::ReenieBeanie_ttfSize);
}

/* ---------------------------------------------------------------------------------- control --- */
Control::Control(Panel &p, int pr) : param(pr), panel(p) {}
float Control::value() const { return panel.proc.value(param); }
void Control::setValue(float v)
{
    auto *p = panel.proc.param(param);
    p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(0.0f, 1.0f, v)));
}
bool Control::hostMenu(const juce::MouseEvent &e)
{
    menuClick = e.mods.isPopupMenu();
    if (!menuClick) return false;
    swtd::MidiLearn::showMenuFor(*this, panel.proc.param(param));       /* MIDI learn, then the host's own menu */
    return true;
}
void Control::begin() { if (!open) { open = true; swtd::gestureBegin(panel.proc.param(param)); } }
void Control::end() { if (open) { open = false; swtd::gestureEnd(panel.proc.param(param)); } }
void Control::mouseUp(const juce::MouseEvent &) { end(); menuClick = false; }
void Control::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    auto *p = panel.proc.param(param);
    begin(); p->setValueNotifyingHost(p->getDefaultValue());        /* (closed by the mouse coming up) */
    startV = value();
}
void Control::wheel(const juce::MouseWheelDetails &w, float dir)
{
    int st = swtd::wheelSteps(this, w);
    if (st == 0) return;
    swtd::gestureTouch(this, panel.proc.param(param));
    setValue(value() + dir * (float)st * 0.02f);
}

/* waiting for a controller (MIDI Learn): an amber line around the control, breathing */
static void waiting(juce::Graphics &g, const juce::Path &around, float phase)
{
    const float a = 0.55f + 0.45f * std::sin(phase);
    g.setColour(AMBER.withAlpha(0.16f * a)); g.strokePath(around, juce::PathStrokeType(5.0f));
    g.setColour(AMBER.withAlpha(0.35f + 0.6f * a)); g.strokePath(around, juce::PathStrokeType(1.8f));
}
bool Panel::learning(int p) const { return proc.midiLearn.isLearning(proc.apvts.getParameter(hs::ID[p])->getParameterIndex()); }

/* ------------------------------------------------------------------------------------- knob --- */
Knob::Knob(Panel &p, int pr, int i) : Control(p, pr), index(i) {}
bool Knob::hitTest(int x, int y) { return P2((float)x, (float)y).getDistanceFrom({ SIZE * 0.5f, SIZE * 0.5f }) < SIZE * 0.5f; }
void Knob::paint(juce::Graphics &g)
{
    /* the whole knob turns: its knurling comes round every 6 degrees, so eight steps of one ridge are every position.
       The lamp's two fans on the turned face stay where they are, as on real metal; the milled notch goes round */
    const float a = -135.0f + 270.0f * value(), c = SIZE * 0.5f, rad = a * PI / 180.0f;
    float turn = std::fmod((a + 135.0f) / 6.0f, 1.0f);
    const auto &img = panel.knobSprite[index][(int)(turn * 8.0f) & 7];
    g.drawImage(img, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    const P2 dir(std::sin(rad), -std::cos(rad)), mid(c, c);
    juce::Random own(index * 77 + 5);                   /* a few hairlines, each knob its own */
    for (int i = 0; i < 4; i++) {
        float r = 10.0f + own.nextFloat() * 22.0f, from = rad + own.nextFloat() * 6.28f, len = 0.12f + own.nextFloat() * 0.35f;
        juce::Path p; p.addCentredArc(c, c, r, r, 0, from, from + len, true);
        g.setColour(Colour(0xff10151c).withAlpha(0.06f + 0.08f * own.nextFloat())); g.strokePath(p, juce::PathStrokeType(0.6f));
    }
    /* the notch: cut into the face, its far wall catches the lamp (which stands at the top left) */
    auto cut = [&](P2 off, float w, Colour col) {
        juce::Path p; p.startNewSubPath(mid + dir * 15.0f + off); p.lineTo(mid + dir * 35.5f + off);
        g.setColour(col); g.strokePath(p, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    cut({ 0.8f, 0.8f }, 3.6f, Colour(0xb0ffffff));
    cut({ -0.4f, -0.4f }, 3.6f, Colour(0x60000000));
    cut({ 0, 0 }, 3.2f, Colour(0xff10151d));
    if (panel.learning(param)) { juce::Path o; o.addEllipse(getLocalBounds().toFloat().reduced(3.0f)); waiting(g, o, panel.breath); }
}
void Knob::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = value(); begin(); }
void Knob::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || !open) return;
    setValue(startV - (float)e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f));
}
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) { wheel(w, 1); }

/* ------------------------------------------------------------------------------------ fader --- */
void Fader::paint(juce::Graphics &g)
{
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(panel.art->fader, juce::Rectangle<float>(0, value() * (float)TRAVEL, 100, CAP_H), juce::RectanglePlacement::stretchToFit);
    if (panel.learning(param)) { juce::Path o; o.addRoundedRectangle(15.0f, value() * (float)TRAVEL + 36.0f, 70.0f, 48.0f, 7.0f); waiting(g, o, panel.breath); }
}
void Fader::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    begin();
    float cap = value() * (float)TRAVEL + (float)CAP_H * 0.5f;
    if (std::abs(e.position.y - cap) > 26.0f) setValue((e.position.y - (float)CAP_H * 0.5f) / (float)TRAVEL);
    startV = value();
}
void Fader::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || !open) return;
    setValue(startV + (float)e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 4.0f : 1.0f) / (float)TRAVEL);
}
void Fader::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) { wheel(w, -1); }

/* ------------------------------------------------------------------------------ the buttons --- */
void Button::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat(); auto c = r.getCentre();
    if (dir == 0 && panel.proc.mood.load())         /* armed: the next key chooses; it glows around its rim */
        for (int i = 0; i < 6; i++) { float d = 20.0f + (float)i * 1.6f; g.setColour(AMBER.withAlpha(0.32f / (1.0f + (float)i))); g.drawEllipse(c.x - d, c.y - d, 2 * d, 2 * d, 1.8f); }
    if (panel.learning(dir ? hs::OCTAVE : hs::PRESET)) { juce::Path o; o.addEllipse(r.reduced(3.0f)); waiting(g, o, panel.breath); }
    if (!down) return;
    juce::Path p;                                       /* pressed: it sinks out of the light */
    if (dir == 0) p.addEllipse(c.x - 20, c.y - 20, 40, 40);
    else { float d = (float)dir; p.addTriangle(c.x - d * 15, c.y - 22, c.x - d * 15, c.y + 22, c.x + d * 23, c.y); }
    g.setColour(Colour(0x78000408)); g.fillPath(p);
}
void Button::mouseDown(const juce::MouseEvent &e)
{
    /* (MOOD's right click: a controller that runs through the presets) */
    if (swtd::MidiLearn::showMenu(*this, e, panel.proc.param(dir ? hs::OCTAVE : hs::PRESET))) return;
    down = true; repaint();
    if (dir == 0) { panel.proc.mood = true; return; }       /* held: a key chooses; let go without one: the next preset */
    /* both together (the other one held, or pressed just before): back to the middle */
    auto now = juce::Time::getMillisecondCounter();
    bool both = (dir < 0 ? panel.altUp.down : panel.altDown.down) || (panel.lastArrowDir == -dir && now - panel.lastArrow < 250);
    auto *p = panel.proc.param(hs::OCTAVE);
    float nv = both ? 0.0f : juce::jlimit(-3.0f, 3.0f, panel.proc.value(hs::OCTAVE) + (float)dir);
    swtd::gestureBegin(p); p->setValueNotifyingHost(p->convertTo0to1(nv)); swtd::gestureEnd(p);
    panel.lastArrow = now; panel.lastArrowDir = dir;
}
void Button::mouseUp(const juce::MouseEvent &e)
{
    if (dir == 0 && down && panel.proc.mood.exchange(false) && getLocalBounds().contains(e.getPosition())) panel.step(1);
    down = false; repaint();
}

void Switch::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    if (panel.proc.value(hs::DEEP) > 0.5f) g.drawImage(panel.art->deep, r, juce::RectanglePlacement::stretchToFit);
    if (panel.learning(hs::DEEP)) { juce::Path o; o.addEllipse(r.withSizeKeepingCentre(62, 62).translated(0, 2)); waiting(g, o, panel.breath); }
}
void Switch::mouseDown(const juce::MouseEvent &e)
{
    auto *p = panel.proc.param(hs::DEEP);
    if (swtd::MidiLearn::showMenu(*this, e, p)) return;
    swtd::gestureBegin(p); p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f); swtd::gestureEnd(p); repaint();
}
void Lamp::paint(juce::Graphics &g)
{
    if (shown < 0.01f) return;
    /* from within: nearly white in the middle, deep amber at the rim; its light falls on the lacquer and is gone well
       before the component ends */
    const float on = juce::jlimit(0.0f, 1.0f, shown); auto c = getLocalBounds().toFloat().getCentre();
    juce::ColourGradient halo(Colour(0xffff8a2a).withAlpha(0.42f * on), c.x, c.y, Colour(0x00ff8a2a), c.x + 27, c.y, true);
    halo.addColour(0.30, Colour(0xffff8a2a).withAlpha(0.24f * on)); halo.addColour(0.6, Colour(0xffff7a1a).withAlpha(0.06f * on));
    g.setGradientFill(halo); g.fillEllipse(c.x - 27, c.y - 27, 54, 54);
    juce::ColourGradient core(Colour(0xfffff0d2).withAlpha(on), c.x - 0.8f, c.y - 0.8f, Colour(0xffd4560c).withAlpha(on), c.x + 9, c.y, true);
    core.addColour(0.45, Colour(0xffffb052).withAlpha(on));
    g.setGradientFill(core); g.fillEllipse(c.x - 8.4f, c.y - 8.4f, 16.8f, 16.8f);
}

/* ------------------------------------------------------------------------------- the window --- */
Window::Window(Panel &p) : panel(p), view(juce::Image::RGB, PW, PH, true, juce::SoftwareImageType())
{
    auto take = [](const juce::Image &src, std::vector<juce::uint8> &to, bool alpha) {
        auto img = src.convertedToFormat(alpha ? juce::Image::ARGB : juce::Image::RGB);
        const int n = alpha ? 4 : 3;
        to.assign((size_t)(PW * PH * n), 0);
        if (img.getWidth() != PW || img.getHeight() != PH) { jassertfalse; return; }
        juce::Image::BitmapData b(img, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < PH; y++)
            for (int x = 0; x < PW; x++) {
                auto *o = &to[(size_t)((y * PW + x) * n)];
                if (alpha) { auto c = b.getPixelColour(x, y).getPixelARGB(); o[0] = c.getRed(); o[1] = c.getGreen(); o[2] = c.getBlue(); o[3] = c.getAlpha(); }   /* (premultiplied) */
                else { auto c = b.getPixelColour(x, y); o[0] = c.getRed(); o[1] = c.getGreen(); o[2] = c.getBlue(); }
            }
    };
    take(panel.art->fog, fog, false); take(panel.art->night, night, false); take(panel.art->drops, drops, true);
    text.assign((size_t)(PW * PH), 0); before = text; track = text;
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void Window::write(const juce::String &name, bool atOnce)
{
    before.swap(text);
    juce::Image m(juce::Image::SingleChannel, PW, PH, true, juce::SoftwareImageType());
    {
        juce::Graphics g(m);
        g.setColour(juce::Colours::white);
        juce::GlyphArrangement ga;
        ga.addLineOfText(juce::Font(juce::FontOptions(panel.art->hand).withHeight(330.0f)), name.toLowerCase(), 0, 0);
        juce::Path p; ga.createPath(p);
        auto b = p.getBounds();
        float s = juce::jmin(1.25f, 0.74f * (float)PW / juce::jmax(1.0f, b.getWidth()), 0.62f * (float)PH / juce::jmax(1.0f, b.getHeight()));
        p.applyTransform(juce::AffineTransform::translation(-b.getCentreX(), -b.getCentreY()).scaled(s).rotated(-0.012f).translated((float)PW * 0.5f, (float)PH * 0.45f));
        g.fillPath(p); g.strokePath(p, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (int d : { -1, 1 }) {                       /* two small marks: there is a name before and one after */
            float x = d < 0 ? 58.0f : (float)PW - 58.0f, y = (float)PH * 0.5f, f = (float)d; juce::Path a;
            a.startNewSubPath(x - f * 11, y - 25); a.quadraticTo(x + f * 8, y - 6, x + f * 12, y); a.quadraticTo(x + f * 2, y + 14, x - f * 13, y + 26);
            g.strokePath(a, juce::PathStrokeType(9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    /* the fog's edge is soft */
    juce::Image::BitmapData b(m, juce::Image::BitmapData::readOnly);
    for (int y = 1; y < PH - 1; y++)
        for (int x = 1; x < PW - 1; x++) {
            int s = 0;
            for (int j = -1; j <= 1; j++) { auto *l = b.getLinePointer(y + j); s += l[(x - 1) * b.pixelStride] + 2 * l[x * b.pixelStride] + l[(x + 1) * b.pixelStride]; }
            text[(size_t)(y * PW + x)] = (juce::uint8)(s / 12);
        }
    reveal = atOnce ? 1.0f : 0.0f;
    if (atOnce) redraw({ 0, 0, PW, PH });
}

void Window::compose(IRect a)
{
    a = a.getIntersection({ 0, 0, PW, PH });
    if (a.isEmpty()) return;
    juce::Image::BitmapData out(view, a.getX(), a.getY(), a.getWidth(), a.getHeight(), juce::Image::BitmapData::readWrite);
    std::vector<int> wipe((size_t)a.getWidth());        /* the finger comes from the left; the old name fogs up meanwhile */
    for (int i = 0; i < a.getWidth(); i++) wipe[(size_t)i] = (int)(256.0f * juce::jlimit(0.0f, 1.0f, (reveal * 1.15f * (float)PW - (float)(a.getX() + i)) / (0.1f * (float)PW)));
    const int old = (int)(256.0f * juce::jlimit(0.0f, 1.0f, 1.0f - reveal * 1.6f));
    for (int y = a.getY(); y < a.getBottom(); y++) {
        auto *line = out.getLinePointer(y - a.getY());
        for (int x = a.getX(); x < a.getRight(); x++) {
            const size_t i = (size_t)(y * PW + x);
            int c = juce::jmax((text[i] * wipe[(size_t)(x - a.getX())]) >> 8, (before[i] * old) >> 8, (int)track[i]);
            const auto *f = &fog[i * 3], *n = &night[i * 3], *d = &drops[i * 4];
            const int wet = 255 - (juce::jmin(c, (int)juce::jmax(text[i], before[i])) * 3) / 4;    /* the finger took the drops along */
            const int keep = 255 - d[3] * wet / 255;
            int v[3];
            for (int k = 0; k < 3; k++) v[k] = juce::jmin(255, ((f[k] * (255 - c) + n[k] * c) / 255) * keep / 255 + d[k] * wet / 255);
            ((juce::PixelRGB *)(line + (x - a.getX()) * out.pixelStride))->setARGB(255, (juce::uint8)v[0], (juce::uint8)v[1], (juce::uint8)v[2]);
        }
    }
}
IRect Window::around(const Run &d) { int r = (int)std::ceil(d.r * 2.1f) + 2; return IRect((int)d.x - r, (int)d.y - r, 2 * r + 1, 2 * r + 1); }

/* a running drop: a little lens - the night upside down in it, dark at its lower rim, the lamp as a point on it */
void Window::bead(const Run &d, IRect clip)
{
    auto a = around(d).getIntersection(clip).getIntersection({ 0, 0, PW, PH });
    if (a.isEmpty()) return;
    juce::Image::BitmapData out(view, a.getX(), a.getY(), a.getWidth(), a.getHeight(), juce::Image::BitmapData::readWrite);
    for (int y = a.getY(); y < a.getBottom(); y++)
        for (int x = a.getX(); x < a.getRight(); x++) {
            float X = ((float)x + 0.5f - d.x) / d.r, Y = ((float)y + 0.5f - d.y) / d.r;
            Y *= Y < 0 ? 0.55f : 0.86f;                 /* drawn out upwards */
            float q = 1.0f - X * X - Y * Y;
            if (q <= 0) continue;
            float cover = juce::jmin(1.0f, q * d.r * 0.55f), nz = std::sqrt(q);
            int sx = juce::jlimit(0, PW - 1, (int)(d.x - X * d.r * 5.0f)), sy = juce::jlimit(0, PH - 1, (int)(d.y - Y * d.r * 9.0f));
            const auto *n = &night[(size_t)(sy * PW + sx) * 3];
            float spec = std::pow(juce::jmax(0.0f, -0.52f * X - 0.60f * Y + 0.61f * nz), 40.0f), rim = juce::jmax(0.0f, Y) * (1.0f - nz) * 0.7f;
            float glow = juce::jmax(0.0f, 0.35f * X + 0.75f * Y) * (1.0f - nz) * 60.0f;
            auto *p = (juce::PixelRGB *)(out.getLinePointer(y - a.getY()) + (x - a.getX()) * out.pixelStride);
            auto mix = [&](int under, float over) { return (juce::uint8)juce::jlimit(0.0f, 255.0f, (float)under * (1 - cover) + cover * over); };
            p->setARGB(255, mix(p->getRed(), (float)n[0] * 1.35f * (1 - rim) + 235 * spec + glow * 0.8f), mix(p->getGreen(), (float)n[1] * 1.35f * (1 - rim) + 243 * spec + glow * 0.95f),
                       mix(p->getBlue(), (float)n[2] * 1.35f * (1 - rim) + 255 * spec + glow));
        }
}
void Window::redraw(IRect a)
{
    a = a.getIntersection({ 0, 0, PW, PH });
    if (a.isEmpty()) return;
    compose(a);
    for (auto &d : runs) bead(d, a);
    repaint((a.toFloat() * ((float)WINDOW.getWidth() / (float)PW)).getSmallestIntegerContainer().expanded(1));
}
void Window::drop(float across)
{
    if (runs.size() >= 7) return;
    Run d;
    d.x = juce::jlimit(30.0f, (float)PW - 30.0f, across * (float)PW + (rnd.nextFloat() - 0.5f) * 110.0f);
    d.y = rnd.nextFloat() * (float)PH * 0.35f + 10; d.end = juce::jmin((float)PH + 30.0f, d.y + (0.35f + 0.75f * rnd.nextFloat()) * (float)PH);
    d.r = 6.5f + 4.0f * rnd.nextFloat(); d.speed = 60.0f + 110.0f * rnd.nextFloat(); d.phase = rnd.nextFloat() * 6.28f; d.age = 0; d.resting = false;
    runs.push_back(d);
    tracks.push_back({ IRect((int)d.x, (int)d.y, 1, 1).expanded(3), 1.0f });
    redraw(around(d));
}
void Window::step(float dt)
{
    if (reveal < 1.0f) { reveal = juce::jmin(1.0f, reveal + dt / 0.7f); redraw({ 0, 0, PW, PH }); }
    for (size_t i = 0; i < runs.size();) {
        auto &d = runs[i];
        d.age += dt;
        auto was = around(d);
        if (!d.resting) {
            /* it hesitates, lets go, hesitates */
            float go = juce::jmax(0.06f, 0.55f + 0.75f * std::sin(d.age * 2.3f + d.phase) + 0.4f * std::sin(d.age * 5.1f));
            float y1 = juce::jmin(d.end, d.y + d.speed * go * dt * juce::jmin(1.0f, d.age * 1.5f));
            const float w = d.r * 0.42f;
            auto area = IRect((int)(d.x - w) - 3, (int)d.y - 4, (int)(2 * w) + 9, (int)(y1 - d.y) + 9);
            for (float y = d.y; y <= y1; y += 1.0f) {
                d.x += 0.35f * std::sin(y * 0.043f + d.phase) * std::sin(y * 0.0171f + 2 * d.phase);
                float ww = w * (0.85f + 0.15f * std::sin(y * 0.09f + d.phase));
                for (int x = (int)(d.x - ww) - 1; x <= (int)(d.x + ww) + 1; x++)
                    if (x >= 0 && x < PW && y >= 0 && y < (float)PH) {
                        auto &t = track[(size_t)((int)y * PW + x)];
                        t = juce::jmax(t, (juce::uint8)(230.0f * juce::jlimit(0.0f, 1.0f, ww + 0.7f - std::abs((float)x - d.x))));
                    }
            }
            d.y = y1;
            for (auto &t : tracks) if (t.area.expanded(8).intersects(area)) { t.area = t.area.getUnion(area); t.left = juce::jmax(t.left, 1.0f); break; }
            if (d.y >= d.end) { d.resting = true; d.age = 0; }
            redraw(was.getUnion(around(d)).getUnion(area));
        } else if (d.age > 5.0f || d.y > (float)PH + 20) {
            runs.erase(runs.begin() + (std::ptrdiff_t)i); redraw(was); continue;
        }
        i++;
    }
    /* the tracks fog up again */
    if (!tracks.empty() && (sinceFade += dt) > 0.4f) {
        sinceFade = 0;
        for (size_t i = 0; i < tracks.size();) {
            auto a = tracks[i].area.getIntersection({ 0, 0, PW, PH }); bool any = false;
            for (int y = a.getY(); y < a.getBottom(); y++)
                for (int x = a.getX(); x < a.getRight(); x++) { auto &t = track[(size_t)(y * PW + x)]; if (t) { t = (juce::uint8)juce::jmax(0, t - 7); any |= t > 0; } }
            redraw(a);
            bool busy = false; for (auto &d : runs) busy |= !d.resting && a.expanded(12).contains((int)d.x, (int)juce::jmin(d.y, (float)PH - 1));
            if (!any && !busy) tracks.erase(tracks.begin() + (std::ptrdiff_t)i); else i++;
        }
    }
}
void Window::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    juce::Path pane; pane.addRoundedRectangle(r.reduced(0.5f), 27.0f);
    juce::Graphics::ScopedSaveState s(g);
    g.reduceClipRegion(pane);
    g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
    g.drawImage(view, r, juce::RectanglePlacement::stretchToFit);
    /* the seal's shadow on the glass (the lamp stands at the top left), and a breath of the room in it */
    g.setGradientFill(juce::ColourGradient(Colour(0x90000206), 0, 0, Colour(0x00000206), 0, 20, false)); g.fillRect(r.withHeight(20));
    g.setGradientFill(juce::ColourGradient(Colour(0x70000206), 0, 0, Colour(0x00000206), 16, 0, false)); g.fillRect(r.withWidth(16));
    g.setGradientFill(juce::ColourGradient(Colour(0x38000206), r.getRight(), 0, Colour(0x00000206), r.getRight() - 9, 0, false)); g.fillRect(r.withLeft(r.getRight() - 9));
    g.setGradientFill(juce::ColourGradient(Colour(0x38000206), 0, r.getBottom(), Colour(0x00000206), 0, r.getBottom() - 9, false)); g.fillRect(r.withTop(r.getBottom() - 9));
    g.setGradientFill(juce::ColourGradient(Colour(0x14dcecff), 60, 0, Colour(0x00dcecff), 420, 300, false)); g.fillRect(r);
}
void Window::mouseDown(const juce::MouseEvent &e)
{
    if (!e.mods.isPopupMenu()) { panel.step(e.position.x < (float)getWidth() * 0.5f ? -1 : 1); return; }
    juce::PopupMenu m;
    int cur = (int)std::lround(panel.proc.value(hs::PRESET));
    for (int k = 0; k < 6; k++) {
        m.addSectionHeader(heul::KINDS[k]);
        for (int i = 0; i < heul::NPRESETS; i++) if (heul::PRESETS[i].kind == k) m.addItem(i + 1, heul::PRESETS[i].name, true, i == cur);
    }
    m.showMenuAsync(juce::PopupMenu::Options().withMousePosition(), [sp = juce::Component::SafePointer<Panel>(&panel)](int r) { if (r > 0 && sp) sp->choose(r - 1); });
}

/* ------------------------------------------------------------------------------------ panel --- */
Panel::Panel(HeulsuseProcessor &p)
    : proc(p), closer(*this, hs::CLOSER), altDown(*this, -1), altUp(*this, 1), mood(*this, 0), deep(*this), pulse(*this), window(*this)
{
    window.setBounds(WINDOW); addAndMakeVisible(window);
    for (int i = 0; i < KNOBS; i++) {
        auto *k = knobs.add(new Knob(*this, KNOB_PARAM[i], i));
        k->setBounds((int)KNOB_X[i] - Knob::SIZE / 2, (int)KNOB_Y[i] - Knob::SIZE / 2, Knob::SIZE, Knob::SIZE);
        addAndMakeVisible(k);
    }
    closer.setBounds(FADER_X - 50, FADER_TOP - Fader::CAP_H / 2, 100, Fader::TRAVEL + Fader::CAP_H); addAndMakeVisible(closer);
    auto at = [this](juce::Component &c, P2 o, int w, int h) { c.setBounds((int)o.x - w / 2, (int)o.y - h / 2, w, h); addAndMakeVisible(c); };
    at(altDown, ALT_DOWN, 64, 64); at(altUp, ALT_UP, 64, 64); at(mood, MOOD_AT, 64, 64); at(deep, DEEP_AT, 100, 85); at(pulse, PULSE_AT, 100, 80);
    for (int i = 0; i < hs::NPARAM; i++) drawn[i] = proc.value(i);
    window.write(heul::PRESETS[(int)drawn[hs::PRESET]].name, true);
    seenNotes = proc.notes.load();
    startTimerHz(30);
}
Panel::~Panel() { proc.mood = false; }
void Panel::choose(int i)
{
    auto *p = proc.param(hs::PRESET);
    swtd::gestureBegin(p); p->setValueNotifyingHost(p->convertTo0to1((float)i)); swtd::gestureEnd(p);
}
void Panel::step(int dir) { choose(((int)std::lround(proc.value(hs::PRESET)) + dir + heul::NPRESETS) % heul::NPRESETS); }
void Panel::timerCallback() { tick(1.0f / 30.0f); }
void Panel::tick(float dt)
{
    auto moved = [this](int p) { float v = proc.value(p); if (v == drawn[p]) return false; drawn[p] = v; return true; };
    for (auto *k : knobs) if (moved(k->param)) k->repaint();
    if (moved(hs::DEEP)) deep.repaint();
    if (moved(hs::CLOSER)) closer.repaint();
    if (moved(hs::PRESET)) window.write(heul::PRESETS[juce::jlimit(0, heul::NPRESETS - 1, (int)std::lround(drawn[hs::PRESET]))].name, false);
    /* a control that waits for its controller breathes; once more when it has it */
    breath = std::fmod(breath + dt * 5.0f, 6.2831853f);
    int waits = -1;
    for (int i = 0; i < hs::NPARAM; i++) if (learning(i)) waits = i;
    if (waits >= 0 || waits != waited) {
        for (int w : { waits, waited }) {
            for (auto *k : knobs) if (k->param == w) k->repaint();
            if (w == hs::CLOSER) closer.repaint();
            if (w == hs::OCTAVE) { altDown.repaint(); altUp.repaint(); }
            if (w == hs::PRESET) mood.repaint();
            if (w == hs::DEEP) deep.repaint();
        }
        waited = waits;
    }
    float o = proc.pulse.load();
    if (std::abs(o - pulse.shown) > 0.01f) { pulse.shown += (o - pulse.shown) * 0.35f; pulse.repaint(); }
    if (bool a = proc.mood.load(); a != armed) { armed = a; mood.repaint(); }
    /* every note a drop, low ones left, high ones right; a long chord lets one go now and then */
    int n = proc.notes.load();
    if (n != seenNotes) { seenNotes = n; window.drop(juce::jlimit(0.0f, 1.0f, ((float)proc.lastNote.load() - 33.0f) / 60.0f)); untilDrop = 1.6f; }
    else if (proc.held.load() > 0 && (untilDrop -= dt) < 0) { window.drop(rnd.nextFloat()); untilDrop = 1.4f + 2.0f * rnd.nextFloat(); }
    window.step(dt);
}
void Panel::sharp(float s)
{
    if (std::abs(s - scale) < 0.001f) return;
    scale = s;
    /* big downscales by a proper filter, once: the print stays crisp */
    bg = art->panel.rescaled((int)std::lround(W * s), (int)std::lround(H * s), juce::Graphics::highResamplingQuality);
    const int n = juce::jmax(8, (int)std::lround(Knob::SIZE * s));
    for (int i = 0; i < KNOBS; i++)
        for (int k = 0; k < 8; k++) {
            IRect from((int)((SPRITE_X[i] - Knob::SIZE * 0.5f) * 2), k * 240 + 120 - Knob::SIZE, Knob::SIZE * 2, Knob::SIZE * 2);
            auto img = art->knobs.getClippedImage(from).rescaled(n, n, juce::Graphics::highResamplingQuality).convertedToFormat(juce::Image::ARGB);
            img = juce::SoftwareImageType().convert(img);
            juce::Image::BitmapData b(img, juce::Image::BitmapData::readWrite);
            for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {   /* only the cap: it melts into the panel's ring */
                float d = std::hypot((float)x + 0.5f - (float)n * 0.5f, (float)y + 0.5f - (float)n * 0.5f) / s;
                float a = juce::jlimit(0.0f, 1.0f, (49.0f - d) / 3.0f);
                b.setPixelColour(x, y, b.getPixelColour(x, y).withAlpha(a));
            }
            knobSprite[i][k] = img;
        }
    repaint();
}
void Panel::paint(juce::Graphics &g)
{
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(bg.isValid() ? bg : art->panel, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    /* the maker's tag, printed like the rest */
    const auto &t = art->tag;
    float w = 118.0f, h = w * (float)t.getHeight() / (float)juce::jmax(1, t.getWidth());
    g.setOpacity(0.78f); g.drawImage(t, juce::Rectangle<float>(1407.0f - w, BASE_Y - h * 0.5f, w, h), juce::RectanglePlacement::stretchToFit);
}

/* ----------------------------------------------------------------------------------- editor --- */
HeulsuseEditor::HeulsuseEditor(HeulsuseProcessor &p) : AudioProcessorEditor(p), panel(p), proc(p)
{
    addAndMakeVisible(panel);
    addAndMakeVisible(help);
    tips = std::make_unique<swtd::Tips>(this, "heulsuse", kTips);
    tips->setFinder([this](juce::Component &c, juce::Point<int>) {
        swtd::Found f;
        if (auto *ctl = dynamic_cast<Control *>(&c)) f.param = proc.param(ctl->param);
        else if (auto *b = dynamic_cast<Button *>(&c)) f.label = b->dir ? "OCTAVE" : "MOOD";
        else if (dynamic_cast<Switch *>(&c)) f.label = "DEEP";
        else if (dynamic_cast<Window *>(&c)) f.label = "WINDOW";
        return f;
    });
    const double ratio = (double)Panel::W / Panel::H;
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio(ratio);
    setResizeLimits(600, (int)(600 / ratio), 3000, (int)(3000 / ratio));
    /* the first size: the last one used, at most the standard size and 70 % of the screen */
    double s = proc.uiScale > 0.1 ? proc.uiScale : juce::jmin(1.0, winsize::last(0.8));
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
        auto a = d->userArea; double part = proc.uiScale > 0.1 ? 0.95 : 0.7;
        if (!a.isEmpty()) s = juce::jmin(s, part * a.getWidth() / Panel::W, part * a.getHeight() / Panel::H);
    }
    s = juce::jmax(0.4, s);
    setSize((int)std::lround(Panel::W * s), (int)std::lround(Panel::H * s));
}
HeulsuseEditor::~HeulsuseEditor()
{
    proc.uiScale = (double)getWidth() / Panel::W;
    winsize::remember(proc.uiScale);
}
void HeulsuseEditor::resized()
{
    float s = (float)getWidth() / (float)Panel::W;
    panel.setBounds(0, 0, Panel::W, Panel::H);
    panel.setTransform(juce::AffineTransform::scale(s));
    /* the ? and the Ko-fi button: on the wordmark's line, in the middle under the gap between the two groups of knobs */
    help.kofiAt(752.5f / Panel::W, BASE_Y / Panel::H);
    help.place(706.5f / Panel::W, BASE_Y / Panel::H, 28.0f / Panel::W);
    if (panel.scale == 0) timerCallback(); else startTimer(120);        /* (while dragging: stretched; then sharp again) */
}
void HeulsuseEditor::timerCallback()
{
    stopTimer();
    float dpi = 1.0f;
    if (auto *d = juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds())) dpi = (float)d->scale;
    panel.sharp(juce::jlimit(0.2f, 2.0f, (float)getWidth() / (float)Panel::W * dpi));
}
