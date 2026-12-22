/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* DIGGATONI as a plugin (VST3, AU on the Mac, LV2 on Linux) and a standalone app: the engine (dsp/Engine.h), its
 * parameters for the host, the sixteen patterns, MIDI in (channel n plays track n), the host's transport or its own,
 * the project's state. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>
#include "Engine.h"

class DgProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    DgProcessor();
    ~DgProcessor() override { stopTimer(); }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "DIGGATONI"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Init"; }
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &) override;
    void setStateInformation(const void *, int) override;

    td::Engine &engine() { return *eng; }
    juce::AudioParameterFloat *param(int i) { return ps[(size_t)i]; }
    /* the own transport (standalone, or the host stopped): PLAY on the panel */
    std::atomic<bool> ownPlay{false};
    std::atomic<bool> hostPlaying{false};
    /* a note from the panel (the message thread): played in the next block */
    void audition(int track, int note) { auditionReq.store(track * 128 + note + 1); }
    /* a note on / off from the panel's keyboard (the message thread), played in the next block */
    void noteFromPanel(int track, int note, bool on)
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite(1, s1, n1, s2, n2);
        if (n1 > 0)
            fifoBuf[(size_t)s1] = (on ? 1 : 0) | (track << 1) | (note << 8);
        fifo.finishedWrite(n1);
    }
    std::atomic<int> selTrack{0};
    std::atomic<float> bpmNow{120.0f};
    std::atomic<bool> ownTempo{false};   /* TAP or TEMPO was used: its own tempo while the DAW stands still */
    std::atomic<float> uiScale{1.0f};
    std::atomic<bool> uiScaleSet{false};
    std::atomic<int> uiView{0};
    juce::String presetName[td::NTR];   /* (the GUI's: each track's sound's name) */    /* the view the window last showed: 0 PANEL, 1 SOUND, 2 SEQ */

    /* KITS: the sounds of all sixteen tracks and the effects. As on the Digitone, every pattern keeps its kit:
       changing pattern keeps the tweaks in the old pattern's kit and loads the new one's (a pattern without one
       takes the sounds playing). PERFORM KIT: neither - the sounds stay as they are across patterns. */
    static const std::vector<int> &kitParams();          /* the host parameters a kit holds */
    std::vector<float> kitVals[td::NPAT];
    std::atomic<bool> kitHas[td::NPAT];
    std::atomic<bool> perform{false};
    juce::String kitName{"INIT KIT"};                      /* (the GUI's: the kit loaded last) */
    /* a kit onto every track and the effects now (the message thread): from a file's values, by host id */
    void applyKit(const std::function<float(int param, float def)> &value);
    std::unique_ptr<juce::XmlElement> kitXml(const juce::String &name);
    void pump() { timerCallback(); }   /* (the tests': the message thread's work at once) */

    /* a sound loaded with its own SYN knobs: its machine is not new (its knobs stay as loaded) */
    void keepSyn(int t) { lastMach[t] = td::choiceIndex(ps[(size_t)td::pidx(t, td::TP_MACH)]->get(), td::NMACH); }

private:
    std::unique_ptr<td::Engine> eng = std::make_unique<td::Engine>();
    std::vector<juce::AudioParameterFloat *> ps;
    double sr = 48000.0, ownPpq = 0.0;
    double hostCount = 0.0;   /* the position while the host tells none */
    bool hostWas = false;
    bool ownWas = false;
    std::atomic<int> auditionReq{0};
    juce::AbstractFifo fifo{64};
    std::array<int, 64> fifoBuf{};
    int auditionOff[td::NTR] = {};    /* (samples left of an audition note, its note) */
    int auditionNote[td::NTR] = {};
    int lastMach[td::NTR];
    int lastPat = 0, forcePat = -1;                       /* (the audio thread's: a kit loaded at a pattern change) */
    std::atomic<int> kitToHost{-1};                       /* (that kit, for the message thread to give the host) */
    std::atomic<bool> kitGiven{false};
    void timerCallback() override;    /* a new machine: its SYN knobs to that machine's INIT */
};
