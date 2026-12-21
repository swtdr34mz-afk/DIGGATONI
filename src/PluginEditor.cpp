/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
#include "PluginEditor.h"

using namespace td;

namespace
{
const juce::Colour BG(0xff17181b), PLATE(0xff24262b), INK(0xffe8e2d6), DIM(0xff8a8d93), LIT(0xffff8a3d);
}

DgEditor::DgEditor(DgProcessor &p) : AudioProcessorEditor(p), proc(p)
{
    setSize(960, 400);
    playR = {24, 70, 96, 44};
    machR = {140, 70, 220, 44};
    for (int t = 0; t < NTR; ++t)
        trackR[t] = {24 + t * 57, 150, 50, 50};
    for (int i = 0; i < 16; ++i)
        stepR[i] = {24 + i * 57, 250, 50, 70};
    startTimerHz(30);
}

void DgEditor::paint(juce::Graphics &g)
{
    g.fillAll(BG);
    g.setColour(INK);
    g.setFont(juce::FontOptions(30.0f, juce::Font::bold));
    g.drawText("DIGGATONI", 24, 14, 400, 40, juce::Justification::centredLeft);
    g.setColour(DIM);
    g.setFont(juce::FontOptions(13.0f));
    g.drawText("test page - the panel is in the works", 24, 340, 600, 20, juce::Justification::centredLeft);
    g.drawText("MIDI channel n plays track n", 24, 360, 600, 20, juce::Justification::centredLeft);
    auto &e = proc.engine();
    const bool playing = proc.ownPlay.load() || proc.hostPlaying.load();
    g.setColour(playing ? LIT : PLATE);
    g.fillRoundedRectangle(playR.toFloat(), 6.0f);
    g.setColour(playing ? BG : INK);
    g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    g.drawText(playing ? "STOP" : "PLAY", playR, juce::Justification::centred);
    g.setColour(PLATE);
    g.fillRoundedRectangle(machR.toFloat(), 6.0f);
    g.setColour(INK);
    g.drawText(juce::String("T") + juce::String(track + 1) + "  " + MACH_NAME[e.machineOf(track)], machR, juce::Justification::centred);
    const uint32_t fl = e.flash.exchange(0);
    for (int t = 0; t < NTR; ++t) {
        const bool sel = t == track, hit = (fl >> t) & 1u;
        g.setColour(sel ? LIT.withAlpha(0.9f) : PLATE.brighter(hit ? 0.5f : 0.0f));
        g.fillRoundedRectangle(trackR[t].toFloat(), 5.0f);
        g.setColour(sel ? BG : INK);
        g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        g.drawText(juce::String(t + 1), trackR[t], juce::Justification::centred);
    }
    const auto &ts = e.pat[e.patIndex.load()].t[track];
    const int now = e.stepNow[track].load();
    for (int i = 0; i < 16; ++i) {
        const bool on = ts.s[i].type == TRIG_NOTE;
        g.setColour(on ? LIT : PLATE);
        g.fillRoundedRectangle(stepR[i].toFloat(), 5.0f);
        if (i == now) {
            g.setColour(INK);
            g.drawRoundedRectangle(stepR[i].toFloat().reduced(1.5f), 5.0f, 2.5f);
        }
        g.setColour(on ? BG : DIM);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(juce::String(i + 1), stepR[i], juce::Justification::centred);
    }
}

void DgEditor::mouseDown(const juce::MouseEvent &ev)
{
    const auto p = ev.getPosition();
    auto &e = proc.engine();
    if (playR.contains(p)) {
        proc.ownPlay.store(!proc.ownPlay.load());
    } else if (machR.contains(p)) {
        auto *mp = proc.param(pidx(track, TP_MACH));
        const int m = (e.machineOf(track) + 1) % NMACH;
        mp->beginChangeGesture();
        mp->setValueNotifyingHost(choiceValue(m, NMACH));
        mp->endChangeGesture();
    } else {
        for (int t = 0; t < NTR; ++t)
            if (trackR[t].contains(p)) {
                track = t;
                proc.audition(t, (int)std::lround(proc.param(pidx(t, TP_T_NOTE))->get() * 127.0f));
            }
        for (int i = 0; i < 16; ++i)
            if (stepR[i].contains(p)) {
                Step &s = e.pat[e.patIndex.load()].t[track].s[i];
                s.type = s.type == TRIG_NOTE ? TRIG_NONE : TRIG_NOTE;
            }
    }
    repaint();
}
