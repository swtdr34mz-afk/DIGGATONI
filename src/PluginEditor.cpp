/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
#include "PluginEditor.h"
#include "WindowSize.h"
#include "../common/SwtdHelp.h"

namespace dgui
{
juce::Rectangle<float> Bar::box(int b) const
{
    if (b >= 2) return {650.0f + (float)(b - 2) * 104.0f, 7.0f, 96.0f, (float)H - 14.0f};   /* the views */
    return {(float)Panel::W - (b == 0 ? 112.0f : 58.0f), 7.0f, 46.0f, (float)H - 14.0f};
}

void Bar::paint(juce::Graphics &g)
{
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2a2220), 0, 0, juce::Colour(0xff141010), 0, (float)H, false));
    g.fillRect(0.0f, 0.0f, (float)Panel::W, (float)H);
    g.setColour(juce::Colour(0xff080606));
    g.fillRect(0.0f, (float)H - 2.0f, (float)Panel::W, 2.0f);
    g.setColour(juce::Colour(0xff3fdacf));
    g.setFont(font(19.0f, true));
    g.drawText("DIGGATONI", juce::Rectangle<float>(18.0f, 0.0f, 300.0f, (float)H), juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff9a8e80));
    g.setFont(font(13.0f, false));
    g.drawFittedText(view == 1 ? "right-click a step: lock it  /  click a title: another machine" : view == 2 ? "click: trig  /  drag: velocity  /  right-click: more" : "right-click a trig key: lock it  /  MIDI channel n = track n",
                     juce::Rectangle<float>(160.0f, 0.0f, 470.0f, (float)H).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour(juce::Colour(0xffd8cfc2));
    g.setFont(font(15.0f, true));
    g.drawText("SIZE", juce::Rectangle<float>((float)Panel::W - 190.0f, 0, 66, (float)H), juce::Justification::centredRight);
    for (int b = 0; b < 4; ++b) {
        auto r = box(b);
        const bool lit = (b == 2 && view == 1) || (b == 3 && view == 2);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3530), r.getX(), r.getY(), juce::Colour(0xff26221e), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(juce::Colour(0xff0c0b0a));
        g.drawRoundedRectangle(r, 5.0f, 1.2f);
        g.setColour(juce::Colour(0xffeae2d2));
        if (lit) {
            g.setColour(juce::Colour(0xff3fdacf).withAlpha(0.85f));
            g.drawRoundedRectangle(r.reduced(1.0f), 5.0f, 1.6f);
        }
        g.setColour(lit ? juce::Colour(0xffaef4ff) : juce::Colour(0xffeae2d2));
        g.setFont(font(b >= 2 ? 15.0f : 17.0f, true));
        g.drawText(b == 0 ? "A-" : b == 1 ? "A+" : b == 2 ? (view == 1 ? "PANEL" : "SOUND") : (view == 2 ? "PANEL" : "SEQ"), r, juce::Justification::centred);
    }
}

void Bar::mouseDown(const juce::MouseEvent &e)
{
    const auto p = e.position;
    for (int b = 0; b < 2; ++b)
        if (box(b).contains(p) && onSize)
            onSize(b == 0 ? -0.1f : 0.1f);
    for (int b = 2; b < 4; ++b)
        if (box(b).contains(p)) {
            const int want = b - 1;
            view = view == want ? 0 : want;
            repaint();
            if (onView) onView();
        }
}
} // namespace dgui

DgEditor::DgEditor(DgProcessor &p) : AudioProcessorEditor(p), proc(p), panel(p), sound(p), seqView(p)
{
    addAndMakeVisible(bar);
    addAndMakeVisible(holder);
    holder.addAndMakeVisible(panel);
    holder.addChildComponent(sound);
    holder.addChildComponent(seqView);
    sound.onKey = [this](const juce::KeyPress &k) { return panel.keyPressed(k); };
    seqView.onKey = [this](const juce::KeyPress &k) { return panel.keyPressed(k); };
    bar.onView = [this] {
        sound.setVisible(bar.view == 1);
        seqView.setVisible(bar.view == 2);
        panel.setVisible(bar.view == 0);
        if (bar.view == 1) sound.grabKeyboardFocus(); else if (bar.view == 2) seqView.grabKeyboardFocus();
        proc.uiView.store(bar.view);   /* it opens again where it was left */
    };
    if (const char *v = std::getenv("DG_VIEW")) proc.uiView.store(juce::jlimit(0, 2, std::atoi(v)));   /* (the snapshot tool's) */
    if (const char *m = std::getenv("DG_MACH")) {   /* (the snapshot tool's: track 1 on this machine, RIFT on) */
        proc.param(td::gidx(td::G_OS))->setValueNotifyingHost(1.0f);
        const int mi = juce::jlimit(0, td::NMACH - 1, std::atoi(m));
        proc.param(td::pidx(0, td::TP_MACH))->setValueNotifyingHost(td::choiceValue(mi, td::NMACH));
        for (int k = 0; k < 32; ++k) proc.param(td::pidx(0, td::TP_SYN0 + k))->setValueNotifyingHost(td::SYN_DEF[mi][k]);
    }
    if (proc.uiView.load() != 0) { bar.view = juce::jlimit(0, 2, proc.uiView.load()); bar.onView(); }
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
    for (auto *v : {(juce::Component *)&sound, (juce::Component *)&seqView}) {
        v->setBounds(0, 0, dgui::Panel::W, dgui::Panel::H);
        v->setTransform(panel.getTransform());
    }
    /* Ko-fi: on the bar, between the hint and SIZE, as tall as the A- / A+ keys */
    kofi.setBounds(juce::Rectangle<float>(((float)dgui::Panel::W - 190.0f + 858.0f) * 0.5f * s - 15.0f * s, 8.0f * s, 30.0f * s, 30.0f * s).toNearestInt());   /* (mid-way between the hint and SIZE) */
    if (!sized)
        return;
    proc.uiScale.store(s);
    proc.uiScaleSet.store(true);
    winsize::remember((double)s);
}
