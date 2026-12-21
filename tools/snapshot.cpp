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
    if (std::getenv("DG_KITTEST")) {   /* the kits: each pattern keeps its sounds, PERFORM KIT keeps them across patterns */
        juce::AudioBuffer<float> b(2, 512);
        juce::MidiBuffer m;
        auto run = [&] {
            for (int i = 0; i < 4; ++i) proc->processBlock(b, m);
            proc->pump();
            for (int i = 0; i < 2; ++i) proc->processBlock(b, m);
        };
        auto &e = proc->engine();
        auto *frq = proc->param(td::pidx(0, td::TP_V0 + td::VP_F_FRQ));
        auto *mach = proc->param(td::pidx(0, td::TP_MACH));
        frq->setValueNotifyingHost(0.2f);
        run();
        e.queuePattern(1);   /* (stopped: at once) */
        run();
        frq->setValueNotifyingHost(0.7f);
        mach->setValueNotifyingHost(td::choiceValue(td::M_WAVETONE, td::NMACH));
        run();
        e.queuePattern(0);
        run();
        const bool back0 = std::abs(frq->get() - 0.2f) < 1e-4f && std::abs(e.getParam(td::pidx(0, td::TP_V0 + td::VP_F_FRQ)) - 0.2f) < 1e-4f &&
                           e.machineOf(0) != td::M_WAVETONE;
        e.queuePattern(1);
        run();
        const bool back1 = std::abs(frq->get() - 0.7f) < 1e-4f && e.machineOf(0) == td::M_WAVETONE;
        proc->perform.store(true);
        e.queuePattern(0);
        run();
        const bool stays = std::abs(frq->get() - 0.7f) < 1e-4f && e.machineOf(0) == td::M_WAVETONE;
        juce::MemoryBlock mb;
        proc->getStateInformation(mb);
        auto p2 = std::make_unique<DgProcessor>();
        p2->setStateInformation(mb.getData(), (int)mb.getSize());
        const bool saved = p2->kitHas[1].load() && p2->perform.load() &&
                           std::abs(p2->kitVals[1][(size_t)td::pidx(0, td::TP_V0 + td::VP_F_FRQ)] - 0.7f) < 1e-4f;
        std::printf("kits saved with the project %s\n", saved ? "ok" : "FAIL");
        std::printf("kits: pattern 1's own %s, back to pattern 2's %s, PERFORM keeps %s\n", back0 ? "ok" : "FAIL", back1 ? "ok" : "FAIL", stays ? "ok" : "FAIL");
        return back0 && back1 && stays && saved ? 0 : 1;
    }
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
    if (const char *m = std::getenv("DG_MACH")) {   /* (track 1 on this machine before the editor opens) */
        proc->param(td::pidx(0, td::TP_MACH))->setValueNotifyingHost(td::choiceValue(std::atoi(m), td::NMACH));
        juce::AudioBuffer<float> b(2, 512);
        juce::MidiBuffer mm;
        for (int i = 0; i < 4; ++i) proc->processBlock(b, mm);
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
