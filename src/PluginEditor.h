/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* A plain test page until the real panel comes: PLAY, the sixteen tracks (click: select and hear it), the sixteen
 * steps of the selected track (click: a trig on / off), its machine. Everything else through the host's controls. */
#pragma once
#include "PluginProcessor.h"

class DgEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DgEditor(DgProcessor &p);
    ~DgEditor() override { stopTimer(); }
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;

private:
    DgProcessor &proc;
    int track = 0;
    juce::Rectangle<int> playR, trackR[td::NTR], stepR[16], machR;
    void timerCallback() override { repaint(); }
};
