/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* The SOUND view: one track's whole sound on one screen, no pages, no FUNC.
 *  - left: the sixteen tracks (click: select; double click: hear it)
 *  - on top: the track's steps of the shown 16 (click: trig on/off; right click: hold the step, then every knob of the
 *    track writes a parameter lock on it; ESC or right click again lets go)
 *  - the knobs in groups: SYN 1-4 (the machine's own; click the title: another machine), FILTER 1-2 (click the title:
 *    another filter), AMP, FX, LFO 1-3, and what every track shares: MASTER, DELAY, REVERB, CHORUS, COMPRESSOR
 *  - a knob: drag up/down (Shift: fine), double click: its default (or a lock away), the wheel works too. */
#pragma once
#include "../PluginProcessor.h"

namespace dgui
{
class Sound : public juce::Component, private juce::Timer
{
public:
    explicit Sound(DgProcessor &p);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    bool keyPressed(const juce::KeyPress &k) override;
    void visibilityChanged() override { if (isVisible()) { startTimerHz(15); timerCallback(); } else stopTimer(); }
    std::function<bool(const juce::KeyPress &)> onKey;

    struct Group { const char *name; std::vector<int> tps; bool global; float x, y, w; };
    static const std::vector<Group> &groups();
    /* (the snapshot tool: every knob's box and its group) */
    std::vector<juce::Rectangle<float>> boxes() const;

private:
    DgProcessor &proc;
    int page = 0, lockS = -1;
    enum Hit { H_NONE, H_TRACK, H_STEP, H_PAGE, H_KNOB, H_MACH, H_FMACH };
    struct Where { Hit what = H_NONE; int a = -1, b = -1; };
    Where at(juce::Point<float> p) const;
    Where drag;
    float dragY = 0.0f, dragVal = 0.0f;
    int track() const { return juce::jlimit(0, td::NTR - 1, proc.selTrack.load()); }
    int machine(int t) const;
    int paramOf(int g, int k) const;
    juce::Rectangle<float> knobR(int g, int k) const;
    juce::String knobName(int g, int k) const;
    td::TrackSeq &seq(int t);
    float shown(int pi);
    void setKnob(int pi, float v);
    void choose(bool filter);
    double sum = 0.0;
    int tick = 0;
    void timerCallback() override;
};
} // namespace dgui
