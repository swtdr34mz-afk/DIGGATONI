/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* The window: the bar on top (the name, PLAY's state, the size A- / A+, Ko-fi) and the panel (ui/Panel.h) under it,
 * scaled to the window's width; the window keeps its shape. Its size is kept with the project, and a new instance
 * opens at the size last used, never larger than the screen. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "ui/Panel.h"
#include "ui/Sound.h"
#include "ui/Seq.h"
#include "../common/SwtdKofi.h"
#include "../common/SwtdHelp.h"
#include "TipsText.h"
#include "../common/SwtdPicture.h"

namespace dgui
{
class Bar : public juce::Component
{
public:
    static constexpr int H = 46;
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    std::function<void(float)> onSize;
    std::function<void()> onView;
    std::function<void(int)> onPreset;         /* 0 back, 1 the list, 2 next, 3 SAVE, 4 KIT */
    int view = 0;                              /* 0 PANEL, 1 SOUND, 2 SEQ */
    juce::String preset;                       /* "T01  SIGNATURE PAD" */
    juce::Rectangle<float> box(int b) const;   /* 0 A-, 1 A+, 2 SOUND / PANEL, 3 SEQ / PANEL, 4 <, 5 the name, 6 >, 7 SAVE, 8 KIT */
};
} // namespace dgui

class DgEditor : public juce::AudioProcessorEditor
{
public:
    explicit DgEditor(DgProcessor &);
    ~DgEditor() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0b0a0a)); }
    void resized() override;
    dgui::Panel &getPanel() { return panel; }
    dgui::Sound &getSound() { return sound; }

private:
    DgProcessor &proc;
    juce::SharedResourcePointer<dgui::Shared> shared;   /* (the fonts: alive as long as the window) */
    dgui::Bar bar;
    juce::Component holder;
    dgui::Panel panel;
    dgui::Sound sound;
    dgui::Seq seqView;
    std::unique_ptr<szoom::Driver> zoom;
    swtd::KofiButton kofi;
    swtd::HelpButton help{"diggatoni"};
    swtd::Tips tips{this, "diggatoni", kTips};
    bool sized = false;
    int shownTrack = -1;
    void presetAction(int a);
    void presetStep(int dir);
    void presetReload();
    void kitMenu();
    void presetLabel();
    struct Ticker : juce::Timer {
        std::function<void()> f;
        void timerCallback() override { f(); }
    } ticker;
    std::unique_ptr<juce::Component> welcomeCard;
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
};
