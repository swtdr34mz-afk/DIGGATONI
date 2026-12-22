/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* The SOUND and SEQ views' look (from HERZRASEN): an LCD behind glass, text in a 5x7 dot matrix, knobs as rings of lit
 * segments, frames with their title in the top line. */
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace dgui
{
namespace lcd
{
/* DEEP SEA (as the panel's lights): teal for the track's own, lime for what every track shares, blue-white lit,
   yellow for locks. (The names stay from the first look.) */
const juce::Colour OR(0xff3fdacf), SAND(0xff8aec3c), YEL(0xffffd84a), HOT(0xffaef4ff);
/* a knob as a ring of lit segments (the LCD skin's knob of PROBLEM 6): filled up to the value (from the middle when
 * bipolar), a glow round the lit ones, the dark ones faintly there; a short bar and a hub in the middle */
inline void segKnob(juce::Graphics &g, juce::Rectangle<float> k, float pos, float a0, float a1, bool bipolar, juce::Colour col, bool dead = false)
{
    using namespace juce;
    const auto c = k.getCentre();
    const float R = k.getWidth() * 0.5f * 0.96f, th = jmax(3.0f, R * 0.24f);
    const int n = jlimit(11, 21, (int)(R * 0.62f));
    auto fill = [&](const Path &p, bool on) {
        if (!on) { g.setColour(col.withAlpha(dead ? 0.05f : 0.09f)); g.fillPath(p); return; }
        g.setColour(col.withAlpha(0.14f));
        g.strokePath(p, PathStrokeType(4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(col.withAlpha(0.22f));
        g.strokePath(p, PathStrokeType(1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(col.withAlpha(0.95f));
        g.fillPath(p);
    };
    for (int i = 0; i < n; i++) {
        const float t0 = a0 + (a1 - a0) * (float)i / (float)n + 0.045f, t1 = a0 + (a1 - a0) * (float)(i + 1) / (float)n - 0.045f;
        Path p;
        p.addCentredArc(c.x, c.y, R, R, 0.0f, t0, t1, true);
        p.lineTo(c.getPointOnCircumference(R - th, t1));
        p.addCentredArc(c.x, c.y, R - th, R - th, 0.0f, t1, t0, false);
        p.closeSubPath();
        const float k0 = ((float)i + 0.5f) / (float)n;
        bool on = bipolar ? ((k0 - 0.5f) * (pos - 0.5f) >= 0.0f && std::abs(k0 - 0.5f) <= std::abs(pos - 0.5f) + 0.5f / (float)n * 0.5f)
                          : k0 <= pos + 0.5f / (float)n * 0.5f;
        if (bipolar && std::abs(pos - 0.5f) < 0.02f) on = std::abs(k0 - 0.5f) < 0.5f / (float)n + 1e-3f;
        fill(p, on && !dead);
    }
    if (dead) return;
    const float ang = a0 + pos * (a1 - a0);
    Path bar, hub;
    bar.addLineSegment(Line<float>(c.getPointOnCircumference(R * 0.22f, ang), c.getPointOnCircumference(R - th - jmax(2.0f, R * 0.12f), ang)), jmax(1.8f, R * 0.13f));
    hub.addEllipse(Rectangle<float>(R * 0.26f, R * 0.26f).withCentre(c));
    fill(bar, true);
    fill(hub, true);
}

inline const char *glyph(juce::juce_wchar ch)
{
    switch (juce::CharacterFunctions::toUpperCase(ch)) {
    case 'A': return "01110100011000111111100011000110001";
    case 'B': return "11110100011000111110100011000111110";
    case 'C': return "01110100011000010000100001000101110";
    case 'D': return "11110100011000110001100011000111110";
    case 'E': return "11111100001000011110100001000011111";
    case 'F': return "11111100001000011110100001000010000";
    case 'G': return "01110100011000010111100011000101111";
    case 'H': return "10001100011000111111100011000110001";
    case 'I': return "01110001000010000100001000010001110";
    case 'J': return "00111000100001000010000101001001100";
    case 'K': return "10001100101010011000101001001010001";
    case 'L': return "10000100001000010000100001000011111";
    case 'M': return "10001110111010110101100011000110001";
    case 'N': return "10001100011100110101100111000110001";
    case 'O': return "01110100011000110001100011000101110";
    case 'P': return "11110100011000111110100001000010000";
    case 'Q': return "01110100011000110001101011001001101";
    case 'R': return "11110100011000111110101001001010001";
    case 'S': return "01111100001000001110000010000111110";
    case 'T': return "11111001000010000100001000010000100";
    case 'U': return "10001100011000110001100011000101110";
    case 'V': return "10001100011000110001100010101000100";
    case 'W': return "10001100011000110101101011010101010";
    case 'X': return "10001100010101000100010101000110001";
    case 'Y': return "10001100010101000100001000010000100";
    case 'Z': return "11111000010001000100010001000011111";
    case '0': return "01110100011001110101110011000101110";
    case '1': return "00100011000010000100001000010001110";
    case '2': return "01110100010000100010001000100011111";
    case '3': return "11111000100010000010000011000101110";
    case '4': return "00010001100101010010111110001000010";
    case '5': return "11111100001111000001000011000101110";
    case '6': return "00110010001000011110100011000101110";
    case '7': return "11111000010001000100010000100001000";
    case '8': return "01110100011000101110100011000101110";
    case '9': return "01110100011000101111000010001001100";
    case '-': return "00000000000000011111000000000000000";
    case '+': return "00000001000010011111001000010000000";
    case '/': return "00001000010001000100010001000010000";
    case '&': return "01100100101010001000101011001001101";
    case '.': return "00000000000000000000000000110001100";
    case ',': return "00000000000000000000001100010001000";
    case ':': return "00000011000110000000011000110000000";
    case '#': return "01010010101111101010111110101001010";
    case '<': return "00010001000100010000010000010000010";
    case '>': return "01000001000001000001000100010001000";
    case '(': return "00010001000100001000010000010000010";
    case ')': return "01000001000001000010000100010001000";
    case '\'': return "00100001000100000000000000000000000";
    case '!': return "00100001000010000100001000000000100";
    case '?': return "01110100010000100010001000000000100";
    case '_': return "00000000000000000000000000000011111";
    case '*': return "00000001001010101110101010010000000";
    case '%': return "11000110010001000100010001001100011";
    case '=': return "00000000001111100000111110000000000";
    default: return "00000000000000000000000000000000000";
    }
}

/* the LCD look (PROBLEM 6's LCD skin): text in a 5x7 dot matrix, lit dots glowing, dark ones faintly there */
inline void dotText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float h, juce::Colour col,
             juce::Justification j = juce::Justification::centred, bool on = true)
{
    const float px = juce::jmax(0.9f, h / 8.2f);
    float w = (float)t.length() * 6.0f * px - px, sx = 1.0f;
    if (w > r.getWidth() && w > 0.0f) { sx = r.getWidth() / w; w = r.getWidth(); }
    const float hh = 7.0f * px;
    const float x = j.testFlags(juce::Justification::left) ? r.getX() : j.testFlags(juce::Justification::right) ? r.getRight() - w : r.getCentreX() - w * 0.5f;
    const float y = j.testFlags(juce::Justification::top) ? r.getY() : j.testFlags(juce::Justification::bottom) ? r.getBottom() - hh : r.getCentreY() - hh * 0.5f;
    juce::Path lit, off;
    const float dot = px * 0.86f;
    for (int i = 0; i < t.length(); i++) {
        const char *gl = glyph(t[i]);
        const float cx = x + (float)i * 6.0f * px * sx;
        for (int k = 0; k < 35; k++)
            (gl[k] == '1' ? lit : off).addRectangle(cx + (float)(k % 5) * px * sx, y + (float)(k / 5) * px, dot * sx, dot);
    }
    g.setColour(col.withAlpha(0.045f));
    g.fillPath(off);
    if (!on) { g.setColour(col.withAlpha(0.68f)); g.fillPath(lit); return; }
    g.setColour(col.withAlpha(0.16f));
    g.strokePath(lit, juce::PathStrokeType(2.2f));
    g.setColour(col.withAlpha(0.95f));
    g.fillPath(lit);
}
/* a lit outline (a frame, a box) with its glow */
inline void glowStroke(juce::Graphics &g, const juce::Path &p, juce::Colour col, float w)
{
    g.setColour(col.withAlpha(0.12f));
    g.strokePath(p, juce::PathStrokeType(w + 3.5f));
    g.setColour(col.withAlpha(0.9f));
    g.strokePath(p, juce::PathStrokeType(w));
}
/* a section's frame: its title in a gap of the top line */
inline void frame(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &title, juce::Colour col, float th = 11.0f)
{
    const float px = juce::jmax(0.9f, th / 8.2f), tw = (float)title.length() * 6.0f * px - px;
    const float gx0 = r.getX() + 14.0f, gx1 = gx0 + tw + 12.0f, cr = 5.0f;
    juce::Path p;
    p.startNewSubPath(gx1, r.getY());
    p.lineTo(r.getRight() - cr, r.getY());
    p.quadraticTo(r.getRight(), r.getY(), r.getRight(), r.getY() + cr);
    p.lineTo(r.getRight(), r.getBottom() - cr);
    p.quadraticTo(r.getRight(), r.getBottom(), r.getRight() - cr, r.getBottom());
    p.lineTo(r.getX() + cr, r.getBottom());
    p.quadraticTo(r.getX(), r.getBottom(), r.getX(), r.getBottom() - cr);
    p.lineTo(r.getX(), r.getY() + cr);
    p.quadraticTo(r.getX(), r.getY(), r.getX() + cr, r.getY());
    p.lineTo(gx0, r.getY());
    glowStroke(g, p, col, 1.4f);
    dotText(g, title, juce::Rectangle<float>(gx0 + 6.0f, r.getY() - th * 0.5f - 1.0f, tw + 2.0f, th + 2.0f), th, col, juce::Justification::centredLeft);
}

inline void glass(juce::Graphics &g, float w, float h)
{
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff101820), w * 0.5f, h * 0.45f, juce::Colour(0xff06090d), 0.0f, 0.0f, true));
    g.fillAll();
    juce::Path sheen;
    sheen.startNewSubPath(w * 0.66f, 0.0f); sheen.lineTo(w * 0.71f, 0.0f); sheen.lineTo(w * 0.56f, h); sheen.lineTo(w * 0.51f, h); sheen.closeSubPath();
    g.setColour(juce::Colours::white.withAlpha(0.018f));
    g.fillPath(sheen);
}
} // namespace lcd
} // namespace dgui
