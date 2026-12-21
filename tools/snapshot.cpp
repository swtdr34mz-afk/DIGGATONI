/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* The editor without a window, as a PNG, and the panel's checks (no two parts on top of each other, open / close):
 *   DiggatoniShot out.png [scale] [crop x y w h] */
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"
#include <cstdio>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String out = argc > 1 ? argv[1] : "panel.png";
    const float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    int fails = 0;
    auto proc = std::make_unique<DgProcessor>();
    proc->prepareToPlay(48000.0, 512);
    /* a pattern on track 1 so the trig keys show something, the sequencer a few steps in */
    auto &e = proc->engine();
    for (int i : {0, 4, 8, 10, 12})
        e.pat[0].t[0].s[i].type = td::TRIG_NOTE;
    e.pat[0].t[0].s[6].type = td::TRIG_LOCK;
    e.pat[0].t[0].s[8].setLock(td::TP_V0 + td::VP_F_FRQ, 0.3f);
    {
        juce::AudioBuffer<float> b(2, 512);
        juce::MidiBuffer m;
        proc->ownPlay.store(true);
        for (int i = 0; i < 200; ++i)
            proc->processBlock(b, m);
        proc->ownPlay.store(false);
        for (int i = 0; i < 2; ++i)
            proc->processBlock(b, m);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc->createEditor());
    auto *dg = dynamic_cast<DgEditor *>(ed.get());
    ed->setSize((int)(dgui::Panel::W * scale), (int)((dgui::Panel::H + dgui::Bar::H) * scale));
    dg->getPanel().poll();
    for (auto &o : dg->getPanel().overlaps()) {
        std::printf("overlap: %s\n", o.toRawUTF8());
        ++fails;
    }
    std::printf("overlaps: %s\n", fails ? "FAILED" : "passed");
    juce::Image img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
    if (argc > 7) {
        const auto r = juce::Rectangle<int>(std::atoi(argv[3]), std::atoi(argv[4]), std::atoi(argv[5]), std::atoi(argv[6]));
        img = img.getClippedImage(r);
    }
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%d x %d)\n", out.toRawUTF8(), img.getWidth(), img.getHeight());
    ed.reset();
    proc.reset();
    std::printf("closed: passed\n");
    return fails ? 1 : 0;
}
