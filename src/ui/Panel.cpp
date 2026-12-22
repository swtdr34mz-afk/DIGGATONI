/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI; the panel's parts from HERZRASEN) */
#include "Panel.h"
#include "Render.h"
#include "Art.h"
#include "DotFont.h"
#include "Font45.h"
#include "BinaryData.h"
#include "../SwtdGesture.h"
#include <cmath>
#include <cstring>
using namespace td;
using dfui::renderKnob;
using dfui::renderRectButton;
using dfui::shadowMargin;
namespace dgui
{
/* The fonts: held while a window is open, let go with the last one - never in statics (FL Studio hung on closing). */
Shared::Shared()
    : semi(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize)),
      bold(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize))
{
}
juce::Font font(float size, bool bold)
{
    juce::SharedResourcePointer<Shared> sh;
    return juce::Font(juce::FontOptions(bold ? sh->bold : sh->semi).withHeight(size));
}
namespace
{
/* the colours: the print (white, the second functions in a warm sand), ONE glow for everything lit: tomato orange */
const juce::Colour PRINT_W(0xffece8e2), MINT(0xffe8c8a0), GLOW(0xffff6a2c), GLOW_HOT(0xffffb487);
const juce::Colour KEY_LIT = GLOW, REC_RED = GLOW, PLAY_GREEN = GLOW, OLED(0xfff7e21e), CYAN = GLOW;
/* the lights in the colours of the hardware manual's cover art: pink, teal, lime, ochre, violet, orange. Each light
 * has its own place in the spectrum; now and then they glitch: for a few frames every light jumps to a random one of
 * the six, then all of them move one colour on (glitch::tick, from the panel's timer; UI thread only) */
namespace glitch
{
/* the mixes: COVER (all six), DEEP SEA (teal, blue, violet, lime), LAVA (orange, ochre, pink, magenta), ACID (lime,
   pink, cyan, yellow) */
const juce::Colour PALS[4][6] = {
    {juce::Colour(0xffe85fd6), juce::Colour(0xff3fdacf), juce::Colour(0xff8aec3c), juce::Colour(0xffeeae2c), juce::Colour(0xffa356ff), juce::Colour(0xffff7a42)},
    {juce::Colour(0xff3fdacf), juce::Colour(0xff3b7bff), juce::Colour(0xffa356ff), juce::Colour(0xff5ff0a0), juce::Colour(0xff2fb8ff), juce::Colour(0xff8aec3c)},
    {juce::Colour(0xffff7a42), juce::Colour(0xffeeae2c), juce::Colour(0xffff4f8b), juce::Colour(0xffe85fd6), juce::Colour(0xffff9a2e), juce::Colour(0xffd8325a)},
    {juce::Colour(0xff9cff2e), juce::Colour(0xffff3fd2), juce::Colour(0xff2ef6ff), juce::Colour(0xfffff23a), juce::Colour(0xffb44dff), juce::Colour(0xff9cff2e)}};
inline int mix = [] { const char *e = std::getenv("DG_PAL"); return e ? juce::jlimit(0, 3, std::atoi(e)) : 1; }();   /* (DEEP SEA, chosen) */
#define PAL PALS[mix]
inline int shift = 0, burst = 0, ver = 0;
inline uint32_t seed = 1;
inline juce::Colour col(int slot)
{
    int k = slot + shift;
    if (burst > 0) {   /* (a glitch: every light its own random colour) */
        uint32_t h = seed ^ ((uint32_t)slot * 0x9E3779B9u);
        h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
        k += (int)(h % 6u);
    }
    return PAL[((k % 6) + 6) % 6];
}
inline juce::Colour hot(int slot) { return col(slot).interpolatedWith(juce::Colours::white, 0.45f); }
inline bool tick()   /* 30 times a second: true when the colours changed */
{
    static juce::Random r(7);
    static const bool still = std::getenv("DG_NOGLITCH") != nullptr;   /* (the snapshot tool: the calm colours) */
    if (still) return false;
    if (burst > 0) {
        --burst;
        seed = (uint32_t)r.nextInt() | 1u;
        if (burst == 0) shift = (shift + 1) % 6;
        ++ver;
        return true;
    }
    if (r.nextInt(100) == 0) {   /* (about every 3 seconds) */
        burst = 3 + r.nextInt(5);
        seed = (uint32_t)r.nextInt() | 1u;
        ++ver;
        return true;
    }
    return false;
}
} // namespace glitch
constexpr float PRINT = 1.75f;   /* every legend's size, in one factor */
float physScale(juce::Graphics &g) { return g.getInternalContext().getPhysicalPixelScaleFactor(); }
void text(juce::Graphics &g, const juce::String &s, float cx, float cy, float size, juce::Colour c, bool bold = true, float w = 160.0f)
{
    size *= PRINT;
    g.setColour(c);
    auto f = font(size, bold);
    const float tw0 = juce::GlyphArrangement::getStringWidth(f, s);
    if (tw0 > w - 2.0f) {
        const float sq = juce::jmax(0.8f, (w - 2.0f) / tw0);
        f = f.withHorizontalScale(sq);
        if (tw0 * sq > w - 2.0f) f = font(size * (w - 2.0f) / (tw0 * sq), bold).withHorizontalScale(sq);
    }
    g.setFont(f);
    g.drawText(s, juce::Rectangle<float>(cx - w * 0.5f, cy - size, w, size * 2.0f), juce::Justification::centred, false);
}
/* a second function, printed under a key: sand, underlined */
void sub(juce::Graphics &g, const juce::String &s, float cx, float cy, float w = 90.0f)
{
    text(g, s, cx, cy, 9.0f, MINT, true, w);
    const float tw = juce::jmin(w - 4.0f, juce::GlyphArrangement::getStringWidth(font(9.0f * PRINT, true), s));
    g.setColour(MINT.withAlpha(0.75f));
    g.fillRect(cx - tw * 0.5f, cy + 5.8f * PRINT, tw, 1.2f);
}
/* the layout (panel units): the screen top left, the encoders right of it, the page keys under them, the navigation
   on the right, the mode keys and the transport under the screen, the sixteen trig keys along the bottom */
namespace L
{
/* the Digitone II's top, measured from a straight top view (788 x 650 px = 215 x 176 mm, square pixels):
   every key, knob and LED at its own place and in its own size */
inline juce::Point<float> P(float x, float y) { return {(x - 40.0f) * 1.6371f, (y - 690.0f) * 1.6246f}; }
const float TRIG_XS[8] = {255.4f, 353.6f, 451.8f, 550.1f, 649.9f, 748.1f, 848.0f, 946.2f};
inline float trigCol(int c) { return TRIG_XS[c]; }
constexpr float TRIGD = 98.2f;
constexpr float ROW_T1 = 810.7f, ROW_T2 = 947.2f;
inline juce::Point<float> trig(int i) { return {trigCol(i % 8), i < 8 ? ROW_T1 : ROW_T2}; }
const juce::Rectangle<float> SCREEN(183.4f, 130.0f, 446.9f, 303.8f);
const juce::Rectangle<float> OLED(225.2f, 173.6f, 360.0f, 184.0f);
const float ENC_X[4] = {712.1f, 870.9f, 1031.3f, 1195.1f}, ENC_Y[2] = {183.6f, 334.7f};
const float PAGE_X[6] = {708.8f, 805.4f, 903.7f, 1000.2f, 1098.5f, 1195.1f};
constexpr float PAGE_Y = 472.8f;
const float ICON_X[4] = {255.4f, 353.6f, 450.2f, 548.4f};
constexpr float ICON_Y = 536.1f;
const float TR_X[3] = {273.4f, 402.7f, 530.4f};
constexpr float TR_Y = 635.2f;
const juce::Point<float> VOLUME(91.7f, 186.8f),
    LEVEL(90.0f, 337.9f),
    FUNC(111.3f, 539.4f),
    KEYB(111.3f, 633.6f),
    TRK(109.7f, 745.7f),
    PTN(109.7f, 849.7f),
    SONG(108.0f, 952.0f),
    YES(708.8f, 584.9f),
    NO(708.8f, 682.3f),
    UP(903.7f, 584.9f),
    LEFTA(805.4f, 682.3f),
    DOWN(903.7f, 682.3f),
    RIGHT(1000.2f, 682.3f),
    PAGE_KEY(1177.0f, 680.7f),
    ARP(1070.6f, 810.7f),
    PLUS(1196.7f, 810.7f),
    NOTE(1070.6f, 947.2f),
    MINUS(1196.7f, 947.2f);
const float LED_X[4] = {1118.1f, 1155.8f, 1191.8f, 1227.8f};
const float LED_Y[2] = {573.5f, 607.6f};
} // namespace L
/* the name in the glass: DIGGATONI in a wide bold face, a rigatoni drawn in light beside it (its ridges, its open end) */
void drawName(juce::Graphics &g, float x, float cy)
{
    g.setColour(PRINT_W);
    g.setFont(font(30.0f, true).withExtraKerningFactor(0.02f));
    g.drawText("DIGGATONI", juce::Rectangle<float>(x, cy - 18.0f, 230.0f, 36.0f), juce::Justification::centredLeft, false);
    const float x0 = x + 196.0f, y = cy;
    juce::Path tube;
    tube.addRoundedRectangle(x0, y - 9.0f, 44.0f, 18.0f, 3.0f);
    for (int i = 1; i < 7; ++i) {   /* the ridges */
        const float rx = x0 + 6.3f * (float)i;
        tube.startNewSubPath(rx, y - 8.0f);
        tube.lineTo(rx - 1.0f, y + 8.0f);
    }
    tube.addEllipse(x0 + 38.0f, y - 9.0f, 9.0f, 18.0f);   /* the open end */
    tube.applyTransform(juce::AffineTransform::rotation(-0.22f, x0 + 22.0f, y));
    g.setColour(GLOW.withAlpha(0.3f));
    g.strokePath(tube, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(GLOW_HOT);
    g.strokePath(tube, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
/* a glow that stays inside its box: soft layers of a colour around a shape */
void glowPath(juce::Graphics &g, const juce::Path &p, juce::Colour c, float amount, float width)
{
    if (amount <= 0.01f) return;
    for (int i = 3; i >= 1; --i) {
        g.setColour(c.withAlpha(0.10f * amount));
        g.strokePath(p, juce::PathStrokeType(width + 2.2f * (float)i, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour(c.interpolatedWith(juce::Colours::white, 0.35f * amount).withAlpha(0.35f + 0.65f * amount));
    g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
float hashF(int x, int y, uint32_t s)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffff) / 16777216.0f;
}
float vnoiseF(float x, float y, uint32_t s)
{
    const int xi = (int)std::floor(x), yi = (int)std::floor(y);
    const float fx = x - (float)xi, fy = y - (float)yi, ux = fx * fx * (3 - 2 * fx), uy = fy * fy * (3 - 2 * fy);
    const float a = hashF(xi, yi, s), b = hashF(xi + 1, yi, s), c = hashF(xi, yi + 1, s), d = hashF(xi + 1, yi + 1, s);
    return a + (b - a) * ux + (c - a) * uy + (a - b - c + d) * ux * uy;
}
/* no part sits exactly like another in its hole: a hair turned, a hair off its place */
juce::AffineTransform seat(uint32_t seed, juce::Point<float> c, bool turn = true)
{
    const float a = turn ? (hashF((int)seed, 1, 91u) - 0.5f) * 0.016f : 0.0f;
    const float dx = (hashF((int)seed, 2, 91u) - 0.5f) * 1.0f, dy = (hashF((int)seed, 3, 91u) - 0.5f) * 1.0f;
    return juce::AffineTransform::rotation(a, c.x, c.y).translated(dx, dy);
}
} // namespace

struct Panel::Knob : juce::Component
{
    Panel &panel;
    int pidx;
    juce::RangedAudioParameter *param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> att;
    float d, value = 0.0f, dragStart = 0.0f;
    uint32_t seed;
    int dragY = 0;
    bool held = false;   /* (its gesture, open while the mouse holds it) */
    juce::Image cache;
    float cacheAngle = -100.0f, cacheScale = 0.0f;
    Knob(Panel &pn, int p, float cx, float cy, float dia, uint32_t sd) : panel(pn), pidx(-2), d(dia), seed(sd)
    {
        const float m = shadowMargin(d);
        setBounds(juce::Rectangle<float>(cx - d * 0.5f - m, cy - d * 0.5f - m, d + 2 * m, d + 2 * m).getSmallestIntegerContainer());
        rebind(p);
    }
    void rebind(int p)
    {
        if (p == pidx) return;
        letGo();
        pidx = p;
        att.reset();
        param = panel.proc.param(p);
        if (param != nullptr) {
            att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) { value = param->convertTo0to1(v); repaint(); });
            att->sendInitialUpdate();
        } else value = 0.5f;
    }
    float angle() const { return (value * 2.0f - 1.0f) * 2.618f; }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        const float a = angle();
        if (dfui::stale(cache, cacheScale, density) || std::fabs(a - cacheAngle) > 0.004f) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderKnob(d, dfui::KS_ENCODER, seed, sc, a);
            cacheAngle = a;
            cacheScale = sc;
        }
        const float m = shadowMargin(d);
        auto c = getLocalBounds().toFloat().getCentre();
        g.addTransform(seat(seed, c, false));
        g.drawImage(cache, juce::Rectangle<float>(0, 0, d + 2 * m, d + 2 * m).withCentre(c));
        /* the white dot on its cap */
        const float r = d * 0.36f;
        g.setColour(juce::Colours::white.withAlpha(0.92f));
        g.fillEllipse(juce::Rectangle<float>(4.2f, 4.2f).withCentre({c.x + r * std::sin(a), c.y - r * std::cos(a)}));
    }
    bool hitTest(int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < d * 0.6f; }
    void set(float v)
    {
        v = juce::jlimit(0.0f, 1.0f, v);
        if (att) att->setValueAsPartOfGesture(param->convertFrom0to1(v));
        else { value = v; repaint(); }
        if (pidx >= 0) panel.lastTouched = pidx, panel.lastTouchAt = juce::Time::getMillisecondCounter();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            if (param != nullptr)
                if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
                    if (auto *ctx = ed->getHostContext())
                        if (auto menu = ctx->getContextMenuForParameter(param)) menu->showNativeMenu(ed->getMouseXYRelative());
            return;
        }
        dragStart = value;
        dragY = e.getScreenY();
        if (att) swtd::gestureBegin(param), held = true;
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) set(dragStart + (float)(dragY - e.getScreenY()) / (e.mods.isShiftDown() ? 900.0f : 220.0f));
    }
    void mouseUp(const juce::MouseEvent &) override { letGo(); }
    void letGo() { if (held) swtd::gestureEnd(param); held = false; }
    ~Knob() override { letGo(); }
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        if (att) swtd::gestureTouch(this, param), set(param->getDefaultValue());
        else set(1.0f);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (param != nullptr) swtd::gestureTouch(this, param);   /* (one automation move per turn of the wheel, not one per event) */
        set(value + w.deltaY * 0.2f);
    }
};

/* ======================================================================================= Encoder === */
/* a data encoder (A..H): endless, it turns what the page puts on it */
struct Panel::Encoder : juce::Component
{
    Panel &panel;
    int k;
    float d, angle = 0.0f;
    uint32_t seed;
    int lastY = 0;
    juce::Image cache;
    float cacheAngle = -100.0f, cacheScale = 0.0f;
    Encoder(Panel &pn, int kk, float cx, float cy, float dia, uint32_t sd) : panel(pn), k(kk), d(dia), seed(sd)
    {
        const float m = shadowMargin(d);
        setBounds(juce::Rectangle<float>(cx - d * 0.5f - m, cy - d * 0.5f - m, d + 2 * m, d + 2 * m).getSmallestIntegerContainer());
        angle = (float)kk * 0.7f;
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        if (dfui::stale(cache, cacheScale, density) || std::fabs(angle - cacheAngle) > 0.02f) {
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderKnob(d, dfui::KS_ENCODER, seed, sc, angle);
            cacheAngle = angle;
            cacheScale = sc;
        }
        const float m = shadowMargin(d);
        g.addTransform(seat(seed, getLocalBounds().toFloat().getCentre(), false));
        g.drawImage(cache, juce::Rectangle<float>(0, 0, d + 2 * m, d + 2 * m).withCentre(getLocalBounds().toFloat().getCentre()));
    }
    bool hitTest(int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < d * 0.6f; }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            const auto s = panel.slot(k);
            if (s.param >= 0)
                if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
                    if (auto *ctx = ed->getHostContext())
                        if (auto menu = ctx->getContextMenuForParameter(panel.proc.param(s.param))) menu->showNativeMenu(ed->getMouseXYRelative());
            return;
        }
        lastY = e.getScreenY();
        const auto s = panel.slot(k);   /* one gesture from the press to the release, however long the hand rests */
        letGo();
        if (s.param >= 0 && panel.heldStepPtr() == nullptr) swtd::gestureBegin(held = panel.proc.param(s.param));
    }
    juce::AudioProcessorParameter *held = nullptr;
    void letGo() { if (held != nullptr) swtd::gestureEnd(held); held = nullptr; }
    ~Encoder() override { letGo(); }
    void mouseUp(const juce::MouseEvent &) override { letGo(); }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        const float dy = (float)(lastY - e.getScreenY());
        lastY = e.getScreenY();
        if (dy == 0.0f) return;
        panel.turn(k, dy, e.mods.isAltDown() || e.mods.isShiftDown(), e.mods.isCommandDown() || e.mods.isCtrlDown());
        angle += dy * 0.03f;
        repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent &) override { panel.resetSlot(k); }
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w) override
    {
        const float dy = w.deltaY * 60.0f;
        panel.turn(k, dy, e.mods.isAltDown() || e.mods.isShiftDown(), e.mods.isCommandDown() || e.mods.isCtrlDown());
        angle += dy * 0.03f;
        repaint();
    }
};

/* =========================================================================================== Key === */
/* a black rubber key: its legend printed on it (or an icon), lit from inside when it is on */
struct Panel::Key : juce::Component
{
    float w, h;
    uint32_t seed;
    juce::String legend, tip;
    int icon = 0;   /* 0 text, 1 REC, 2 PLAY, 3 STOP, 4 chain, 5 song, 6 heart (tap), 7 gear */
    juce::Colour colour = KEY_LIT;
    bool grey = false;
    std::function<float()> lit;
    std::function<void(const juce::ModifierKeys &)> onDown;
    std::function<void()> onUp;
    juce::Image cache;
    float cacheLit = -1.0f, cacheScale = 0.0f, litNow = 0.0f;
    juce::Colour cacheCol;
    bool down = false;
    Key(float cx, float cy, float bw, float bh, const juce::String &t, uint32_t sd, int ic = 0) : w(bw), h(bh), seed(sd), legend(t), icon(ic)
    {
        const float m = shadowMargin(h) + h * 0.3f;
        setBounds(juce::Rectangle<float>(cx - w * 0.5f - m, cy - h * 0.5f - m, w + 2 * m, h + 2 * m).getSmallestIntegerContainer());
        tip = t;
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        const float l = std::round(litNow * 10.0f) / 10.0f;
        if (grey || !icon)
            colour = glitch::col((int)(seed % 6u));   /* (FUNC's cap, every key's light) */
        if (dfui::stale(cache, cacheScale, density) || l != cacheLit || colour != cacheCol) {
            cacheCol = colour;
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderRectButton(w, h, seed, sc, icon ? juce::Colour(0xff202028) : colour, icon ? 0.0f : l * 0.35f, !grey);
            cacheLit = l;
            cacheScale = sc;
        }
        auto ctr = getLocalBounds().toFloat().getCentre().translated(0.0f, down ? 0.7f : 0.0f);
        g.addTransform(seat(seed, ctr));
        g.drawImage(cache, juce::Rectangle<float>((float)cache.getWidth() / cacheScale, (float)cache.getHeight() / cacheScale).withCentre(ctr));
        const float on = litNow;
        if (icon == 0) {
            auto f = font(grey ? 16.0f : 17.0f, true);
            const float tw = juce::GlyphArrangement::getStringWidth(f, legend);
            if (tw > w - 8.0f) f = f.withHorizontalScale(juce::jmax(0.72f, (w - 8.0f) / tw));
            g.setFont(f);
            const auto box = juce::Rectangle<float>(w, h).withCentre(ctr);
            if (on > 0.05f) {
                /* lit: the letters glow from inside, a soft halo around them, all inside the key */
                g.setColour(colour.withAlpha(0.25f * on));
                for (float o : {-1.2f, 1.2f}) g.drawText(legend, box.translated(o, 0.0f), juce::Justification::centred, false);
                g.setColour(colour.interpolatedWith(juce::Colours::white, 0.5f).withAlpha(0.6f + 0.4f * on));
            } else g.setColour(grey ? juce::Colour(0xff3a1a10) : juce::Colour(0xff9aa3ad).withAlpha(0.9f));
            g.drawText(legend, box, juce::Justification::centred, false);
            return;
        }
        juce::Path p;
        const float s = h * 0.22f;
        juce::Colour c = PRINT_W;
        switch (icon) {
        case 1: p.addEllipse(ctr.x - s, ctr.y - s, 2 * s, 2 * s); c = glitch::col((int)(seed % 6u)); break;
        case 2: p.addTriangle(ctr.x - s * 0.8f, ctr.y - s, ctr.x - s * 0.8f, ctr.y + s, ctr.x + s, ctr.y); c = glitch::col((int)(seed % 6u)); break;
        case 3: p.addRoundedRectangle(ctr.x - s * 0.9f, ctr.y - s * 0.9f, 1.8f * s, 1.8f * s, 2.0f); c = PRINT_W; break;
        case 4: p.addRoundedRectangle(ctr.x - s * 1.2f, ctr.y - s * 0.6f, s * 1.4f, s * 0.9f, 2.0f);
                p.addRoundedRectangle(ctr.x - s * 0.2f, ctr.y - s * 0.3f, s * 1.4f, s * 0.9f, 2.0f); c = PRINT_W; break;
        case 5: for (int i = 0; i < 3; ++i) { p.startNewSubPath(ctr.x - s, ctr.y - s * 0.7f + (float)i * s * 0.7f); p.lineTo(ctr.x + s, ctr.y - s * 0.7f + (float)i * s * 0.7f); }
                c = PRINT_W; break;
        case 6: {   /* the heart: TAP */
            p.startNewSubPath(ctr.x, ctr.y + s);
            p.cubicTo(ctr.x - s * 1.6f, ctr.y - s * 0.1f, ctr.x - s * 0.8f, ctr.y - s * 1.4f, ctr.x, ctr.y - s * 0.45f);
            p.cubicTo(ctr.x + s * 0.8f, ctr.y - s * 1.4f, ctr.x + s * 1.6f, ctr.y - s * 0.1f, ctr.x, ctr.y + s);
            c = MINT;
            break;
        }
        case 8: case 9: case 10: case 11: {   /* the arrows: chevrons, as printed on the hardware */
            const float r = s * 1.05f;
            juce::Point<float> q[3] = {{-r, r * 0.5f}, {0.0f, -r * 0.5f}, {r, r * 0.5f}};
            const float ang = icon == 8 ? 0.0f : icon == 9 ? juce::MathConstants<float>::pi : icon == 10 ? -juce::MathConstants<float>::halfPi : juce::MathConstants<float>::halfPi;
            for (auto &v : q) v = v.transformedBy(juce::AffineTransform::rotation(ang)) + ctr;
            juce::Path l;
            l.startNewSubPath(q[0]); l.lineTo(q[1]); l.lineTo(q[2]);
            juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath(p, l);
            break;
        }
        case 12:   /* KEYBOARD: three white keys */
            for (int i = 0; i < 3; ++i) p.addRoundedRectangle(ctr.x - s * 1.05f + (float)i * s * 0.72f, ctr.y - s * 0.7f, s * 0.6f, s * 1.4f, 1.2f);
            break;
        case 13: {   /* ARP: two beamed notes */
            for (int i = 0; i < 2; ++i) {
                const float x = ctr.x - s * 0.55f + (float)i * s * 1.0f, y = ctr.y + s * 0.6f - (float)i * s * 0.2f;
                p.addEllipse(x - s * 0.38f, y - s * 0.26f, s * 0.6f, s * 0.48f);
                p.addRectangle(x + s * 0.12f, y - s * 1.25f + (float)i * 0.0f, s * 0.12f, s * 1.25f);
            }
            juce::Path bm;
            bm.addQuadrilateral(ctr.x - s * 0.31f, ctr.y - s * 0.65f, ctr.x + s * 0.81f, ctr.y - s * 0.85f, ctr.x + s * 0.81f, ctr.y - s * 0.55f, ctr.x - s * 0.31f, ctr.y - s * 0.35f);
            p.addPath(bm);
            break;
        }
        case 14: case 15:   /* + and - */
            p.addRoundedRectangle(ctr.x - s * 0.75f, ctr.y - 1.4f, s * 1.5f, 2.8f, 1.2f);
            if (icon == 14) p.addRoundedRectangle(ctr.x - 1.4f, ctr.y - s * 0.75f, 2.8f, s * 1.5f, 1.2f);
            c = icon == 14 ? MINT : PRINT_W;
            break;
        case 16:   /* NOTE EDIT: a note on a line */
            p.addEllipse(ctr.x - s * 0.4f, ctr.y + s * 0.25f, s * 0.62f, s * 0.48f);
            p.addRectangle(ctr.x + s * 0.12f, ctr.y - s * 0.9f, s * 0.12f, s * 1.4f);
            p.addRectangle(ctr.x - s * 0.8f, ctr.y + s * 0.47f, s * 1.6f, 1.0f);
            break;
        case 17:   /* PERFORM: a list with a slider */
            for (int i = 0; i < 3; ++i) p.addRoundedRectangle(ctr.x - s * 0.9f, ctr.y - s * 0.65f + (float)i * s * 0.6f, s * (i == 1 ? 1.1f : 1.5f), 1.8f, 0.8f);
            p.addRoundedRectangle(ctr.x + s * 0.55f, ctr.y - s * 0.85f, 2.0f, s * 1.7f, 1.0f);
            break;
        default: p.addEllipse(ctr.x - s * 0.7f, ctr.y - s * 0.7f, 1.4f * s, 1.4f * s);
                 for (int i = 0; i < 8; ++i) {
                     const float a = (float)i * 0.785f;
                     p.startNewSubPath(ctr.x + std::cos(a) * s * 0.75f, ctr.y + std::sin(a) * s * 0.75f);
                     p.lineTo(ctr.x + std::cos(a) * s * 1.1f, ctr.y + std::sin(a) * s * 1.1f);
                 }
                 c = PRINT_W; break;
        }
        glowPath(g, p, c, 0.35f + 0.65f * on, 1.6f);
    }
    bool hitTest(int x, int y) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        return std::fabs((float)x - c.x) < w * 0.6f && std::fabs((float)y - c.y) < h * 0.65f;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        down = true;
        repaint();
        if (onDown) onDown(e.mods);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        down = false;
        repaint();
        if (onUp) onUp();
    }
    void update()
    {
        const float l = lit ? juce::jlimit(0.0f, 1.0f, lit()) : 0.0f;
        if (std::fabs(l - litNow) > 0.05f) { litNow = l; repaint(); }
    }
};

/* =========================================================================================== Pad === */
struct Panel::StepKey : juce::Component
{
    Panel &panel;
    int i;
    uint32_t seed;
    float w = 69.0f, h = 95.0f;   /* 13.5 x 15.5 mm, as on the hardware */
    juce::Image cache;
    float cacheScale = 0.0f, cacheLit = -1.0f;
    juce::Colour cacheCol;
    /* what it shows: 0 off, 1 trig, 2 trigless lock; the playhead; locks; latched */
    int kind = 0;
    bool play = false, locks = false, held = false, dim = false;
    juce::String num;
    juce::uint32 downAt = 0;
    bool longDone = false;
    StepKey(Panel &pn, int ii, uint32_t sd) : panel(pn), i(ii), seed(sd)
    {
        const float m = shadowMargin(h) + 8.0f;
        setBounds(juce::Rectangle<float>(L::trig(ii).x - w * 0.5f - m, L::trig(ii).y - h * 0.5f - m, w + 2 * m, h + 2 * m).getSmallestIntegerContainer());
        num = juce::String(ii + 1);
    }
    /* only the key itself: the bounds carry a shadow margin that overlaps the neighbours (a click on step 1's right
     * edge went to step 2, which lies above it) */
    bool hitTest(int x, int y) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        return std::fabs((float)x - c.x) <= w * 0.5f + 1.0f && std::fabs((float)y - c.y) <= h * 0.5f + 1.0f;
    }
    void paint(juce::Graphics &g) override
    {
        const float density = physScale(g);
        const float l = play ? 1.0f : (kind ? 0.6f : 0.15f);
        const juce::Colour GLOW = glitch::col(i), GLOW_HOT = glitch::hot(i);   /* (each step its own colour) */
        if (dfui::stale(cache, cacheScale, density) || l != cacheLit || GLOW != cacheCol) {
            cacheCol = GLOW;
            const float sc = dfui::madeAt(cache, cacheScale, density);
            cache = renderRectButton(w, h, seed, sc, GLOW, l * 0.3f, true);
            cacheScale = sc;
            cacheLit = l;
        }
        const auto ctr = getLocalBounds().toFloat().getCentre();
        g.addTransform(seat(seed, ctr));
        g.drawImage(cache, juce::Rectangle<float>((float)cache.getWidth() / cacheScale, (float)cache.getHeight() / cacheScale).withCentre(ctr));
        const auto box = juce::Rectangle<float>(w, h).withCentre(ctr);
        /* the number with its bar under it, glowing through the rubber */
        const float on = dim ? 0.18f : (play ? 1.0f : (kind == 1 ? 0.85f : (kind == 2 ? 0.55f : 0.32f)));
        juce::GlyphArrangement ga;
        ga.addLineOfText(font(34.0f, true), num, 0.0f, 0.0f);
        juce::Path p;
        ga.createPath(p);
        const auto pb = p.getBounds();
        p.applyTransform(juce::AffineTransform::translation(ctr.x - pb.getCentreX(), ctr.y - pb.getCentreY() - 3.0f));
        p.addRoundedRectangle(ctr.x - 10.0f, ctr.y + 13.0f, 20.0f, 2.6f, 1.2f);
        const juce::Colour c = play ? GLOW_HOT : GLOW;
        g.setColour(c.withAlpha(0.18f * on));
        g.strokePath(p, juce::PathStrokeType(4.5f));
        g.setColour(c.interpolatedWith(juce::Colours::white, 0.3f * on).withAlpha(0.25f + 0.75f * on));
        g.fillPath(p);
        /* a trig: the frame around the key lit; a trigless lock: dashed */
        if (kind > 0 || held) {
            juce::Path fr;
            fr.addRoundedRectangle(box.reduced(5.0f), 5.0f);
            if (kind == 2 && !held) {
                juce::Path d;
                const float dl[2] = {5.0f, 4.0f};
                juce::PathStrokeType(1.6f).createDashedStroke(d, fr, dl, 2);
                g.setColour(GLOW.withAlpha(0.8f));
                g.fillPath(d);
            } else glowPath(g, fr, held ? juce::Colours::white : GLOW, held ? 1.0f : 0.9f, 1.8f);
        }
        /* the running light: the key the sequencer is on lights up from inside, like the hardware's step LEDs
           (a soft glow that stays inside the key's own component, a hot core, the number white) */
        if (play && !dim) {
            const auto face = box.reduced(4.0f);
            juce::ColourGradient lit(juce::Colours::white.withAlpha(0.85f), ctr.x, ctr.y - 2.0f, GLOW.withAlpha(0.0f), face.getRight(), face.getBottom(), true);
            lit.addColour(0.35, GLOW_HOT.withAlpha(0.75f));
            lit.addColour(0.75, GLOW.withAlpha(0.35f));
            g.setGradientFill(lit);
            g.fillRoundedRectangle(face, 6.0f);
            juce::Path halo;
            halo.addRoundedRectangle(box.expanded(2.0f), 8.0f);
            glowPath(g, halo, GLOW_HOT, 1.0f, 2.2f);
            g.setColour(juce::Colours::white);
            g.fillPath(p);
        }
        if (locks) {   /* the step has parameter locks: a dot in its corner */
            g.setColour(GLOW_HOT);
            g.fillEllipse(box.getRight() - 15.0f, box.getY() + 9.0f, 5.0f, 5.0f);
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        downAt = juce::Time::getMillisecondCounter();
        longDone = false;
        if (e.mods.isPopupMenu()) { panel.stepClick(i, e.mods, true); longDone = true; }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!longDone && juce::Time::getMillisecondCounter() - downAt > 350) { longDone = true; panel.stepClick(i, e.mods, true); }
        /* the held step dragged over the others: its locks painted onto each */
        if (longDone && panel.heldStep >= 0) {
            const auto pt = e.getEventRelativeTo(&panel).position.toInt();
            for (int j = 0; j < 16; ++j)
                if (panel.steps[j] != this && panel.steps[j]->getBounds().reduced(12).contains(pt)) panel.paintLocks(j);
        }
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        panel.stepUp(i);
        if (longDone) return;
        if (juce::Time::getMillisecondCounter() - downAt > 350) panel.stepClick(i, e.mods, true);
        else panel.stepClick(i, e.mods, false);
    }
};

/* ======================================================================================= Display === */
/* the OLED: 128 x 64 pixels, pale blue, behind glass. Its header (the pattern, the tempo), the page's eight values
 * (a locked one inverted), its footer (the track, the machine, what was touched) */
/* the face: black plastic with a very fine matte grain (tiny bumps, each lit by the lamp at the top left), the lamp
   as a broad soft brightening; round it the case: the face's rounded edge catching the light at the top and left,
   falling off at the bottom and right, its side going down into the dark */
constexpr float CASE = 11.0f;   /* the case's edge round the face, in panel units */
juce::Image plasticFace(float sc)
{
    const int PW = juce::jmax(1, (int)std::lround(Panel::W * sc)), PH = juce::jmax(1, (int)std::lround(Panel::H * sc));
    juce::Image img(juce::Image::ARGB, PW, PH, false, juce::SoftwareImageType());   /* (its pixels are written again after drawing: on Windows a native image loses that) */
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    const float base = 22.0f;                 /* the plastic's black (0..255) */
    const float grain = 0.55f;                /* the bumps' size, in panel units */
    const float lx = -0.55f, ly = -0.62f;     /* the lamp's direction in the panel plane (upper left) */
    for (int y = 0; y < PH; ++y) {
        auto *row = bd.getLinePointer(y);
        const float uy = (float)y / sc;
        for (int x = 0; x < PW; ++x) {
            const float ux = (float)x / sc;
            /* the grain: the slope of a fine bump field, lit from the lamp's side */
            const float gx = ux / grain, gy = uy / grain;
            const float hC = vnoiseF(gx, gy, 7u), hX = vnoiseF(gx + 0.35f, gy, 7u), hY = vnoiseF(gx, gy + 0.35f, 7u);
            const float shade = ((hX - hC) * lx + (hY - hC) * ly) * 17.0f;
            const float speck = (hashF(x, y, 3u) - 0.5f) * 2.4f;                       /* the pigment */
            const float mottle = (vnoiseF(ux / 90.0f, uy / 90.0f, 11u) - 0.5f) * 2.0f;  /* the coat thicker, thinner */
            /* the lamp above the top left: a broad soft brightening */
            const float fx = (ux / (float)Panel::W - 0.14f) / 0.6f, fy = (uy / (float)Panel::H + 0.2f) / 0.95f;
            const float lamp = 15.0f * std::exp(-(fx * fx + fy * fy)) + 7.0f * std::exp(-(fx * fx * 4.0f + fy * fy * 2.5f));
            float v = base + shade + speck + mottle + lamp;
            /* the case: the face's rounded edge and its side going down */
            const float dl = ux, dr = (float)Panel::W - ux, dt = uy, db = (float)Panel::H - uy;
            const float de = juce::jmin(juce::jmin(dl, dr), juce::jmin(dt, db));
            if (de < CASE) {
                const float t = de / CASE;   /* 0 the outer edge .. 1 the face */
                if (t < 0.45f) v = 6.0f + 10.0f * (t / 0.45f);                        /* the side, going down */
                else {                                                                 /* the rounded edge */
                    const float k = (t - 0.45f) / 0.55f, bend = std::sin(k * 3.14159f);
                    const bool lit = (de == dl || de == dt);
                    v = v * (0.75f + 0.25f * k) + bend * (lit ? 34.0f : -10.0f) * (de == dt ? 1.0f : 0.8f);
                }
            }
            const auto c = (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v));
            const auto cb = (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v * 1.06f + 0.6f));
            reinterpret_cast<juce::PixelARGB *>(row + x * bd.pixelStride)->setARGB(255, c, c, cb);
        }
    }
    return img;
}

/* the screen's glass, one sheet over the whole window (the frame's print and the display behind it): the lamp's soft
   wide reflection from the top left, a little brighter at the top, the bezel's shadow at the bottom, a smear, dust on
   it. In panel units, so the display's part and the frame's part are one surface. */
void glassSheen(juce::Graphics &g, juce::Rectangle<float> w, juce::Rectangle<float> area)
{
    g.saveState();
    g.reduceClipRegion(area.getSmallestIntegerContainer());
    juce::Path wp;
    wp.addRoundedRectangle(w, 10.0f);
    g.reduceClipRegion(wp);
    const juce::Colour wh = juce::Colours::white;
    g.setGradientFill(juce::ColourGradient(wh.withAlpha(0.08f), 0.0f, w.getY(), wh.withAlpha(0.0f), 0.0f, w.getY() + w.getHeight() * 0.5f, false));
    g.fillRect(w);
    {   /* the lamp: a long soft oval lying across the top left */
        const juce::Point<float> c(w.getX() + w.getWidth() * 0.30f, w.getY() + w.getHeight() * 0.20f);
        g.saveState();
        g.addTransform(juce::AffineTransform::scale(1.0f, 0.42f, c.x, c.y).rotated(-0.42f, c.x, c.y));
        juce::ColourGradient lg(wh.withAlpha(0.2f), c.x, c.y, wh.withAlpha(0.0f), c.x + w.getWidth() * 0.62f, c.y, true);
        lg.addColour(0.35, wh.withAlpha(0.1f));
        g.setGradientFill(lg);
        g.fillEllipse(c.x - w.getWidth() * 0.62f, c.y - w.getWidth() * 0.62f, w.getWidth() * 1.24f, w.getWidth() * 1.24f);
        g.restoreState();
    }
    {   /* a faint second reflection (the room's window) at the right */
        const juce::Point<float> c(w.getRight() - w.getWidth() * 0.14f, w.getY() + w.getHeight() * 0.62f);
        juce::ColourGradient rg(wh.withAlpha(0.03f), c.x, c.y, wh.withAlpha(0.0f), c.x + w.getWidth() * 0.22f, c.y, true);
        g.setGradientFill(rg);
        g.fillEllipse(c.x - w.getWidth() * 0.22f, c.y - w.getWidth() * 0.22f, w.getWidth() * 0.44f, w.getWidth() * 0.44f);
    }
    /* the bezel's shadow on the glass: bottom and right a little */
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x00000000), 0.0f, w.getBottom() - 16.0f, juce::Colour(0x70000000), 0.0f, w.getBottom(), false));
    g.fillRect(w.withTop(w.getBottom() - 16.0f));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0x00000000), w.getRight() - 10.0f, 0.0f, juce::Colour(0x48000000), w.getRight(), 0.0f, false));
    g.fillRect(w.withLeft(w.getRight() - 10.0f));
    /* a smear where a thumb wiped it */
    juce::Random sr(0x5A1E);
    for (int i = 0; i < 9; ++i) {
        const float x = w.getX() + w.getWidth() * (0.58f + 0.2f * sr.nextFloat()), y = w.getY() + w.getHeight() * (0.55f + 0.3f * sr.nextFloat());
        const float rr = 7.0f + 10.0f * sr.nextFloat();
        g.setGradientFill(juce::ColourGradient(wh.withAlpha(0.018f), x, y, wh.withAlpha(0.0f), x + rr, y, true));
        g.fillEllipse(x - rr, y - rr * 0.6f, rr * 2.0f, rr * 1.2f);
    }
    /* two hairline scratches */
    g.setColour(wh.withAlpha(0.06f));
    g.drawLine(w.getX() + 60.0f, w.getY() + 190.0f, w.getX() + 112.0f, w.getY() + 176.0f, 0.35f);
    g.drawLine(w.getX() + 236.0f, w.getY() + 58.0f, w.getX() + 262.0f, w.getY() + 71.0f, 0.3f);
    /* dust on the glass: more toward the edges and the bottom */
    juce::Random dr(0xD0D0);
    for (int i = 0; i < 140; ++i) {
        const float fx = dr.nextFloat(), fy = dr.nextFloat();
        const float edge = juce::jmin(juce::jmin(fx, 1.0f - fx), juce::jmin(fy, 1.0f - fy));
        if (dr.nextFloat() < edge * 3.0f + (1.0f - fy) * 0.4f) continue;
        const float sz = 0.35f + dr.nextFloat() * (dr.nextFloat() < 0.12f ? 1.3f : 0.55f);
        const float x = w.getX() + fx * w.getWidth(), y = w.getY() + fy * w.getHeight();
        g.setColour(juce::Colour::fromFloatRGBA(0.85f, 0.86f, 0.88f, 0.12f + 0.3f * dr.nextFloat()));
        g.fillEllipse(x, y, sz, sz * (0.7f + 0.3f * dr.nextFloat()));
    }
    g.restoreState();
}

struct Panel::Display : juce::Component
{
    Panel &panel;
    juce::Image glass, lit;
    float glassScale = 0.0f;
    uint64_t litHash = 0;
    /* the screen at twice its drawing grid: the pictures are drawn on the 128 x 64 grid (each dot 2 x 2), the
       letters on the fine one, as the Digitone II draws them - bold labels, a thin title */
    static constexpr int PW = 256, PH = 128;
    uint8_t px[PH][PW] = {};
    explicit Display(Panel &pn) : panel(pn) { setBounds(L::OLED.getSmallestIntegerContainer()); }
    void clear() { std::memset(px, 0, sizeof px); }
    void hdot(int x, int y, uint8_t v = 255) { if (x >= 0 && x < PW && y >= 0 && y < PH) px[y][x] = v; }
    void dot(int x, int y, uint8_t v = 255) { hdot(2 * x, 2 * y, v); hdot(2 * x + 1, 2 * y, v); hdot(2 * x, 2 * y + 1, v); hdot(2 * x + 1, 2 * y + 1, v); }
    void fill(int x0, int y0, int w, int h, uint8_t v = 255) { for (int y = y0; y < y0 + h; ++y) for (int x = x0; x < x0 + w; ++x) dot(x, y, v); }
    /* a filled bar with its four corners rounded off (the header's boxes) */
    void bar(int x0, int y0, int w, int h)
    {
        fill(x0, y0, w, h);
        const int X0 = 2 * x0, Y0 = 2 * y0, X1 = 2 * (x0 + w) - 1, Y1 = 2 * (y0 + h) - 1;
        for (auto [x, y] : {std::pair{X0, Y0}, {X1, Y0}, {X0, Y1}, {X1, Y1}}) hdot(x, y, 0);
    }
    /* letters: the screen's own 5-row font (labels and values: each dot 2 x 2 fine dots; SMALL: 1 x 1, for two
       lines in a box) or the thin title font (5 x 7, one fine dot wide, two high) */
    enum Style { BOLD, THIN, SMALL };
    static int glyphH(Style st) { return st == BOLD ? 10 : st == SMALL ? 5 : 14; }
    int textW(const juce::String &s, Style st) const
    {
        if (st == THIN) return (s.length() * 6 - 1) * 2;
        const int k = st == BOLD ? 2 : 1;
        int w = 0;
        for (int i = 0; i < s.length(); ++i) {
            const auto *g = trui::glyph45((char)juce::CharacterFunctions::toUpperCase(s[i]));
            w += ((g != nullptr ? g->w : 3) + 1) * k;
        }
        return juce::jmax(0, w - k);
    }
    int strS(const juce::String &s0, int X, int Y, Style st, bool inv, int maxChars)
    {
        const juce::String s = (st == THIN ? s0 : s0.toUpperCase()).substring(0, maxChars);
        const uint8_t v = inv ? 0 : 255;
        if (st != SMALL)
            X &= ~1, Y &= ~1;   /* (on whole display pixels, so each dot is one square) */
        if (st == THIN) {
            for (int i = 0; i < s.length(); ++i) {
                int ch = (int)s[i];
                const bool low = ch >= 'a' && ch <= 'z';
                if (!low && (ch < 32 || ch > 95)) ch = '?';
                const uint8_t *gl = low ? trui::DOTFONT_LOWER[ch - 'a'] : trui::DOTFONT[ch - 32];
                for (int r = 0; r < 7; ++r)
                    for (int c = 0; c < 5; ++c)
                        if ((gl[r] >> (4 - c)) & 1)
                            for (int dy = 0; dy < 2; ++dy) for (int dx = 0; dx < 2; ++dx) hdot(X + (i * 6 + c) * 2 + dx, Y + 2 * r + dy, v);
            }
            return textW(s, st);
        }
        const int k = st == BOLD ? 2 : 1;
        int x = X;
        for (int i = 0; i < s.length(); ++i) {
            const auto *g = trui::glyph45((char)s[i]);
            if (g == nullptr) { x += 4 * k; continue; }
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < g->w; ++c)
                    if ((g->rows[r] >> (g->w - 1 - c)) & 1)
                        for (int dy = 0; dy < k; ++dy) for (int dx = 0; dx < k; ++dx) hdot(x + c * k + dx, Y + r * k + dy, v);
            x += (g->w + 1) * k;
        }
        return textW(s, st);
    }
    /* (the coarse-grid callers: bold labels, the title thin) */
    int str(const juce::String &s0, int x, int y, bool inv = false, int maxChars = 21, bool mixed = false)
    {
        const int w = strS(s0, 2 * x, 2 * y, mixed ? THIN : BOLD, inv, maxChars);
        return x + (w + 1) / 2;
    }
    void knobIcon(int cx, int cy, float v)
    {
        for (int a = 0; a < 28; ++a) {
            const float t = -2.4f + 4.8f * (float)a / 27.0f;
            dot(cx + (int)std::lround(std::sin(t) * 4.5f), cy - (int)std::lround(std::cos(t) * 4.5f));
        }
        const float t = -2.4f + 4.8f * juce::jlimit(0.0f, 1.0f, v);
        for (int r = 0; r <= 4; ++r) dot(cx + (int)std::lround(std::sin(t) * (float)r), cy - (int)std::lround(std::cos(t) * (float)r));
    }
    /* ---- the Digitone II's screen: a header bar (pattern, page title), a column on the left (the page key and the
       track's level), eight cells in two rows: each control as its picture, the value while it is turned ---- */
    void box(int x, int y, int w, int h) { fill(x, y, w, 1); fill(x, y + h - 1, w, 1); fill(x, y, 1, h); fill(x + w - 1, y, 1, h); }
    void dotBox(int x, int y, int w, int h) { for (int i = x; i < x + w; i += 2) { dot(i, y); dot(i, y + h - 1); } for (int j = y; j < y + h; j += 2) { dot(x, j); dot(x + w - 1, j); } }
    /* centred on cx (on the fine grid, so an odd width sits exactly in the middle) */
    void strC(const juce::String &s, int cx, int y, bool inv = false, int maxChars = 5, Style st = BOLD)
    {
        const auto t = s.toUpperCase().substring(0, maxChars);
        strS(t, 2 * cx + 1 - textW(t, st) / 2, 2 * y, st, inv, maxChars);
    }
    void strCy(const juce::String &s, int cx, int Y, Style st, int maxChars = 6, bool inv = false)   /* (fine y) */
    {
        const auto t = s.toUpperCase().substring(0, maxChars);
        strS(t, 2 * cx + 1 - textW(t, st) / 2, Y, st, inv, maxChars);
    }
    void knob(int cx, int cy, float v, bool bi)
    {
        for (int a = 0; a < 36; ++a) {
            const float t = (float)a / 36.0f * 6.2832f;
            dot(cx + (int)std::lround(std::sin(t) * 6.0f), cy - (int)std::lround(std::cos(t) * 6.0f));
        }
        const float t = -2.36f + 4.72f * juce::jlimit(0.0f, 1.0f, v);
        for (int r = 0; r <= 5; ++r) dot(cx + (int)std::lround(std::sin(t) * (float)r), cy - (int)std::lround(std::cos(t) * (float)r));
        if (bi) { fill(cx - 10, cy + 6, 3, 1); fill(cx + 8, cy + 6, 3, 1); fill(cx + 9, cy + 5, 1, 3); }
    }
    void slider(int cx, int y0, int h, float v)
    {
        box(cx - 3, y0, 7, h);
        const int f = (int)std::lround(juce::jlimit(0.0f, 1.0f, v) * (float)(h - 4));
        fill(cx - 1, y0 + h - 2 - f, 3, f);
        for (int j = y0 + 1; j < y0 + h; j += 3) { dot(cx - 5, j); dot(cx + 5, j); }
    }
    void toggle(int cx, int cy, bool on)
    {
        box(cx - 8, cy - 3, 17, 7);
        const int x = on ? cx + 3 : cx - 5;
        fill(x, cy - 1, 3, 3);
        if (on) fill(cx - 6, cy - 1, 8, 3, 70);
    }
    /* the header: what the trig keys do now (a mode, a held step), else the page's title */
    juce::String headline() const
    {
        auto &e = panel.proc.engine();
        switch (panel.mode) {
        case Panel::M_TRK: return "Pick a track";
        case Panel::M_MUTE: return "Mute tracks";
        case Panel::M_KEYB: return "Keyboard Oct " + juce::String(panel.octave > 0 ? "+" : "") + juce::String(panel.octave);
        case Panel::M_PTN: return e.chainLen.load() > 1 ? "Chain of " + juce::String(e.chainLen.load()) : juce::String("Pick a pattern");
        case Panel::M_SONG: return "Song " + juce::String(e.songLen.load()) + " Rows " + (e.songMode.load() ? "On" : "Off");
        default: break;
        }
        if (panel.heldStep >= 0 && (juce::Time::getMillisecondCounter() / 1200) % 2)   /* (in turn with the page's title) */
            return "Step " + juce::String(panel.stepPage * 16 + panel.heldStep + 1) + " Locks";
        return title();
    }
    juce::String title() const
    {
        auto &e = panel.proc.engine();
        const int m = e.machineOf(panel.sel());
        const juce::String mn = juce::String(MACH_NAME[m]);
        juce::String mnice = m == M_FMTONE ? "FM Tone" : m == M_FMDRUM ? "FM Drum" : m == M_WAVETONE ? "WaveTone" : m == M_SWARMER ? "Swarmer"
                                                                                                  : mn.substring(0, 1) + mn.substring(1).toLowerCase();
        const int pages = panel.synPages();
        const int pg = (int)panel.page - (int)Panel::P_SYN1 + 1;
        if (pages > 1 && pg >= 1 && pg <= 4) mnice << " (" << juce::String(juce::jmin(pg, pages)) << "/" << juce::String(pages) << ")";
        if (riftMachine(m) && pg >= 1 && pg <= 4 && (juce::Time::getMillisecondCounter() / 2500) % 2) return "by de_patterning";   /* (its maker, in turn with the name) */
        switch (panel.page) {
        case Panel::P_TRIG: return panel.heldStep >= 0 ? "Trig " + juce::String(panel.stepPage * 16 + panel.heldStep + 1) : juce::String("Trig Parameters");
        case Panel::P_SYN1: return mnice;
        case Panel::P_SYN2: return mnice;
        case Panel::P_SYN3: return mnice;
        case Panel::P_SYN4: return mnice;
        case Panel::P_FLTR1: return "Filter (1/2)";
        case Panel::P_FLTR2: return "Filter (2/2)";
        case Panel::P_AMP: return "Amplitude";
        case Panel::P_FX: return "FX";
        case Panel::P_MOD1: return "MOD (1/3)";
        case Panel::P_MOD2: return "MOD (2/3)";
        case Panel::P_MOD3: return "MOD (3/3)";
        case Panel::P_DLY: return "Delay (1/3)";
        case Panel::P_REV: return "Reverb (2/3)";
        case Panel::P_CHR: return "Chorus (3/3)";
        case Panel::P_CMP: return "Compressor";
        case Panel::P_ARP: return "Arpeggiator";
        case Panel::P_AOF1: return "Arp Ofs 1-8";
        case Panel::P_AOF2: return "Arp Ofs 9-16";
        default: return panel.pageName();
        }
    }
    /* an envelope over a row's four cells: attack, decay to the sustain (or the end), release */
    void envelope(int x0, int y0, int w, int h, float atk, float dec, float sus, float rel)
    {
        const int xa = x0 + (int)std::lround(atk * (float)w * 0.25f), xd = xa + (int)std::lround(dec * (float)w * 0.3f);
        const int xr = x0 + w - (int)std::lround(rel * (float)w * 0.25f) - 2;
        const int top = y0, bot = y0 + h - 1, ys = bot - (int)std::lround(juce::jlimit(0.0f, 1.0f, sus) * (float)(h - 1));
        auto line = [&](int x1, int y1, int x2, int y2) {
            const int n = juce::jmax(std::abs(x2 - x1), std::abs(y2 - y1), 1);
            for (int i = 0; i <= n; ++i) dot(x1 + (x2 - x1) * i / n, y1 + (y2 - y1) * i / n);
        };
        line(x0, bot, xa, top); line(xa, top, xd, ys); line(xd, ys, juce::jmax(xd, xr), ys); line(juce::jmax(xd, xr), ys, x0 + w - 1, bot);
        for (int x : {xa, xd, juce::jmax(xd, xr)}) { fill(x - 1, (x == xa ? top : ys) - 1, 3, 3); fill(x, (x == xa ? top : ys), 1, 1, 0); }
    }
    void line(int x1, int y1, int x2, int y2)
    {
        const int n = juce::jmax(std::abs(x2 - x1), std::abs(y2 - y1), 1);
        for (int i = 0; i <= n; ++i) dot(x1 + (x2 - x1) * i / n, y1 + (y2 - y1) * i / n);
    }
    void sine(int cx, int cy, float amp)
    {
        int px0 = -99, py0 = 0;
        for (int x = -9; x <= 9; ++x) {
            const int y = cy - (int)std::lround(std::sin((float)(x + 9) / 18.0f * 6.2832f) * amp);
            if (px0 > -99) line(cx + px0, py0, cx + x, y);
            px0 = x, py0 = y;
        }
    }
    /* the Digitone II's pictures for its controls (by name): TUNE's box, the waves, FDBK's diamond, FOLD's arch ... */
    bool picture(const juce::String &nm, int cx, int cy, float v, int k, int row)
    {
        if (nm == "TUNE" || nm == "TUN1" || nm == "TUN2") {   /* a box with a dotted centre line, the value's mark on it */
            box(cx - 11, cy - 6, 23, 13);
            for (int x = cx - 9; x <= cx + 9; x += 2) dot(x, cy + 1);
            fill(cx, cy - 6, 1, 2); fill(cx, cy + 5, 1, 2);
            const int mx = cx - 8 + (int)std::lround(v * 16.0f);
            fill(mx - 1, cy - 2, 3, 5);
            return true;
        }
        if (nm == "WAV1" || nm == "WAV2" || nm == "OP.C" || nm == "OPAB" || nm == "HARM") { sine(cx, cy, 4.5f); return true; }
        if (nm == "FDBK") { line(cx, cy - 6, cx + 6, cy); line(cx + 6, cy, cx, cy + 6); line(cx, cy + 6, cx - 6, cy); line(cx - 6, cy, cx, cy - 6); return true; }
        if (nm == "FOLD") {
            for (int a = 0; a <= 20; ++a) { const float t = 3.1416f * (float)a / 20.0f; dot(cx - (int)std::lround(std::cos(t) * 8.0f), cy + 4 - (int)std::lround(std::sin(t) * 8.0f)); }
            return true;
        }
        if (nm == "STIM") { fill(cx - 6, cy - 7, 1, 13); fill(cx - 6, cy + 5, 13, 1); return true; }
        if (nm == "SDEP" || nm == "DRIF") { for (int y = cy - 7; y < cy + 4; y += 2) dot(cx, y); for (int x = cx - 6; x <= cx + 6; x += 2) dot(x, cy + 5); fill(cx - 6, cy + 6, 13, 1); return true; }
        if (nm == "DTUN") { for (int i = 0; i < 3; ++i) line(cx - 9, cy - 4 + i * 4, cx + 9, cy - 2 + i * 4); return true; }
        if (nm == "PD1" || nm == "PD2") {
            const int sx = cx - 8 + (int)std::lround(v * 16.0f);
            line(cx - 9, cy, sx, cy); fill(sx, cy - 4, 1, 5); line(sx, cy - 4, cx + 9, cy - 4); fill(cx + 9, cy - 4, 1, 5);
            for (int y = cy - 7; y <= cy + 6; y += 2) dot(cx, y);
            return true;
        }
        if (nm == "OFS1" || nm == "OFS2") {
            fill(cx - 9, cy - 4, 19, 1); fill(cx - 9, cy + 4, 19, 1);
            const int mx = cx - 8 + (int)std::lround(v * 16.0f);
            fill(mx, cy - 6, 1, 13); fill(cx - 9, cy, 19, 1);
            return true;
        }
        if (nm == "ALGO") {   /* the operators: two over one */
            box(cx - 8, cy - 7, 6, 6); box(cx + 2, cy - 7, 6, 6); box(cx - 3, cy + 1, 6, 6);
            line(cx - 5, cy - 1, cx - 1, cy + 1); line(cx + 5, cy - 1, cx + 1, cy + 1);
            strC(juce::String(listIndex(v, panel.proc.engine().machineOf(panel.sel()) == M_FMDRUM ? 4 : 8) + 1), cx + 9, cy + 1, false, 1);
            return true;
        }
        if (nm == "MIX" && panel.page >= Panel::P_SYN1 && panel.page <= Panel::P_SYN4) {   /* X ... Y with the mark between */
            str("X", cx - 10, cy - 7); str("Y", cx + 6, cy - 7);
            box(cx - 10, cy + 2, 21, 5);
            fill(cx - 9 + (int)std::lround(v * 17.0f), cy + 1, 2, 7);
            return true;
        }
        if (nm == "SWRM" || nm == "MAIN" || nm == "ANIM") {   /* a slope, steeper with the value */
            const int h = 2 + (int)std::lround(v * 10.0f);
            line(cx - 8, cy - h / 2, cx + 7, cy + h / 2); fill(cx - 8, cy - h / 2 - 2, 1, 4); fill(cx + 7, cy + h / 2 - 2, 1, 4);
            return true;
        }
        if (nm == "DET") {   /* the swarm's voices spread around the centre */
            const float spread = 1.0f + v * 3.0f;
            for (int i = -3; i <= 3; ++i) { const int x = cx + (int)std::lround((float)i * spread); fill(x, cy - 5 + std::abs(i), 1, 10 - std::abs(i)); }
            fill(cx - 10, cy + 5, 21, 1);
            return true;
        }
        if (nm.startsWith("N.MO") || nm == "NMOD") { for (int x = cx - 9; x <= cx + 9; x += 2) dot(x, cy); fill(cx - 1 + (int)std::lround((v - 0.5f) * 14.0f), cy - 1, 3, 3); return true; }
        if (nm.startsWith("M.OC")) { fill(cx - 4, cy - 6, 1, 13); for (int i = 0; i < 3; ++i) { fill(cx - 6, cy - 6 + i * 6, 5, 1); str(juce::String(-i), cx + 1, cy - 7 + i * 5); } return true; }
        if ((nm == "BASE" || nm == "FREQ") && k % 4 < 3 && juce::StringArray({"WDTH", "RESO"}).contains(panel.slot(k + 1).name.toUpperCase())) {   /* BASE and WDTH, FREQ and RESO: one wide picture */
            const auto s2 = panel.slot(k + 1);
            const float w = s2.param >= 0 ? panel.proc.param(s2.param)->get() : 1.0f;
            box(cx - 12, cy - 7, 50, 15);
            if (nm == "FREQ") {   /* the cutoff as the open part, the resonance as a line under it */
                fill(cx - 10, cy - 3, juce::jmax(1, (int)std::lround(v * 46.0f)), 1);
                fill(cx - 12, cy, 50, 1);
                if (w > 0.01f) fill(cx - 10, cy + 3, juce::jmax(1, (int)std::lround(w * 46.0f)), 1);
                return true;
            }
            fill(cx - 10 + (int)std::lround(v * 20.0f), cy - 3, juce::jmax(1, (int)std::lround(w * 44.0f) - (int)std::lround(v * 20.0f)), 1);
            fill(cx - 12, cy, 50, 1);
            juce::ignoreUnused(row);
            return true;
        }
        return false;
    }
    /* a value in its box: one line bold, or two parts (B's two ratios) as two small lines */
    void valueBox(const juce::String &v0, int cx, int cy)
    {
        box(cx - 12, cy - 6, 25, 13);
        const juce::String v = v0.trim();
        const int sep = v.indexOfAnyOf(":/");
        if (sep > 0 && v.length() > 5) {
            strCy(v.substring(0, sep).trim(), cx, 2 * cy - 8, SMALL);
            strCy(v.substring(sep + 1).trim(), cx, 2 * cy + 2, SMALL);
        } else if (v.length() > 5) {
            strCy(v, cx, 2 * cy - 3, SMALL, 7);
        } else {
            strC(v, cx, cy - 2, false, 5);
        }
    }
    void compose()
    {
        clear();
        auto &p = panel.proc;
        auto &e = p.engine();
        const int t = panel.sel();
        /* the header: "A01" in its own box, then the page's title, both inverted */
        const int pat = e.patIndex.load();
        const bool pBlink = p.perform.load() && (juce::Time::getMillisecondCounter() / 400) % 2 == 0;   /* PERFORM KIT: a flashing P */
        const juce::String pn = juce::String::charToString((juce::juce_wchar)('A' + pat / 16)) + juce::String(pat % 16 + 1).paddedLeft('0', 2);
        bar(0, 0, 20, 9);
        strCy(pBlink ? pn.substring(0, 2) + "P" : pn, 10, 4, BOLD, 3, true);
        bar(22, 0, 106, 9);
        str(headline(), 24, 1, true, 17, true);
        if (juce::Time::getMillisecondCounter() < panel.msgUntil) {
            strC(panel.msgA, 64, 22, false, 21);
            strC(panel.msgB, 64, 36, false, 21);
            return;
        }
        /* the left column: the page key over the track number, the track's level under it */
        box(0, 11, 19, 25);
        static const char *const KEY[] = {"TRG", "SYN", "SYN", "SYN", "SYN", "FLT", "FLT", "AMP", "FX", "MOD", "MOD", "MOD", "DEL", "REV", "CHO", "CMP", "ARP", "ARP", "ARP"};
        strC(KEY[(int)panel.page], 10, 13, false, 3);
        strC(juce::String(t + 1), 10, 24, false, 2);
        const int volIdx = pidx(t, TP_V0 + VP_VOL);
        slider(9, 38, 14, p.param(volIdx)->get());
        strC("LEV", 10, 56, false, 3);
        /* the eight cells */
        const bool fmEnv = panel.page == Panel::P_SYN2 && e.machineOf(t) == M_FMTONE;
        const bool envTop = panel.page == Panel::P_AMP || panel.page == Panel::P_FLTR1;
        for (int k = 0; k < 8; ++k) {
            const auto s = panel.slot(k);
            const int row = k / 4, cx = 35 + (k % 4) * 26, iy = row == 0 ? 19 : 43, ly = row == 0 ? 28 : 52;
            if (s.step > 0) {   /* the held step's own settings */
                const bool own = panel.slotLocked(k);
                if (own) fill(cx - 12, ly - 1, 25, 7);
                valueBox(panel.slotValue(k), cx, iy);
                strC(s.name, cx, ly, own, 5);
                continue;
            }
            if (s.name.isEmpty() || s.param < 0) {
                dotBox(cx - 9, iy - 7, 19, 15);
                continue;
            }
            const auto &d = params()[(size_t)s.param];
            const float frac = p.param(s.param)->get();
            const bool lk = panel.slotLocked(k);
            const bool showVal = panel.turnSlot == k && juce::Time::getMillisecondCounter() < panel.turnUntil;
            juce::String nm = s.name.toUpperCase();
            if (nm.length() > 2 && (nm.endsWith(" A") || nm.endsWith(" B"))) nm = nm.dropLastCharacters(2);
            if ((envTop && row == 0) || fmEnv) {   /* (the row's picture is the envelope; the cells keep their names) */
                strC(nm, cx, ly, lk, 5);
                continue;
            }
            if ((nm == "WDTH" || nm == "RESO") && k % 4 > 0 && juce::StringArray({"BASE", "FREQ"}).contains(panel.slot(k - 1).name.toUpperCase()) && !showVal && !lk) {   /* (drawn with BASE) */
                strC(nm, cx, ly, lk, 5);
                continue;
            }
            if (showVal || lk) {
                valueBox(panel.slotValue(k), cx, iy);
            } else if (d.kind == K_ONOFF) {
                toggle(cx, iy, frac > 0.5f);
            } else if (d.kind == K_CHOICE || d.kind == K_NOTE || d.kind == K_LEN || d.kind == K_BPM || d.kind == K_LDST || d.kind == K_ARPOFS
                       || d.steps > 1 || (d.kind == K_SYN && juce::StringArray({"C", "A", "B", "RATA", "RATB", "TBL1", "TBL2", "TYPE", "MOD", "PHRT"}).contains(nm.substring(0, 4)))) {
                valueBox(panel.slotValue(k), cx, iy);
            } else if (nm == "VOL" || nm.startsWith("LEV") || nm == "LVL" || nm == "NLEV" || nm == "N.LE" || nm == "TLEV" || nm == "T.LE") {
                slider(cx, iy - 7, 15, frac);
            } else if (picture(nm, cx, iy, frac, k, row)) {
            } else {
                knob(cx, iy, frac, d.kind == K_BI || d.kind == K_PAN);
            }
            strC(nm, cx, ly, lk, 5);
        }
        auto val = [&](int k) { const auto s = panel.slot(k); return s.param >= 0 ? p.param(s.param)->get() : 0.0f; };
        if (envTop) {   /* ATK DEC SUS REL over the top row (AHD: ATK HOLD DEC REL - no sustain) */
            const bool ahd = panel.page == Panel::P_AMP && p.param(pidx(t, TP_V0 + VP_A_MODE))->get() <= 0.5f;
            if (ahd) envelope(23, 12, 104, 14, val(0), val(2), 0.0f, val(3));
            else envelope(23, 12, 104, 14, val(0), val(1), val(2), val(3));
        }
        if (fmEnv) {   /* FM TONE 2/4: A and B, each ATK DEC END over three cells, LEV as a slider */
            envelope(23, 12, 74, 14, val(0), val(1), val(2), 0.0f);
            envelope(23, 36, 74, 14, val(4), val(5), val(6), 0.0f);
            slider(113, 12, 15, val(3));
            slider(113, 36, 15, val(7));
        }
    }
    void paint(juce::Graphics &g) override
    {
        compose();
        auto b = getLocalBounds().toFloat();
        const float density = physScale(g);
        /* (the pixels drawn into a picture only when they change: the display costs nothing while it rests) */
        uint64_t h = 1469598103934665603ull ^ (uint64_t)(density * 100.0f);
        for (int y = 0; y < PH; ++y) for (int x = 0; x < PW; ++x) h = (h ^ px[y][x]) * 1099511628211ull;
        if (h != litHash || lit.isNull()) {
            litHash = h;
            const int W = juce::jmax(1, (int)std::ceil(b.getWidth() * density)), Hh = juce::jmax(1, (int)std::ceil(b.getHeight() * density));
            lit = juce::Image(juce::Image::RGB, W, Hh, true);
            juce::Graphics ig(lit);
            ig.fillAll(juce::Colour(0xff05070b));
            const float cw = (float)W / (float)PW, ch = (float)Hh / (float)PH;
            /* the pixels: a whole display pixel (2 x 2 fine, all lit) one square with a thin gap round it, so letters
               read as single dots as on the DN2; the fine ones (two-line values) plain; edges snapped to whole
               device pixels so no seams run through a dot */
            auto X = [&](int x) { return (int)std::lround((float)x * cw); };
            auto Y = [&](int y) { return (int)std::lround((float)y * ch); };
            /* (the gap ~14 % of a display pixel; under one device pixel it is a 1-pixel line, only partly dark) */
            const float gapF = cw * 2.0f * 0.14f;
            const int gap = juce::jmax(1, (int)std::floor(gapF));
            const float gapA = juce::jmin(1.0f, gapF);
            const juce::Colour bg(0xff05070b);
            for (int y = 0; y < PH; y += 2)
                for (int x = 0; x < PW; x += 2) {
                    const uint8_t a = px[y][x];
                    if (a && px[y][x + 1] == a && px[y + 1][x] == a && px[y + 1][x + 1] == a) {
                        ig.setColour(OLED.withAlpha((float)a / 255.0f));
                        const int x0 = X(x), y0 = Y(y), w = X(x + 2) - x0, h = Y(y + 2) - y0;
                        ig.fillRect(x0, y0, w, h);
                        ig.setColour(bg.withAlpha(gapA));
                        ig.fillRect(x0 + w - gap, y0, gap, h);
                        ig.fillRect(x0, y0 + h - gap, w - gap, gap);
                        continue;
                    }
                    for (int dy = 0; dy < 2; ++dy)
                        for (int dx = 0; dx < 2; ++dx)
                            if (const uint8_t v = px[y + dy][x + dx]) {
                                ig.setColour(OLED.withAlpha((float)v / 255.0f));
                                ig.fillRect(X(x + dx), Y(y + dy), juce::jmax(1, X(x + dx + 1) - X(x + dx)), juce::jmax(1, Y(y + dy + 1) - Y(y + dy)));
                            }
                }
        }
        g.drawImage(lit, b);
        /* the glass over it: the same sheet as over the frame (drawn once into a picture) */
        if (dfui::stale(glass, glassScale, density)) {
            const float sc = dfui::madeAt(glass, glassScale, density);
            glass = juce::Image(juce::Image::ARGB, juce::jmax(1, (int)std::ceil(b.getWidth() * sc)), juce::jmax(1, (int)std::ceil(b.getHeight() * sc)), true);
            juce::Graphics gg(glass);
            gg.addTransform(juce::AffineTransform::translation(-(float)getX(), -(float)getY()).scaled(sc));
            glassSheen(gg, L::SCREEN, getBounds().toFloat());
            glassScale = sc;
        }
        g.drawImage(glass, b);
    }
};


/* ==================================================================================== the panel === */
Panel::Panel(DgProcessor &p) : proc(p)
{
    build();
    setWantsKeyboardFocus(true);
    startTimerHz(30);
}
Panel::~Panel() { stopTimer(); }

void Panel::build()
{
    uint32_t sd = 101;
    knobs.push_back(add<Knob>(*this, gidx(G_VOLUME), L::VOLUME.x, L::VOLUME.y, 92.0f, sd++));
    knobs.push_back(add<Knob>(*this, pidx(0, TP_V0 + VP_VOL), L::LEVEL.x, L::LEVEL.y, 92.0f, sd++));   /* LEVEL/DATA: the selected track's level */
    for (int k = 0; k < 8; ++k)
        encoders.push_back(add<Encoder>(*this, k, L::ENC_X[k % 4], L::ENC_Y[k / 4], 86.0f, sd++));
    display = add<Display>(*this);
    auto key = [&](juce::Point<float> c, float w, float h, const juce::String &t, int icon = 0) {
        auto *k = add<Key>(c.x, c.y, w, h, t, sd++, icon);
        keys.push_back(k);
        return k;
    };
    const float KW = 67.0f, KH = 58.0f;   /* the Digitone II's small keys, 12 x 10 mm */
    /* FUNC, big, on the left; under it KEYBOARD, TRK, PTN, SONG */
    {
        auto *f = key(L::FUNC, 101.0f, 62.0f, "FUNC");
        f->grey = true;
        f->lit = [this] { return funcLatch ? 1.0f : 0.0f; };
        f->onDown = [this](const juce::ModifierKeys &) { funcLatch = !funcLatch; };
        auto *kb = key(L::KEYB, KW, KH, "", 12);
        kb->tip = "KEYBOARD";
        kb->lit = [this] { return mode == M_KEYB ? 1.0f : 0.0f; };
        kb->onDown = [this](const juce::ModifierKeys &m) {
            if (func(m)) {   /* FUNC + KEYBOARD: KB SETUP - the keyboard's octave */
                funcLatch = false;
                octave = octave >= 3 ? -3 : octave + 1;
                message("KB SETUP", "OCTAVE " + juce::String(octave >= 0 ? "+" : "") + juce::String(octave));
                return;
            }
            mode = mode == M_KEYB ? M_GRID : M_KEYB;
            heldStep = -1;
        };
        auto *k = key(L::TRK, 101.0f, KH, "TRK");
        k->lit = [this] { return mode == M_TRK ? 1.0f : (mode == M_MUTE ? 0.5f : 0.0f); };
        k->onDown = [this](const juce::ModifierKeys &m) {
            const Mode want = func(m) ? M_MUTE : M_TRK;   /* FUNC + TRK: MUTE */
            funcLatch = false;
            mode = mode == want ? M_GRID : want;
            heldStep = -1;
        };
        /* PTN: the trig keys pick the next pattern (at the end of the one playing); more than one picked: a chain */
        auto *pt = key(L::PTN, 101.0f, KH, "PTN");
        pt->lit = [this] { return mode == M_PTN ? 1.0f : (proc.engine().chainLen.load() > 1 ? 0.4f : 0.0f); };
        pt->onDown = [this](const juce::ModifierKeys &m) {
            if (func(m)) {   /* FUNC + PTN: BANK (DIGGATONI has one bank of 16) */
                funcLatch = false;
                message("BANK A", "16 PATTERNS: A01-A16");
                return;
            }
            mode = mode == M_PTN ? M_GRID : M_PTN;
            ptnPicks = 0, heldStep = -1;
        };
        /* SONG: the song on or off; FUNC + SONG: SONG EDIT - the trig keys add rows (the same pattern again: one more
           repeat), NO takes the last row away, YES plays it */
        auto *so = key(L::SONG, 101.0f, KH, "SONG");
        so->lit = [this] { return proc.engine().songMode.load() ? 1.0f : (mode == M_SONG ? 0.5f : 0.0f); };
        so->onDown = [this](const juce::ModifierKeys &m) {
            auto &e = proc.engine();
            if (func(m)) {
                funcLatch = false;
                mode = mode == M_SONG ? M_GRID : M_SONG;
                heldStep = -1;
                if (mode == M_SONG) message("SONG EDIT", "TRIG: ADD  NO: UNDO");
                return;
            }
            if (e.songLen.load() == 0) {
                message("SONG", "EMPTY: FUNC + SONG");
                return;
            }
            e.songMode.store(!e.songMode.load());
            message("SONG MODE", e.songMode.load() ? "ON" : "OFF");
        };
    }
    /* the menu keys under the screen: PERFORM, SETTINGS, VOICE SETUP, TEMPO */
    {
        auto *pf = key({L::ICON_X[0], L::ICON_Y}, KW, KH, "", 17);
        pf->tip = "PERFORM";
        pf->lit = [this] { return proc.perform.load() ? 1.0f : 0.0f; };
        pf->onDown = [this](const juce::ModifierKeys &m) {   /* PRESET/KIT: the kit menu; FUNC: PERFORM KIT on / off */
            if (func(m)) {
                funcLatch = false;
                proc.perform.store(!proc.perform.load());
                message("PERFORM KIT", proc.perform.load() ? "ON: SOUNDS STAY" : "OFF: KIT PER PATTERN");
                return;
            }
            if (onSound) onSound(0);
        };
        auto *st = key({L::ICON_X[1], L::ICON_Y}, KW, KH, "", 7);
        st->tip = "SETTINGS";
        st->onDown = [this](const juce::ModifierKeys &m) {
            if (func(m)) {   /* FUNC: SAVE PROJ - the DAW keeps it */
                funcLatch = false;
                message("SAVE PROJECT", "SAVED WITH THE DAW");
                return;
            }
            message("DIGGATONI", "MIDI CH N = TRACK N");
        };
        auto *vo = key({L::ICON_X[2], L::ICON_Y}, KW, KH, "VOICE");
        vo->onDown = [this](const juce::ModifierKeys &m) {
            funcLatch = false;
            (void)m;   /* (FUNC: UNISON - the same: one voice or many) */
            auto *p = proc.param(pidx(sel(), TP_POLY));
            swtd::gestureTouch(this, p);
            p->setValueNotifyingHost(p->get() > 0.5f ? 0.0f : 1.0f);
            message("VOICES T" + juce::String(sel() + 1), p->get() > 0.5f ? (choiceIndex(proc.param(gidx(G_OS))->get(), 2) ? "POLY (32)" : "POLY (16)") : "MONO");
        };
        auto *te = key({L::ICON_X[3], L::ICON_Y}, KW, KH, "", 6);
        te->tip = "TEMPO";
        te->onDown = [this](const juce::ModifierKeys &m) {
            juce::ignoreUnused(m);
            funcLatch = false;   /* (with FUNC or without: tap; the first one shows the tempo) */
            message("TEMPO", juce::String(proc.bpmNow.load(), 1) + " BPM");
            const auto now = juce::Time::getMillisecondCounterHiRes();
            if (tapLast > 0.0 && now - tapLast < 2000.0) {
                const double bpm = juce::jlimit(30.0, 300.0, 60000.0 / (now - tapLast));
                auto *tp = proc.param(gidx(G_TEMPO));
                swtd::gestureTouch(this, tp);
                tp->setValueNotifyingHost((float)((bpm - 30.0) / 270.0));
                message("TAP TEMPO", juce::String(bpm, 1) + " BPM");
            }
            tapLast = now;
        };
        for (int i = 0; i < 3; ++i) {   /* REC, PLAY, STOP (FUNC: copy, clear, paste) */
            auto *t = key({L::TR_X[i], L::TR_Y}, 101.0f, 55.0f, "", 1 + i);
            t->tip = i == 0 ? "PAGES REC" : (i == 1 ? "PAGES PLAY" : "PAGES STOP");
            t->lit = [this, i] {
                if (i == 0) return proc.engine().recArm.load() ? ((proc.ownPlay.load() || proc.hostPlaying.load()) && (juce::Time::getMillisecondCounter() / 300) % 2 ? 0.45f : 1.0f) : 0.0f;
                return i == 1 && (proc.ownPlay.load() || proc.hostPlaying.load()) ? 1.0f : 0.0f;
            };
            t->onDown = [this, i](const juce::ModifierKeys &m) { transport(i, m); };
        }
    }
    /* the page keys under the encoders */
    const char *const PK[6] = {"TRIG", "SYN", "FLTR", "AMP", "FX", "MOD"};
    for (int i = 0; i < 6; ++i) {
        auto *k = key({L::PAGE_X[i], L::PAGE_Y}, KW, KH, PK[i]);
        k->lit = [this, i] {
            static const int FIRST[7] = {P_TRIG, P_SYN1, P_FLTR1, P_AMP, P_FX, P_MOD1, NPAGE};
            if (i == 4) return page == P_FX || (page >= P_DLY && page <= P_CHR) ? 1.0f : 0.0f;
            if (i == 5) return (page >= P_MOD1 && page <= P_MOD3) || page == P_CMP ? 1.0f : 0.0f;
            return page >= FIRST[i] && page < FIRST[i + 1] ? 1.0f : 0.0f;
        };
        k->onDown = [this, i](const juce::ModifierKeys &m) { pageKey(i, m); };
    }
    /* YES, NO, the arrows, PAGE */
    {
        auto *yes = key(L::YES, KW, KH, "YES");
        yes->onDown = [this](const juce::ModifierKeys &m) {
            auto &e = proc.engine();
            if (func(m)) {   /* FUNC + YES: SAVE the track's sound */
                funcLatch = false;
                if (onSound) onSound(1);
                return;
            }
            if (mode == M_SONG) {
                e.songMode.store(!e.songMode.load() && e.songLen.load() > 0);
                message("SONG MODE", e.songMode.load() ? "ON" : "OFF");
                return;
            }
            proc.audition(sel(), (int)std::lround(proc.param(pidx(sel(), TP_T_NOTE))->get() * 127.0f) + octave * 12);
        };
        auto *no = key(L::NO, KW, KH, "NO");
        no->onDown = [this](const juce::ModifierKeys &m) {
            auto &e = proc.engine();
            if (func(m)) {   /* FUNC + NO: RELOAD - the track's sound as it was loaded */
                funcLatch = false;
                if (onSound) onSound(2);
                return;
            }
            if (mode == M_SONG && e.songLen.load() > 0) {
                e.songLen.store(e.songLen.load() - 1);
                if (e.songLen.load() == 0) e.songMode.store(false);
                message("SONG", juce::String(e.songLen.load()) + " ROWS");
                return;
            }
            heldStep = -1;
            mode = M_GRID;
            funcLatch = false;
        };
        const juce::Point<float> ap[4] = {L::UP, L::DOWN, L::LEFTA, L::RIGHT};
        const char *const AR[4] = {"^", "v", "<", ">"};
        for (int i = 0; i < 4; ++i) {
            auto *a = key(ap[i], KW, KH, AR[i], 8 + i);
            a->tip = "NAV ARROWS";
            a->onDown = [this, i](const juce::ModifierKeys &m) { arrow(i, m); };
        }
        auto *pg = key(L::PAGE_KEY, 101.0f, KH, "PAGE");
        pg->lit = [this] { return proc.engine().fill.load() ? 1.0f : 0.0f; };
        pg->onDown = [this](const juce::ModifierKeys &m) {
            auto &ts = proc.engine().pat[proc.engine().patIndex.load()].t[sel()];
            if (func(m)) {   /* FUNC + PAGE: the track's length 16 / 32 / 48 / 64 */
                ts.length = (uint8_t)(ts.length >= 64 ? 16 : ((ts.length + 16) / 16) * 16);
                message("LENGTH", juce::String(ts.length) + " STEPS");
                funcLatch = false;
            } else if (proc.ownPlay.load() || proc.hostPlaying.load())
                pageDownAt = juce::Time::getMillisecondCounter();   /* playing: held, FILL (poll); a short press, the next page */
            else
                nextStepPage();
        };
        pg->onUp = [this] {
            if (pageDownAt != 0 && !proc.engine().fill.load()) nextStepPage();
            pageDownAt = 0;
            proc.engine().fill.store(false);
        };
    }
    /* ARPEGGIATOR, +, NOTE EDIT, - */
    {
        auto *ar = key(L::ARP, 69.0f, 68.0f, "", 13);
        ar->tip = "ARP";
        ar->lit = [this] { return page >= P_ARP ? 1.0f : (arpOnSel() ? 0.4f : 0.0f); };
        ar->onDown = [this](const juce::ModifierKeys &) { page = page == P_ARP ? P_AOF1 : (page == P_AOF1 ? P_AOF2 : P_ARP);   /* ARP: its page, then its offsets */
            heldStep = -1; };
        auto *ne = key(L::NOTE, 69.0f, 68.0f, "", 16);
        ne->tip = "NOTE";
        ne->onDown = [this](const juce::ModifierKeys &) { message("NOTE EDIT", "HOLD A TRIG + ARROWS"); };
        for (int i = 0; i < 2; ++i) {   /* - and +: the track's note (FUNC: an octave) */
            auto *t = key(i == 0 ? L::MINUS : L::PLUS, 69.0f, 68.0f, i == 0 ? "-" : "+", i == 0 ? 15 : 14);
            t->onDown = [this, i](const juce::ModifierKeys &m) {
                auto *p = proc.param(pidx(sel(), TP_T_NOTE));
                const int st = func(m) ? 12 : 1;
                funcLatch = false;
                if (auto *hs = heldStepPtr()) {   /* a held step: its own note */
                    const int base = hs->note == 255 ? (int)std::lround(p->get() * 127.0f) : hs->note;
                    hs->note = (uint8_t)juce::jlimit(0, 127, base + (i == 0 ? -st : st));
                    message("NOTE", juce::MidiMessage::getMidiNoteName(hs->note, true, true, 4));
                    return;
                }
                swtd::gestureTouch(this, p);
                p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->get() + (float)(i == 0 ? -st : st) / 127.0f));
                message("TRANSPOSE T" + juce::String(sel() + 1), juce::MidiMessage::getMidiNoteName((int)std::lround(p->get() * 127.0f), true, true, 4));
            };
        }
    }
    for (int i = 0; i < 16; ++i)
        steps.push_back(add<StepKey>(*this, i, sd++));
}

void Panel::chooseMachine(bool filter)
{
    const int t = sel();
    const int n = filter ? NFMACH : NMACH, tp = filter ? TP_FMACH : TP_MACH;
    const int cur = choiceIndex(proc.param(pidx(t, tp))->get(), n);
    const bool rift = choiceIndex(proc.param(gidx(G_OS))->get(), 2) == 1;
    juce::PopupMenu m;
    m.addSectionHeader("T" + juce::String(t + 1) + (filter ? " FILTER" : " MACHINE"));
    /* in RIFT's own MACHINE SEL order: the stock four, FASCIA ORGAN SILT LIGATURE CONTOUR SPALL STRATA, then JUNCTION */
    static const int ORDER[NMACH] = {M_FMTONE, M_FMDRUM, M_WAVETONE, M_SWARMER, M_FASCIA, M_ORGAN, M_SILT, M_LIGATURE,
                                     M_CONTOUR, M_SPALL, M_STRATA, M_JUNCTION};
    for (int j = 0; j < n; ++j) {
        const int i = filter ? j : ORDER[j];
        if (!filter && riftMachine(i) && !rift && i != cur) continue;   /* RIFT's machines only on the RIFT OS */
        if (!filter && i == M_FASCIA) m.addSectionHeader("RIFT - by de_patterning");
        if (!filter && i == M_JUNCTION) m.addSectionHeader("RIFT DRUMS");
        m.addItem(i + 1, filter ? FMACH_NAME[i] : MACH_NAME[i], true, i == cur);
    }
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self, t, n, tp](int r) {
        if (self == nullptr || r <= 0) return;
        auto *p = self->proc.param(pidx(t, tp));
        swtd::gestureTouch(self.getComponent(), p);
        p->setValueNotifyingHost(choiceValue(r - 1, n));
    });
}

void Panel::sequencerSetup()
{
    auto &e = proc.engine();
    const int t = sel();
    auto &ts = e.pat[e.patIndex.load()].t[t];
    juce::PopupMenu m, len, spd;
    for (int l : {4, 8, 12, 16, 24, 32, 48, 64})
        len.addItem(100 + l, juce::String(l) + " STEPS", true, ts.length == l);
    static const char *const SP[7] = {"1/8X", "1/4X", "1/2X", "3/4X", "1X", "3/2X", "2X"};
    for (int i = 0; i < 7; ++i)
        spd.addItem(200 + i, SP[i], true, ts.speed == i);
    m.addSectionHeader("T" + juce::String(t + 1) + " SEQUENCER");
    m.addSubMenu("LENGTH", len);
    m.addSubMenu("SPEED", spd);
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self, t](int r) {
        if (self == nullptr || r <= 0) return;
        auto &e2 = self->proc.engine();
        auto &ts2 = e2.pat[e2.patIndex.load()].t[t];
        if (r >= 200) ts2.speed = (uint8_t)(r - 200);
        else ts2.length = (uint8_t)(r - 100);
    });
}

juce::String Panel::pageName() const
{
    static const char *const N[NPAGE] = {"TRIG", "SYN1", "SYN2", "SYN3", "SYN4", "FLTR1", "FLTR2", "AMP", "FX", "LFO1", "LFO2", "LFO3", "DELAY", "REVERB", "CHORUS", "COMP", "ARP", "ARP OFS 1-8", "ARP OFS 9-16"};
    return N[page];
}

void Panel::pageKey(int i, const juce::ModifierKeys &m)
{
    const bool f = func(m);
    funcLatch = false;
    heldStep = heldStep;   /* (a held step stays held: its locks on every page) */
    switch (i) {
    case 0:
        if (f) {   /* FUNC + TRIG: QUANTIZE (live recording on the step, or with its micro timing) */
            auto &e = proc.engine();
            e.recQuantize.store(!e.recQuantize.load());
            message("LIVE REC QUANTIZE", e.recQuantize.load() ? "ON" : "OFF");
            return;
        }
        page = P_TRIG;
        break;
    case 1:
        if (f) { chooseMachine(false); return; }   /* FUNC + SYN: MACHINE */
        page = page >= P_SYN1 && page < P_SYN1 + synPages() - 1 ? (Page)(page + 1) : P_SYN1;
        break;
    case 2:
        if (f) { chooseMachine(true); return; }   /* FUNC + FLTR: SETUP - the filter machine */
        page = page == P_FLTR1 ? P_FLTR2 : P_FLTR1;
        break;
    case 3:
        if (f) { sequencerSetup(); return; }   /* FUNC + AMP: SEQUENCER - the track's length and speed */
        page = P_AMP;
        break;
    case 4: page = f ? (page == P_DLY ? P_REV : (page == P_REV ? P_CHR : P_DLY)) : P_FX; break;
    default: page = f ? P_CMP : (page >= P_MOD1 && page < P_MOD3 ? (Page)(page + 1) : P_MOD1); break;
    }
}

int Panel::synPages() const
{
    const int m = proc.engine().machineOf(sel());
    const float v0 = proc.param(pidx(sel(), TP_SYN0))->get();
    int n = 1;
    for (int i = 0; i < 32; ++i)
        if (const char *nm = synNameFor(m, i, v0); nm != nullptr && *nm) n = i / 8 + 1;
    return n;
}

bool Panel::press(const juce::String &tip, int icon, const juce::ModifierKeys &m, bool release)
{
    for (auto *k : keys)
        if ((icon >= 0 && k->icon == icon) || (icon < 0 && k->tip == tip)) {
            if (k->onDown) k->onDown(m);
            if (release && k->onUp) k->onUp();
            return true;
        }
    return false;
}
bool Panel::releaseKey(const juce::String &tip)
{
    for (auto *k : keys)
        if (k->tip == tip && k->onUp) { k->onUp(); return true; }
    return false;
}

void Panel::nextStepPage()
{
    stepPage = (stepPage + 1) % juce::jmax(1, (trackLength() + 15) / 16);
    heldStep = -1;
}

/* the held step's settings on the TRIG page */
static int rtrIndex(const td::Step &s) { return s.retrig ? s.rtrRate + 1 : 0; }

Panel::Slot Panel::slot(int k) const
{
    if (page == P_TRIG && heldStep >= 0) {
        static const char *const N[8] = {"NOTE", "VEL", "LEN", "SLID", "COND", "RTRG", "RLEN", "RVEL"};
        Slot h;
        h.name = N[k], h.step = k + 1;
        return h;
    }
    const int t = sel();
    const int m = proc.engine().machineOf(t);
    auto tr = [&](int tp, const juce::String &nm = {}) {
        Slot s;
        s.param = pidx(t, tp);
        s.tp = tp;
        s.name = nm.isNotEmpty() ? nm : juce::String(params()[(size_t)s.param].label);
        return s;
    };
    auto gl = [&](int g) {
        Slot s;
        s.param = gidx(g);
        s.name = params()[(size_t)s.param].label;
        return s;
    };
    const int V = TP_V0;
    switch (page) {
    case P_TRIG: {
        static const int T[8] = {TP_T_NOTE, TP_T_VEL, TP_T_LEN, TP_PORT, TP_MACH, TP_FMACH, TP_POLY, -1};
        return T[k] < 0 ? Slot() : tr(T[k]);
    }
    case P_SYN1:
    case P_SYN2:
    case P_SYN3:
    case P_SYN4: {
        const int idx = (page - P_SYN1) * 8 + k;
        const char *nm = synNameFor(m, idx, proc.param(pidx(t, TP_SYN0))->get());
        return *nm ? tr(TP_SYN0 + idx, nm) : Slot();
    }
    case P_FLTR1: {
        static const int F[8] = {VP_F_ATK, VP_F_DEC, VP_F_SUS, VP_F_REL, VP_F_FRQ, VP_F_RES, VP_F_TYP, VP_F_ENV};
        const int fm = choiceIndex(proc.param(pidx(t, TP_FMACH))->get(), NFMACH);
        if (F[k] == VP_F_RES)
            return tr(V + F[k], fm == FM_COMBM || fm == FM_COMBP ? "FDBK" : (fm == FM_EQ ? "GAIN" : "RESO"));
        if (F[k] == VP_F_TYP) {
            if (fm == FM_LP4) return Slot();
            return tr(V + F[k], fm == FM_COMBM || fm == FM_COMBP ? "LPF" : (fm == FM_EQ ? "Q" : "TYPE"));
        }
        return tr(V + F[k]);
    }
    case P_FLTR2: {
        static const int F[8] = {VP_F_DEL, -1, -1, VP_F_KEY, VP_F_BASE, VP_F_WID, VP_F_BWRT, VP_F_RST};   /* (the Digitone II's page) */
        return F[k] < 0 ? Slot() : tr(V + F[k]);
    }
    case P_AMP: {
        /* as the Digitone II: ADSR shows ATK DEC SUS REL, AHD shows ATK HOLD DEC REL; RSET MODE PAN VOL under them */
        const bool adsr = proc.param(pidx(t, V + VP_A_MODE))->get() > 0.5f;
        static const int A[8] = {VP_A_ATK, VP_A_DEC, VP_A_SUS, VP_A_REL, VP_A_RST, VP_A_MODE, VP_PAN, VP_VOL};
        static const int H[8] = {VP_A_ATK, VP_A_HLD, VP_A_DEC, VP_A_REL, VP_A_RST, VP_A_MODE, VP_PAN, VP_VOL};
        return tr(V + (adsr ? A[k] : H[k]));
    }
    case P_FX: {
        static const int X[8] = {V + VP_X_BR, V + VP_X_OVR, V + VP_X_SRR, V + VP_X_SRRT, TP_S_DEL, TP_S_REV, TP_S_CHR, V + VP_X_ODRT};
        return tr(X[k]);
    }
    case P_MOD1:
    case P_MOD2:
    case P_MOD3: return tr(TP_L1 + (page - P_MOD1) * 8 + k);
    case P_DLY: return gl(G_DLY_TIM + k);
    case P_REV: return k < 7 ? gl(G_REV_PRE + k) : Slot();
    case P_CHR: return k < 7 ? gl(G_CHR_DEP + k) : Slot();
    case P_ARP: {
        static const int A[8] = {TP_ARP_MODE, TP_ARP_SPD, TP_ARP_RNG, TP_ARP_NLEN, TP_ARP_LEN, -1, -1, -1};
        return A[k] < 0 ? Slot() : tr(A[k]);
    }
    case P_AOF1:
    case P_AOF2: return tr(TP_ARP_OFS0 + (page - P_AOF1) * 8 + k);
    case P_CMP: return k < 7 ? gl(G_CMP_THR + k) : gl(G_OVERDRIVE);
    default: return Slot();
    }
}

bool Panel::arpOnSel() const { return choiceIndex(proc.param(pidx(sel(), TP_ARP_MODE))->get(), NAMODE) != AM_OFF; }

int Panel::trackLength() const { return proc.engine().pat[proc.engine().patIndex.load()].t[sel()].length; }

td::Step *Panel::heldStepPtr()
{
    if (heldStep < 0)
        return nullptr;
    auto &e = proc.engine();
    return &e.pat[e.patIndex.load()].t[sel()].s[stepPage * 16 + heldStep];
}

juce::String Panel::slotValue(int k) const
{
    const auto s = slot(k);
    if (s.step > 0) {
        auto &en = proc.engine();
        const Step &x = en.pat[en.patIndex.load()].t[sel()].s[stepPage * 16 + heldStep];
        auto def = [&](int tp, uint8_t v) { return juce::String(paramText(pidx(sel(), tp), v == 255 ? proc.param(pidx(sel(), tp))->get() : (float)v / 127.0f, 0)); };
        switch (s.step) {
        case ST_NOTE: return def(TP_T_NOTE, x.note);
        case ST_VEL: return def(TP_T_VEL, x.vel);
        case ST_LEN: return def(TP_T_LEN, x.len);
        case ST_SLIDE: return x.slide ? "ON" : "OFF";
        case ST_COND: return juce::String(condText(x.cond, x.condA, x.condB));
        case ST_RTRG: return x.retrig ? "1/" + juce::String((int)RTR_RATES[juce::jmin<int>(x.rtrRate, 16)]) : juce::String("OFF");
        case ST_RLEN: return juce::String((float)x.rtrLen * 0.25f, 2);
        default: return juce::String((int)x.rtrVel);
        }
    }
    if (s.param < 0)
        return {};
    float v = proc.param(s.param)->get();
    if (heldStep >= 0 && s.tp >= 0 && s.tp < NLOCKABLE) {
        auto &e = proc.engine();
        v = e.pat[e.patIndex.load()].t[sel()].s[stepPage * 16 + heldStep].lockOr(s.tp, v);
    }
    return juce::String(paramText(s.param, v, proc.engine().machineOf(sel())));
}

bool Panel::slotLocked(int k) const
{
    const auto s = slot(k);
    if (s.step > 0) {
        auto &en = proc.engine();
        const Step &x = en.pat[en.patIndex.load()].t[sel()].s[stepPage * 16 + heldStep];
        const bool own[9] = {false, x.note != 255, x.vel != 255, x.len != 255, x.slide != 0, x.cond != C_NONE, x.retrig != 0, x.retrig && x.rtrLen != 4, x.retrig && x.rtrVel != 0};
        return own[s.step];
    }
    if (heldStep < 0 || s.tp < 0 || s.tp >= NLOCKABLE)
        return false;
    auto &e = proc.engine();
    return e.pat[e.patIndex.load()].t[sel()].s[stepPage * 16 + heldStep].hasLock(s.tp);
}

void Panel::turn(int k, float dy, bool fine, bool)
{
    const auto s = slot(k);
    if (s.step > 0) {
        auto *x = heldStepPtr();
        const bool byStep = s.step >= ST_SLIDE;
        stepAcc[k] += dy;
        const float per = byStep ? 8.0f : (fine ? 9.0f : 3.0f);
        const int d = (int)(stepAcc[k] / per);
        if (x == nullptr || d == 0) return;
        stepAcc[k] -= (float)d * per;
        auto own = [&](uint8_t v, int tp) { return v == 255 ? (int)std::lround(proc.param(pidx(sel(), tp))->get() * 127.0f) : (int)v; };
        switch (s.step) {
        case ST_NOTE: x->note = (uint8_t)juce::jlimit(0, 127, own(x->note, TP_T_NOTE) + d); break;
        case ST_VEL: x->vel = (uint8_t)juce::jlimit(1, 127, own(x->vel, TP_T_VEL) + d); break;
        case ST_LEN: x->len = (uint8_t)juce::jlimit(0, 127, own(x->len, TP_T_LEN) + d); break;
        case ST_SLIDE: x->slide = d > 0 ? 1 : 0; break;
        case ST_COND: {
            const auto &l = condList();
            const auto c = l[(size_t)juce::jlimit(0, (int)l.size() - 1, condIndex(x->cond, x->condA, x->condB) + d)];
            x->condA = c.a, x->condB = c.b, x->cond = c.cond;
            break;
        }
        case ST_RTRG: {
            int r = rtrIndex(*x);
            r = r == 0 && d > 0 ? 13 : juce::jlimit(0, 17, r + d);   /* (switched on at 1/32) */
            if (r > 0) x->rtrRate = (uint8_t)(r - 1);
            x->retrig = r > 0;
            break;
        }
        case ST_RLEN: x->rtrLen = (uint8_t)juce::jlimit(1, 64, x->rtrLen + d); break;
        default: x->rtrVel = (int8_t)juce::jlimit(-127, 127, x->rtrVel + d * 4); break;
        }
        if (x->type == TRIG_NONE && s.step != ST_SLIDE) x->type = TRIG_NOTE;
        return;
    }
    if (s.param < 0)
        return;
    turnSlot = k, turnUntil = juce::Time::getMillisecondCounter() + 900;
    const auto &d = params()[(size_t)s.param];
    auto *p = proc.param(s.param);
    float delta = d.steps > 1 ? (dy > 0 ? 1.0f : -1.0f) / (float)(d.steps - 1) : dy / (fine ? 1600.0f : 400.0f);
    if (d.steps > 1) {   /* a choice: one step per 14 pixels */
        stepAcc[k] += dy;
        if (std::fabs(stepAcc[k]) < 14.0f)
            return;
        stepAcc[k] = 0.0f;
    }
    if (auto *st = heldStepPtr(); st != nullptr && s.tp >= 0 && s.tp < NLOCKABLE) {
        /* a held step: a parameter lock (an empty step becomes a trigless lock) */
        const float v = juce::jlimit(0.0f, 1.0f, st->lockOr(s.tp, p->get()) + delta);
        if (!st->setLock(s.tp, v))
            message("16 LOCKS", "ON THIS STEP");
        else if (st->type == TRIG_NONE)
            st->type = TRIG_LOCK;
        return;
    }
    swtd::gestureTouch(this, p);
    p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->get() + delta));
    lastTouched = s.param, lastTouchAt = juce::Time::getMillisecondCounter();
}

void Panel::resetSlot(int k)
{
    const auto s = slot(k);
    if (s.step > 0) {
        if (auto *x = heldStepPtr()) {
            const Step d;
            switch (s.step) {
            case ST_NOTE: x->note = d.note; break;
            case ST_VEL: x->vel = d.vel; break;
            case ST_LEN: x->len = d.len; break;
            case ST_SLIDE: x->slide = 0; break;
            case ST_COND: x->cond = C_NONE; break;
            case ST_RTRG: x->retrig = 0; break;
            case ST_RLEN: x->rtrLen = d.rtrLen; break;
            default: x->rtrVel = 0; break;
            }
        }
        return;
    }
    if (s.param < 0)
        return;
    if (auto *st = heldStepPtr(); st != nullptr && s.tp >= 0) {
        st->clearLock(s.tp);
        return;
    }
    auto *p = proc.param(s.param);
    swtd::gestureTouch(this, p);
    p->setValueNotifyingHost(params()[(size_t)s.param].def);
}

void Panel::stepClick(int i, const juce::ModifierKeys &m, bool longPress)
{
    auto &e = proc.engine();
    if (mode == M_TRK) {
        proc.selTrack.store(i);
        knobs[1]->rebind(pidx(i, TP_V0 + VP_VOL));
        heldStep = -1;
        message("TRACK " + juce::String(i + 1), MACH_NAME[e.machineOf(i)]);
        mode = M_GRID;
        return;
    }
    if (mode == M_MUTE) {
        e.muteMask.fetch_xor(1u << i);
        return;
    }
    auto pname = [](int p) { return juce::String("A") + juce::String(p + 1).paddedLeft('0', 2); };
    if (mode == M_PTN) {
        if (ptnPicks < 64) ptnPick[ptnPicks++] = i;
        if (ptnPicks == 1) {   /* one: the next pattern (now, when stopped) */
            e.chainLen.store(0);
            e.queuePattern(i);
            message("PATTERN", pname(i) + (proc.ownPlay.load() || proc.hostPlaying.load() ? " NEXT" : ""));
        } else {   /* more: a chain, in the order picked */
            for (int j = 0; j < ptnPicks; ++j)
                e.chain[j] = ptnPick[j];
            e.chainLen.store(ptnPicks);
            juce::String c;
            for (int j = 0; j < std::min(ptnPicks, 4); ++j)
                c << (j ? "-" : "") << pname(ptnPick[j]);
            message("CHAIN", c + (ptnPicks > 4 ? "..." : ""));
        }
        return;
    }
    if (mode == M_SONG) {
        const int n = e.songLen.load();
        if (n > 0 && e.song[n - 1].pat == i && e.song[n - 1].reps < 99)
            ++e.song[n - 1].reps;
        else if (n < Engine::NSONG)
            e.song[n] = {(uint8_t)i, 1}, e.songLen.store(n + 1);
        const auto &r = e.song[e.songLen.load() - 1];
        message("ROW " + juce::String(e.songLen.load()), pname(r.pat) + " X" + juce::String(r.reps));
        return;
    }
    if (mode == M_KEYB) {   /* the trig keys as a keyboard, C at the first */
        keyNote[i] = 48 + octave * 12 + i;
        proc.noteFromPanel(sel(), keyNote[i], true);
        return;
    }
    Step &s = e.pat[e.patIndex.load()].t[sel()].s[stepPage * 16 + i];
    if (longPress || m.isPopupMenu()) {   /* held: its locks with the encoders */
        heldStep = heldStep == i ? -1 : i;
        return;
    }
    if (func(m)) {   /* FUNC + a trig key: an accent on it */
        s.accent = !s.accent;
        funcLatch = false;
        return;
    }
    if (rtrg && s.type == TRIG_NOTE) {
        s.retrig = !s.retrig;
        return;
    }
    if (s.type == TRIG_NONE)
        s.type = TRIG_NOTE;
    else
        s.clear();
    heldStep = -1;
}

void Panel::stepUp(int i)
{
    if (mode == M_KEYB && keyNote[i] > 0) {
        proc.noteFromPanel(sel(), keyNote[i], false);
        keyNote[i] = 0;
    }
}

void Panel::paintLocks(int j)
{
    const Step *src = heldStepPtr();
    if (src == nullptr || j == heldStep)
        return;
    auto &e = proc.engine();
    Step &d = e.pat[e.patIndex.load()].t[sel()].s[stepPage * 16 + j];
    for (const auto &l : src->lock)
        if (l.p != 255)
            d.setLock(l.p, l.v);
    if (d.type == TRIG_NONE)
        d.type = TRIG_LOCK;
}

void Panel::transport(int k, const juce::ModifierKeys &m)
{
    auto &e = proc.engine();
    auto &ts = e.pat[e.patIndex.load()].t[sel()];
    if (func(m)) {   /* FUNC: REC copies the track, PLAY clears it, STOP pastes */
        funcLatch = false;
        if (k == 0) clipTrack = ts, clipT = true, message("COPY", "TRACK " + juce::String(sel() + 1));
        else if (k == 1) ts = td::TrackSeq(), message("CLEAR", "TRACK " + juce::String(sel() + 1));
        else if (clipT) ts = clipTrack, message("PASTE", "TRACK " + juce::String(sel() + 1));
        return;
    }
    if (k == 1) proc.ownPlay.store(!proc.ownPlay.load());
    else if (k == 2) {
        if (!proc.ownPlay.load()) e.allNotesOff();
        proc.ownPlay.store(false);
    } else {   /* REC: LIVE RECORDING on or off (notes and knob moves go into the pattern while it plays) */
        e.recArm.store(!e.recArm.load());
        message("LIVE RECORDING", e.recArm.load() ? "ON" : "OFF");
    }
}

void Panel::arrow(int dir, const juce::ModifierKeys &m)
{
    if (func(m)) {   /* FUNC + up / down: TRIG MODE (the trig keys as steps or as a keyboard); FUNC + left / right: MICRO TIMING */
        funcLatch = false;
        if (dir < 2) {
            mode = dir == 0 ? M_KEYB : M_GRID;
            heldStep = -1;
            message("TRIG MODE", mode == M_KEYB ? "KEYBOARD" : "STEPS");
            return;
        }
        if (heldStepPtr() == nullptr) {
            message(juce::String::fromUTF8("\xc2\xb5TIME"), "HOLD A TRIG FIRST");
            return;
        }
    }
    if (auto *st = heldStepPtr()) {   /* a held step: up / down its note, left / right its micro timing */
        if (dir < 2) {
            const int base = st->note == 255 ? (int)std::lround(proc.param(pidx(sel(), TP_T_NOTE))->get() * 127.0f) : st->note;
            st->note = (uint8_t)juce::jlimit(0, 127, base + (dir == 0 ? 1 : -1));
            message("NOTE", juce::MidiMessage::getMidiNoteName(st->note, true, true, 4));
        } else {
            st->micro = (int8_t)juce::jlimit(-23, 23, st->micro + (dir == 2 ? -1 : 1));
            message("MICRO TIMING", juce::String(st->micro) + "/24");
        }
        return;
    }
    if (mode == M_KEYB && dir < 2) {
        octave = juce::jlimit(-3, 3, octave + (dir == 0 ? 1 : -1));
        return;
    }
    const int t = juce::jlimit(0, NTR - 1, sel() + (dir == 3 || dir == 0 ? 1 : -1));
    proc.selTrack.store(t);
    knobs[1]->rebind(pidx(t, TP_V0 + VP_VOL));
}

void Panel::message(const juce::String &a, const juce::String &b)
{
    msgA = a, msgB = b;
    msgUntil = juce::Time::getMillisecondCounter() + 1500;
}

bool Panel::keyPressed(const juce::KeyPress &k)
{
    if (k == juce::KeyPress::spaceKey) { transport(1, {}); return true; }
    if (k == juce::KeyPress::leftKey) { arrow(2); return true; }
    if (k == juce::KeyPress::rightKey) { arrow(3); return true; }
    if (k == juce::KeyPress::upKey) { arrow(0); return true; }
    if (k == juce::KeyPress::downKey) { arrow(1); return true; }
    return false;
}

void Panel::poll()
{
    if (glitch::tick()) {
        for (auto *st : steps) st->repaint();
        for (auto *k : keys)
            if (k->grey || k->litNow > 0.01f || k->icon == 1 || k->icon == 2) k->repaint();
        repaint(juce::Rectangle<int>((int)L::LED_X[0] - 12, (int)L::LED_Y[0] - 12, (int)(L::LED_X[3] - L::LED_X[0]) + 24, (int)(L::LED_Y[1] - L::LED_Y[0]) + 24));
    }
    if (pageDownAt != 0 && juce::Time::getMillisecondCounter() - pageDownAt > 250) proc.engine().fill.store(true);
    if (stepPage > 0 && stepPage * 16 >= trackLength()) stepPage = 0, heldStep = -1;   /* (a shorter track picked) */
    if (page >= P_SYN2 && page <= P_SYN4 && page - P_SYN1 >= synPages()) page = P_SYN1;   /* (a machine with fewer pages) */
    auto &e = proc.engine();
    const auto &ts = e.pat[e.patIndex.load()].t[sel()];
    const int now = e.stepNow[sel()].load();
    const uint32_t mutes = e.muteMask.load();
    for (int i = 0; i < 16; ++i) {
        auto *s = steps[(size_t)i];
        const int si = stepPage * 16 + i;
        int kind = ts.s[si].type;
        bool play = now == si, locks = false, dim = si >= ts.length;
        for (const auto &l : ts.s[si].lock)
            locks = locks || l.p != 255;
        if (mode == M_TRK) kind = i == sel() ? 1 : 0, play = false, locks = false, dim = false;
        if (mode == M_MUTE) kind = (mutes >> i) & 1u ? 0 : 1, play = false, locks = false, dim = false;
        if (mode == M_KEYB) kind = keyNote[i] > 0 ? 1 : 0, play = false, locks = false, dim = false;
        if (mode == M_PTN || mode == M_SONG) {   /* the pattern playing lit, the next one blinking */
            const int nx = e.patNext.load();
            kind = i == e.patIndex.load() || (nx == i && (juce::Time::getMillisecondCounter() / 250) % 2) ? 1 : 0;
            play = false, locks = false, dim = e.pat[i].empty() && i != e.patIndex.load();
        }
        const bool held = heldStep == i;
        if (kind != s->kind || play != s->play || locks != s->locks || held != s->held || dim != s->dim) {
            s->kind = kind, s->play = play, s->locks = locks, s->held = held, s->dim = dim;
            s->repaint();
        }
    }
    for (auto *k : keys)
        k->update();
    display->repaint();
    repaint(juce::Rectangle<int>((int)L::LED_X[0] - 12, (int)L::LED_Y[0] - 12, (int)(L::LED_X[3] - L::LED_X[0]) + 24, (int)(L::LED_Y[1] - L::LED_Y[0]) + 24));   /* (the page LEDs) */
}

juce::Image Panel::makeBackground(float sc)
{
    juce::Image img = plasticFace(sc);
    {   /* every part sits in the plastic: a soft shadow round its foot */
        juce::Graphics sg(img);
        sg.addTransform(juce::AffineTransform::scale(sc));
        auto foot = [&](juce::Rectangle<float> r, float rad) {
            for (int k = 0; k < 6; ++k) {
                sg.setColour(juce::Colour(0x0e000000));
                sg.fillRoundedRectangle(r.translated(2.5f + 0.5f * (float)k, 3.5f + 0.6f * (float)k).expanded(1.0f + 1.4f * (float)k), rad + (float)k);
            }
        };
        for (auto *c : getChildren()) {
            const auto ctr = c->getBounds().toFloat().getCentre();
            if (auto *k = dynamic_cast<Key *>(c)) foot(juce::Rectangle<float>(k->w, k->h).withCentre(ctr), 5.0f);
            else if (auto *sk = dynamic_cast<StepKey *>(c)) foot(juce::Rectangle<float>(sk->w, sk->h).withCentre(ctr), 6.0f);
            else if (auto *e = dynamic_cast<Encoder *>(c)) foot(juce::Rectangle<float>(e->d, e->d).withCentre(ctr), e->d * 0.5f);
            else if (auto *kn = dynamic_cast<Knob *>(c)) foot(juce::Rectangle<float>(kn->d, kn->d).withCentre(ctr), kn->d * 0.5f);
        }
    }
    dfui::addFingerprints(img, sc, {{1000, 560}, {300, 700}, {800, 860}, {1150, 380}, {480, 560}, {150, 600}}, 2121u);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(sc));
    {   /* the screen's frame: a black glass bezel set into the panel */
        auto f = L::SCREEN;
        const auto outer = f.expanded(4.0f);
        juce::Path ring;
        ring.addRoundedRectangle(outer, 13.0f);
        ring.addRoundedRectangle(f, 10.0f);
        ring.setUsingNonZeroWinding(false);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff4c4f54), outer.getX(), outer.getY(), juce::Colour(0xff08090a), outer.getRight(), outer.getBottom(), false));
        g.fillPath(ring);
        juce::Random hr(0xC4A7);
        for (float x = outer.getX() + 12.0f; x < outer.getRight() - 12.0f; x += 3.0f) {
            const float k = 1.0f - (x - outer.getX()) / outer.getWidth();
            g.setColour(juce::Colours::white.withAlpha(juce::jmax(0.0f, 0.10f + 0.34f * k * k + 0.10f * (hr.nextFloat() - 0.5f))));
            g.fillRect(x, outer.getY() + 0.8f, 3.2f, 0.9f);
        }
        for (float y = outer.getY() + 12.0f; y < outer.getBottom() - 12.0f; y += 3.0f) {
            const float k = 1.0f - (y - outer.getY()) / outer.getHeight();
            g.setColour(juce::Colours::white.withAlpha(juce::jmax(0.0f, 0.05f + 0.22f * k * k + 0.08f * (hr.nextFloat() - 0.5f))));
            g.fillRect(outer.getX() + 0.8f, y, 0.9f, 3.2f);
        }
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0e0f12), f.getX(), f.getY(), juce::Colour(0xff060607), f.getX(), f.getBottom(), false));
        g.fillRoundedRectangle(f, 10.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0x80000000), 0.0f, f.getY(), juce::Colour(0x00000000), 0.0f, f.getY() + 7.0f, false));
        g.fillRoundedRectangle(f.withHeight(9.0f), 10.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.16f), f.getX(), f.getY(), juce::Colours::white.withAlpha(0.03f), f.getRight(), f.getBottom(), false));
        g.drawRoundedRectangle(f.reduced(1.2f), 9.0f, 0.7f);
        g.setColour(juce::Colour(0xff030304));
        g.fillRoundedRectangle(L::OLED.expanded(5.0f, 4.0f), 2.5f);
        {   /* the name where the hardware prints its own: the drawn wordmark (tools/logo.py), printed under the glass */
            const auto logo = juce::ImageCache::getFromMemory(BinaryData::logo_png, BinaryData::logo_pngSize);
            const float top = L::OLED.getBottom() + 8.0f, h = juce::jmin(58.0f, f.getBottom() - top - 8.0f);
            const float w = h * (float)logo.getWidth() / (float)logo.getHeight();
            if (logo.isValid())
                g.drawImage(logo, juce::Rectangle<float>(w, h).withCentre({f.getX() + 22.0f + w * 0.5f, (top + f.getBottom() - 4.0f) * 0.5f}),
                            juce::RectanglePlacement::stretchToFit);
            else
                drawName(g, f.getX() + 34.0f, f.getBottom() - 38.0f);
        }
        glassSheen(g, f, f);
    }
    {   /* a sticker someone put on years ago (the drop: an insider with de_patterning): over the screen's corner, a hair
           crooked, and where it ran onto the screen's frame it was cut away with a blade along the frame's edge */
        const auto st = juce::ImageCache::getFromMemory(BinaryData::drop_sticker_png, BinaryData::drop_sticker_pngSize);
        if (st.isValid()) {
            const float h = 134.0f, sc = h / (float)st.getHeight();
            const juce::Point<float> c(634.0f, 116.0f);
            const auto tf = juce::AffineTransform::translation(-0.5f * (float)st.getWidth(), -0.5f * (float)st.getHeight())
                                .scaled(sc)
                                .rotated(0.21f)
                                .translated(c.x, c.y);
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path keep;   /* everything but the screen's frame: the cut */
            keep.addRectangle(0.0f, 0.0f, (float)W, (float)H);
            keep.addRoundedRectangle(L::SCREEN.expanded(4.0f), 13.0f);
            keep.setUsingNonZeroWinding(false);
            g.reduceClipRegion(keep);
            g.setColour(juce::Colour(0x5a000000));   /* its thickness: a thin shadow under the vinyl's edge, the lamp up left */
            g.drawImageTransformed(st, tf.translated(1.1f, 1.6f), true);
            g.setColour(juce::Colour(0x22000000));
            g.drawImageTransformed(st, tf.translated(2.2f, 3.0f), true);
            g.setOpacity(0.96f);
            g.drawImageTransformed(st, tf);
            g.setOpacity(1.0f);
            {   /* in the room's light as the plastic round it: lit from the lamp, darker away from it; the panel's own grime on it */
                juce::Graphics::ScopedSaveState s2(g);
                g.reduceClipRegion(st, tf);
                const auto bb = juce::Rectangle<float>((float)st.getWidth(), (float)st.getHeight()).transformedBy(tf);
                g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.06f), bb.getX(), bb.getY(),
                                                       juce::Colour(0x2a000000), bb.getRight(), bb.getBottom(), false));
                g.fillRect(bb);
                juce::Random dr(0x5717);
                for (int i = 0; i < 120; ++i) {
                    const float x = bb.getX() + dr.nextFloat() * bb.getWidth(), y = bb.getY() + dr.nextFloat() * bb.getHeight();
                    const float sz = 0.5f + dr.nextFloat() * 0.9f;
                    g.setColour(juce::Colour::fromFloatRGBA(0.55f, 0.53f, 0.50f, 0.18f + 0.3f * dr.nextFloat()));
                    g.fillEllipse(x, y, sz, sz * 0.8f);
                }
            }
            /* the blade's line: the vinyl's cut edge catches a little light along the frame */
            juce::Graphics::ScopedSaveState s3(g);
            g.reduceClipRegion(st, tf.translated(0.0f, 0.0f));
            juce::Path cut;
            cut.addRoundedRectangle(L::SCREEN.expanded(4.0f), 13.0f);
            g.setColour(juce::Colour(0x55ffffff));
            g.strokePath(cut, juce::PathStrokeType(0.7f), juce::AffineTransform::translation(0.6f, 0.0f));
            g.setColour(juce::Colour(0x70000000));
            g.strokePath(cut, juce::PathStrokeType(0.9f));
        }
    }
    /* the back panel's sockets, printed along the top edge (as the hardware prints them) */
    const char *const JACK[9] = {"Phones", "L - Out - R", "L - In - R", "MIDI In", "MIDI Out", "MIDI Thru", "USB", "DC In", "Power"};
    const float JX[9] = {95.0f, 165.0f, 275.0f, 368.0f, 441.0f, 515.0f, 596.0f, 666.0f, 746.0f};
    for (int i = 0; i < 9; ++i) text(g, JACK[i], L::P(JX[i], 0.0f).x, 20.0f, 10.5f, PRINT_W, true, 110.0f);
    text(g, "Main Volume", L::VOLUME.x, L::VOLUME.y + 52.0f, 9.5f, PRINT_W, true, 130.0f);
    text(g, "Level/Data", L::LEVEL.x, L::LEVEL.y + 56.0f, 9.5f, PRINT_W, true, 120.0f);
    text(g, "Preset Pool", L::LEVEL.x, L::LEVEL.y + 75.0f, 8.5f, MINT, true, 120.0f);
    sub(g, "KB Setup", L::KEYB.x - 6.0f, L::KEYB.y + 47.0f, 110.0f);
    sub(g, "Mute Mode", L::TRK.x - 4.0f, L::TRK.y + 47.0f, 116.0f);
    sub(g, "Bank", L::PTN.x, L::PTN.y + 47.0f, 90.0f);
    sub(g, "Song Edit", L::SONG.x, L::SONG.y + 47.0f, 110.0f);
    const char *const IS[4] = {"Perform", "Save Proj", "Unison", "Tap Tempo"};
    for (int i = 0; i < 4; ++i) sub(g, IS[i], L::ICON_X[i], L::ICON_Y + 46.0f, 96.0f);
    const char *const TS[3] = {"Copy", "Clear", "Paste"};
    for (int i = 0; i < 3; ++i) sub(g, TS[i], L::TR_X[i], L::TR_Y + 48.0f, 96.0f);
    const char *const PS[6] = {"Quantize", "Machine", "Setup", "Sequencer", "Send FX", "Mixer"};
    for (int i = 0; i < 6; ++i) sub(g, PS[i], L::PAGE_X[i], L::PAGE_Y + 47.0f, 96.0f);
    sub(g, "Save", L::YES.x, L::YES.y + 47.0f, 90.0f);
    sub(g, "Reload", L::NO.x, L::NO.y + 47.0f, 90.0f);
    sub(g, "Trig Mode", L::UP.x, L::UP.y + 47.0f, 100.0f);
    sub(g, juce::String::fromUTF8("\xc2\xb5Time-"), L::LEFTA.x, L::LEFTA.y + 47.0f, 90.0f);
    sub(g, "Trig Mode", L::DOWN.x, L::DOWN.y + 47.0f, 100.0f);
    sub(g, juce::String::fromUTF8("\xc2\xb5Time+"), L::RIGHT.x, L::RIGHT.y + 47.0f, 90.0f);
    sub(g, "Fill/Setup", L::PAGE_KEY.x, L::PAGE_KEY.y + 47.0f, 100.0f);
    text(g, "Arpeggiator", L::ARP.x, L::ARP.y + 50.0f, 9.0f, MINT, true, 110.0f);
    text(g, "Transpose+", L::PLUS.x, L::PLUS.y + 50.0f, 8.5f, MINT, true, 74.0f);
    text(g, "Note Edit", L::NOTE.x, L::NOTE.y + 50.0f, 9.0f, PRINT_W, true, 110.0f);
    text(g, "Transpose-", L::MINUS.x, L::MINUS.y + 50.0f, 8.5f, MINT, true, 74.0f);
    for (int k = 0; k < 8; ++k)
        text(g, juce::String::charToString((juce::juce_wchar)('A' + k)), L::ENC_X[k % 4], L::ENC_Y[k / 4] + (k < 4 ? 50.0f : 54.0f), 9.0f, PRINT_W);
    text(g, "Track/Mute", L::trigCol(4) - 0.5f * L::TRIGD, (L::ROW_T1 + L::ROW_T2) * 0.5f, 9.0f, PRINT_W, true, 140.0f);
    {   /* the dotted brackets over 1-8 and 9-16's ends, as printed on the hardware */
        g.setColour(PRINT_W.withAlpha(0.7f));
        for (int d = 0; d < 6; ++d) {
            g.fillRect(L::trigCol(0) - 20.0f + 7.0f * (float)d, L::ROW_T1 + 56.0f, 3.5f, 1.2f);
            g.fillRect(L::trigCol(7) - 20.0f + 7.0f * (float)d, L::ROW_T1 + 56.0f, 3.5f, 1.2f);
        }
    }
    {   /* the maker's logo, above the encoders */
        const auto tag = juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
        if (tag.isValid()) {
            const auto r = juce::Rectangle<float>(130.0f, 130.0f * (float)tag.getHeight() / (float)tag.getWidth()).withCentre({1186.0f, 62.0f});
            g.setOpacity(0.92f);
            g.drawImage(tag, r, juce::RectanglePlacement::centred);
            g.setOpacity(1.0f);
        }
    }
    {   /* dust between the parts only, more toward the bottom */
        std::vector<juce::Rectangle<float>> ps;
        for (auto *c : getChildren()) if (c->getWidth() < 400 && c->getHeight() < 300) ps.push_back(c->getBounds().toFloat().expanded(2.0f));
        ps.push_back(L::SCREEN.expanded(6.0f));
        auto clear = [&](juce::Point<float> q) { for (auto &pr : ps) if (pr.contains(q)) return false; return true; };
        juce::Random dr(0xD157);
        for (int i = 0; i < 2800; ++i) {
            const juce::Point<float> q(14.0f + dr.nextFloat() * ((float)W - 28.0f), 14.0f + dr.nextFloat() * ((float)H - 28.0f));
            if (dr.nextFloat() > 0.45f + 0.55f * q.y / (float)H || !clear(q)) continue;
            const float sz = 0.7f + dr.nextFloat() * (dr.nextFloat() < 0.1f ? 1.8f : 0.8f);
            g.setColour(juce::Colour::fromFloatRGBA(0.70f, 0.69f, 0.66f, 0.10f + 0.26f * dr.nextFloat()));
            g.fillEllipse(q.x, q.y, sz, sz * (0.65f + 0.35f * dr.nextFloat()));
        }
    }
    dfui::drawScratches(g, juce::Rectangle<float>(40, 360, 1200, 560), 4, 37u, false);
    for (int i = 0; i < 5; ++i) {
        const float x = i == 4 ? L::P(465.0f, 0.0f).x : (i & 1 ? (float)W - 26.0f : 26.0f), y = i == 4 ? (float)H - 22.0f : (i & 2 ? (float)H - 26.0f : 26.0f);
        g.setColour(juce::Colour(0x50000000));
        g.fillEllipse(x - 7.0f, y - 5.5f, 17.0f, 17.0f);
        fb_art::screw(g, {x, y}, 8.0f, 300u + (juce::uint32)i * 17u, true);
    }
    return juce::NativeImageType().convert(img);   /* (done: from here on it is only drawn) */
}

void Panel::paint(juce::Graphics &g)
{
    const float density = physScale(g);
    if (sharp.moving || (lastDensity > 0.0f && std::fabs(density - lastDensity) > 0.001f)) dfui::markMotion();
    lastDensity = density;
    const float full = dfui::bucket(juce::jlimit(0.5f, 3.0f, sharp.full(density)));
    if (bg.isNull() || (!dfui::inMotion() && std::fabs(full - bgScale) > 0.01f)) {
        bgScale = full;
        bg = makeBackground(full);
    }
    g.drawImage(bg, getLocalBounds().toFloat());
    /* the pattern page LEDs, two rows of four: the pages there are, the one shown, the one playing */
    const int pages = juce::jmax(1, (trackLength() + 15) / 16);
    const int now = proc.engine().stepNow[sel()].load();
    const int playPage = now >= 0 ? now / 16 : -1;
    for (int i = 0; i < 8; ++i) {
        const auto r = juce::Rectangle<float>(10.0f, 10.0f).withCentre({L::LED_X[i % 4], L::LED_Y[i / 4]});
        const bool on = i == stepPage || i == playPage;
        const bool has = i < pages;
        g.setColour(juce::Colour(0xff1a0c08));
        g.fillEllipse(r.expanded(1.2f));
        const juce::Colour GLOW = glitch::col(i);
        if (on) { g.setColour(GLOW.withAlpha(0.25f)); g.fillEllipse(r.expanded(3.5f)); }
        g.setColour(on ? GLOW : (has ? GLOW.withMultipliedBrightness(0.45f) : GLOW.withMultipliedBrightness(0.12f)));
        g.fillEllipse(r);
    }
}

juce::AudioProcessorParameter *Panel::tipParam(juce::Component &c, juce::String &lbl)
{
    if (auto *k = dynamic_cast<Knob *>(&c)) return k->param;
    if (auto *e = dynamic_cast<Encoder *>(&c)) {
        const auto s = e->panel.slot(e->k);
        lbl = s.name;
        return s.param >= 0 ? e->panel.proc.param(s.param) : nullptr;
    }
    if (auto *k = dynamic_cast<Key *>(&c)) lbl = k->tip;
    if (dynamic_cast<StepKey *>(&c) != nullptr) lbl = "STEPS LONG PRESS";
    return nullptr;
}

std::vector<juce::String> Panel::overlaps() const
{
    std::vector<juce::String> out;
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> r;
    for (auto *c : getChildren()) {
        const auto ctr = c->getBounds().toFloat().getCentre();
        if (auto *k = dynamic_cast<Key *>(c)) r.push_back({juce::Rectangle<float>(k->w, k->h).withCentre(ctr), "key " + k->legend});
        else if (auto *s = dynamic_cast<StepKey *>(c)) r.push_back({juce::Rectangle<float>(s->w, s->h).withCentre(ctr), "step " + s->num});
        else if (auto *e = dynamic_cast<Encoder *>(c)) r.push_back({juce::Rectangle<float>(e->d, e->d).withCentre(ctr), "encoder"});
        else if (auto *n = dynamic_cast<Knob *>(c)) r.push_back({juce::Rectangle<float>(n->d, n->d).withCentre(ctr), "knob"});
    }
    r.push_back({L::SCREEN.expanded(4.0f), "screen"});
    for (size_t i = 0; i < r.size(); ++i)
        for (size_t j = i + 1; j < r.size(); ++j)
            if (r[i].first.expanded(3.0f).intersects(r[j].first))
                out.push_back(r[i].second + " / " + r[j].second);
    for (auto &x : r)
        if (!juce::Rectangle<float>(14.0f, 14.0f, (float)W - 28.0f, (float)H - 28.0f).contains(x.first))
            out.push_back(x.second + " off the panel");
    return out;
}
} // namespace dgui
