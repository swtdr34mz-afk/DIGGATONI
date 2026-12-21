/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
#include "PluginEditor.h"
#include "WindowSize.h"
#include "../common/SwtdHelp.h"

namespace dgui
{
juce::Rectangle<float> Bar::box(int b) const { return {(float)Panel::W - (b == 0 ? 112.0f : 58.0f), 7.0f, 46.0f, (float)H - 14.0f}; }

void Bar::paint(juce::Graphics &g)
{
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2a2220), 0, 0, juce::Colour(0xff141010), 0, (float)H, false));
    g.fillRect(0.0f, 0.0f, (float)Panel::W, (float)H);
    g.setColour(juce::Colour(0xff080606));
    g.fillRect(0.0f, (float)H - 2.0f, (float)Panel::W, 2.0f);
    g.setColour(juce::Colour(0xffff8a4c));
    g.setFont(font(19.0f, true));
    g.drawText("DIGGATONI", juce::Rectangle<float>(18.0f, 0.0f, 300.0f, (float)H), juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff9a8e80));
    g.setFont(font(13.0f, false));
    g.drawFittedText("right-click a trig key: lock it  /  TRK + trig key: a track  /  MIDI channel n = track n",
                     juce::Rectangle<float>(160.0f, 0.0f, 760.0f, (float)H).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour(juce::Colour(0xffd8cfc2));
    g.setFont(font(15.0f, true));
    g.drawText("SIZE", juce::Rectangle<float>((float)Panel::W - 190.0f, 0, 66, (float)H), juce::Justification::centredRight);
    for (int b = 0; b < 2; ++b) {
        auto r = box(b);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3530), r.getX(), r.getY(), juce::Colour(0xff26221e), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(juce::Colour(0xff0c0b0a));
        g.drawRoundedRectangle(r, 5.0f, 1.2f);
        g.setColour(juce::Colour(0xffeae2d2));
        g.setFont(font(17.0f, true));
        g.drawText(b == 0 ? "A-" : "A+", r, juce::Justification::centred);
    }
}

void Bar::mouseDown(const juce::MouseEvent &e)
{
    const auto p = e.position;
    for (int b = 0; b < 2; ++b)
        if (box(b).contains(p) && onSize)
            onSize(b == 0 ? -0.1f : 0.1f);
}
} // namespace dgui

DgEditor::DgEditor(DgProcessor &p) : AudioProcessorEditor(p), proc(p), panel(p)
{
    addAndMakeVisible(bar);
    addAndMakeVisible(holder);
    holder.addAndMakeVisible(panel);
    addAndMakeVisible(kofi);
    zoom = std::make_unique<szoom::Driver>(holder, panel, (float)dgui::Panel::W, (float)dgui::Panel::H, juce::Colour(0xffff6a2c),
                                           juce::Colour(0xff0b0a0a), &panel.sharp);
    zoom->setSections(panel.zoomSections());
    const double W = dgui::Panel::W, H = dgui::Panel::H + dgui::Bar::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    const double fit = juce::jlimit(0.4, 2.0, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    const double kept = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet.load();
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * fit), (int)(H * fit));
    if (auto *c = getConstrainer())
        c->setFixedAspectRatio(W / H);
    /* the first time: at most 100 %, at most ~70 % of the screen (hosts add their own frame) */
    double s = keptSet ? kept : winsize::last(juce::jmin(1.0, fit * 0.72));
    s = juce::jlimit(0.4, fit, s);
    bar.onSize = [this, fit](float d) {
        const double sc = juce::jlimit(0.4, fit, (double)getWidth() / dgui::Panel::W + d);
        setSize((int)std::lround(dgui::Panel::W * sc), (int)std::lround((dgui::Panel::H + dgui::Bar::H) * sc));
    };
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    swtd::fitToScreen(*this);
}

DgEditor::~DgEditor() { winsize::remember((double)proc.uiScale.load()); }

void DgEditor::resized()
{
    const float s = (float)getWidth() / (float)dgui::Panel::W;
    const int bh = (int)std::lround(dgui::Bar::H * s);
    bar.setTransform(juce::AffineTransform::scale(s));
    bar.setBounds(0, 0, dgui::Panel::W, dgui::Bar::H);
    holder.setBounds(0, bh, getWidth(), juce::jmax(1, getHeight() - bh));
    panel.setBounds(0, 0, dgui::Panel::W, dgui::Panel::H);
    if (zoom)
        zoom->resized();
    /* Ko-fi: on the bar, between the hint and SIZE, as tall as the A- / A+ keys */
    kofi.setBounds(juce::Rectangle<float>(((float)dgui::Panel::W - 190.0f + 920.0f) * 0.5f * s - 15.0f * s, 8.0f * s, 30.0f * s, 30.0f * s).toNearestInt());   /* (mid-way between the hint and SIZE) */
    if (!sized)
        return;
    proc.uiScale.store(s);
    proc.uiScaleSet.store(true);
    winsize::remember((double)s);
}
