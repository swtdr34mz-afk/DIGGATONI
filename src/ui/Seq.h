/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* The SEQ view: all sixteen tracks at once, for a mouse in a DAW.
 *  - each track a row of the shown 16 steps: a trig's height is its velocity, a trigless lock a thin bar, locks a dot,
 *    accent and slide marked, the running step lit, steps past the track's length dimmed
 *  - click a step: trig on/off, then drag up/down: its velocity; right click: accent, slide, trigless lock, clear
 *  - the track's name: select it (double click: hear it); right click: length, copy, paste, clear; M: mute
 *  - on top: the four pages of 16 and the sixteen patterns. */
#pragma once
#include "../PluginProcessor.h"

namespace dgui
{
class Seq : public juce::Component, private juce::Timer
{
public:
    explicit Seq(DgProcessor &p);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override { drag = {}; }
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    bool keyPressed(const juce::KeyPress &k) override;
    void visibilityChanged() override { if (isVisible()) { startTimerHz(30); timerCallback(); } else stopTimer(); }
    std::function<bool(const juce::KeyPress &)> onKey;

private:
    DgProcessor &proc;
    int page = 0;
    enum Hit { H_NONE, H_STEP, H_NAME, H_MUTE, H_PAGE, H_PAT };
    struct Where { Hit what = H_NONE; int a = -1, b = -1; };
    Where at(juce::Point<float> p) const;
    Where drag;
    float dragY = 0.0f;
    int dragVel = 100;
    bool clip = false;
    td::TrackSeq copied;
    td::TrackSeq &seq(int t);
    int defVel(int t) const;
    void stepMenu(int t, int s);
    void trackMenu(int t);
    double sum = 0.0;
    int tick = 0;
    void timerCallback() override;
};
} // namespace dgui
