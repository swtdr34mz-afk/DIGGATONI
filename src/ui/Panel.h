/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* The panel, 1290 x 1056 units (the hardware's 215 x 176 mm), drawn as the real thing (Render.h, from HERZRASEN): matte black powder-coated steel,
 * the pixel display behind its glass, eight data encoders, black rubber keys, sixteen trig keys whose numbers glow
 * tomato orange. The static parts are one picture, made again only when the size changes; the controls are components.
 *
 * The workflow: the PAGE keys (TRIG SYN FLTR AMP FX MOD; SYN, FLTR and MOD step through their pages, FUNC + FX the
 * send effects, FUNC + MOD the compressor) choose what the eight encoders do for the selected track. A trig key
 * clicked: a trig on or off; held (a right click or a long press latches it): the encoders write parameter locks for
 * it. TRK + a trig key selects a track, KEYB makes the trig keys a keyboard, MUTE mutes tracks with them. FUNC and
 * the mode keys latch (or hold Shift). */
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../PluginProcessor.h"
#include "../SectionZoom.h"
#include "Render.h"

namespace dgui
{
class Panel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1290, H = 1056;   /* (215 x 176: the hardware's shape) */
    explicit Panel(DgProcessor &);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    bool keyPressed(const juce::KeyPress &k) override;
    void poll();
    std::vector<szoom::Section> zoomSections() const { return {}; }
    szoom::Sharp sharp;
    static juce::AudioProcessorParameter *tipParam(juce::Component &c, juce::String &label);
    std::vector<juce::String> overlaps() const;   /* (the snapshot's check: no two parts on top of each other) */

    struct Knob;
    struct Encoder;
    struct Key;
    struct StepKey;
    struct Display;
    enum Page { P_TRIG, P_SYN1, P_SYN2, P_SYN3, P_SYN4, P_FLTR1, P_FLTR2, P_AMP, P_FX, P_MOD1, P_MOD2, P_MOD3, P_DLY, P_REV, P_CHR, P_CMP, P_ARP, P_AOF1, P_AOF2, NPAGE };
    enum Mode { M_GRID, M_TRK, M_MUTE, M_KEYB, M_PTN, M_SONG };
    Page page = P_SYN1;
    Mode mode = M_GRID;
    bool funcLatch = false, rtrg = false;
    double tapLast = 0.0;
    float stepAcc[8] = {};
    int stepPage = 0, heldStep = -1, octave = 0;
    struct Slot {
        juce::String name;
        int param = -1;      /* a host parameter (index), -1 none */
        int tp = -1;         /* its TrackParam (a track's), for the locks */
        int step = 0;        /* a setting of the held step (StepSet), 0 none */
    };
    enum StepSet { ST_NONE, ST_NOTE, ST_VEL, ST_LEN, ST_SLIDE, ST_COND, ST_RTRG, ST_RLEN, ST_RVEL };
    Slot slot(int k) const;
    int synPages() const;   /* the SYN pages the track's machine has */
    juce::uint32 pageDownAt = 0;
    juce::String slotValue(int k) const;
    bool slotLocked(int k) const;
    void nextStepPage();
    bool press(const juce::String &tip, int icon, const juce::ModifierKeys &m = {}, bool release = true);   /* (the manual's test: a key by its name or icon) */
    bool releaseKey(const juce::String &tip);
    void turn(int k, float delta, bool fine, bool all);
    void resetSlot(int k);
    void stepClick(int i, const juce::ModifierKeys &m, bool longPress);
    void stepUp(int i);
    void paintLocks(int stepKey);
    juce::String pageName() const;
    void pageKey(int i, const juce::ModifierKeys &m);
    void transport(int k, const juce::ModifierKeys &m);
    void arrow(int dir, const juce::ModifierKeys &m = {});
    void chooseMachine(bool filter);
    void sequencerSetup();
    std::function<void(int)> onSound;   /* the editor's: 0 the list, 1 SAVE, 2 reload */
    void message(const juce::String &a, const juce::String &b = {});
    bool func(const juce::ModifierKeys &m) const { return funcLatch || m.isShiftDown(); }
    bool arpOnSel() const;
    int sel() const { return proc.selTrack.load(); }
    int trackLength() const;
    td::Step *heldStepPtr();
    DgProcessor &proc;
    juce::String msgA, msgB;
    juce::uint32 msgUntil = 0;
    int turnSlot = -1;              /* (the screen shows this slot's value instead of its picture a moment) */
    juce::uint32 turnUntil = 0;
    int lastTouched = -1;
    juce::uint32 lastTouchAt = 0;
    std::vector<StepKey *> steps;
    td::TrackSeq clipTrack;
    bool clipT = false;
    int keyNote[16] = {};            /* KEYB: the note each held trig key plays */
    int ptnPick[64] = {}, ptnPicks = 0;   /* PTN: the patterns picked since PTN was pressed (more than one: a chain) */

private:
    juce::SharedResourcePointer<dfui::Workers> workers;
    juce::Image bg;
    float bgScale = 0.0f, lastDensity = 0.0f;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Encoder *> encoders;
    std::vector<Key *> keys;
    std::vector<Knob *> knobs;
    Display *display = nullptr;
    void build();
    juce::Image makeBackground(float sc);
    void timerCallback() override { poll(); }
    template <typename T, typename... A> T *add(A &&...a)
    {
        auto p = std::make_unique<T>(std::forward<A>(a)...);
        T *raw = p.get();
        addAndMakeVisible(*raw);
        parts.push_back(std::move(p));
        return raw;
    }
};

struct Shared {
    Shared();
    juce::Typeface::Ptr semi, bold;
};
juce::Font font(float size, bool bold = false);
} // namespace dgui
