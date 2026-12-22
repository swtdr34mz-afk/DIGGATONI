/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
/* The editor without a window, as a PNG, and the panel's checks (no two parts on top of each other, open / close):
 *   DiggatoniShot out.png [scale] [crop x y w h] */
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"
#include "../src/Presets.h"
#include "../src/TipsText.h"
#include "../src/WindowSize.h"
#include <cstdio>
#include <functional>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String out = argc > 1 ? argv[1] : "panel.png";
    const float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    int fails = 0;
    auto proc = std::make_unique<DgProcessor>();
    proc->prepareToPlay(48000.0, 512);
    if (std::getenv("DG_MANUALTEST")) {   /* the manual, line by line, on the real panel */
        using namespace td;
        using P = dgui::Panel;
        std::unique_ptr<juce::AudioProcessorEditor> ed(proc->createEditor());
        auto &p = dynamic_cast<DgEditor *>(ed.get())->getPanel();
        auto &e = proc->engine();
        juce::AudioBuffer<float> b(2, 512);
        juce::MidiBuffer m;
        const juce::ModifierKeys none, shift(juce::ModifierKeys::shiftModifier), right(juce::ModifierKeys::rightButtonModifier);
        int bad = 0, all = 0;
        auto ok = [&](bool good, const char *what) { ++all; if (!good) ++bad, std::printf("FAIL  %s\n", what); };
        auto run = [&](int n) { float pk = 0; for (int i = 0; i < n; ++i) { proc->processBlock(b, m); m.clear(); pk = std::max(pk, b.getMagnitude(0, 512)); } proc->pump(); p.poll(); return pk; };
        auto track = [&]() -> TrackSeq & { return e.pat[e.patIndex.load()].t[p.sel()]; };
        auto key = [&](const char *k, const juce::ModifierKeys &md = {}) { ok(p.press(k, -1, md), k); };
        auto icon = [&](int i, const juce::ModifierKeys &md = {}) { ok(p.press({}, i, md), "a key by its icon"); };
        run(4);
        /* trig keys */
        p.stepClick(0, none, false); ok(track().s[0].type == TRIG_NOTE, "click: a trig on");
        p.stepClick(0, none, false); ok(track().s[0].type == TRIG_NONE, "click: and off");
        p.stepClick(0, none, false); p.stepClick(0, shift, false); ok(track().s[0].accent == 1, "FUNC + click: an accent");
        key("FUNC"); p.stepClick(0, none, false); ok(track().s[0].accent == 0 && !p.funcLatch, "FUNC latched: once");
        /* TRK, MUTE */
        key("TRK"); p.stepClick(4, none, false); ok(p.sel() == 4, "TRK: a trig key picks the track");
        key("TRK", shift); p.stepClick(4, none, false); ok(e.muteMask.load() == 16u, "FUNC + TRK: mutes"); p.stepClick(4, none, false); key("NO"); ok(p.mode == P::M_GRID, "NO: back to the steps");
        /* pages */
        key("TRIG"); ok(p.page == P::P_TRIG && p.slot(0).name == "NOTE" && p.slot(6).param == pidx(4, TP_POLY), "TRIG page");
        for (int mc = 0; mc < NMACH; ++mc) {
            proc->param(pidx(4, TP_MACH))->setValueNotifyingHost(choiceValue(mc, NMACH)); run(3);
            key("TRIG");
            int seen = 0; bool empty = false;
            for (int i = 0; i < p.synPages(); ++i) { key("SYN"); if ((int)p.page == P::P_SYN1 + i) ++seen; bool any = false; for (int k = 0; k < 8; ++k) any = any || p.slot(k).param >= 0; empty = empty || !any; }
            ok(seen == p.synPages() && !empty, "SYN: through the machine's pages, none empty");
            key("SYN"); ok(p.page == P::P_SYN1, "SYN: and back to the first");
        }
        proc->param(pidx(4, TP_MACH))->setValueNotifyingHost(choiceValue(M_FMTONE, NMACH)); run(3);
        key("FLTR"); ok(p.page == P::P_FLTR1, "FLTR"); key("FLTR"); ok(p.page == P::P_FLTR2 && p.slot(0).param == pidx(4, TP_V0 + VP_F_DEL), "FLTR again: delay, key track, base, width");
        key("AMP"); ok(p.page == P::P_AMP, "AMP"); key("FX"); ok(p.page == P::P_FX, "FX");
        key("FX", shift); ok(p.page == P::P_DLY, "FUNC + FX: DELAY"); key("FX", shift); ok(p.page == P::P_REV, "REVERB"); key("FX", shift); ok(p.page == P::P_CHR, "CHORUS");
        key("MOD"); key("MOD"); key("MOD"); ok(p.page == P::P_MOD3, "MOD: LFO 3"); key("MOD", shift); ok(p.page == P::P_CMP, "FUNC + MOD: the compressor");
        icon(13); ok(p.page == P::P_ARP, "ARP"); icon(13); ok(p.page == P::P_AOF1, "ARP again: the offsets");
        /* every encoder of every page turns its parameter, a double click brings the default */
        for (int pg = 0; pg < P::NPAGE; ++pg) {
            p.page = (P::Page)pg;
            for (int k = 0; k < 8; ++k) {
                const auto s = p.slot(k);
                if (s.param < 0 || s.tp == TP_MACH) continue;
                auto *q = proc->param(s.param);
                const float was = q->get(), d = was > 0.5f ? -60.0f : 60.0f;
                p.turn(k, d, false, false);
                const float now = q->get();
                p.resetSlot(k);
                if (now == was || std::fabs(q->get() - params()[(size_t)s.param].def) > 1e-4f) ok(false, ("encoder: " + s.name + " page " + juce::String(pg)).toRawUTF8()); else ok(true, "");
            }
        }
        {   /* fine */
            p.page = P::P_AMP; auto *q = proc->param(p.slot(7).param); const float a = q->get(); p.turn(7, -40, false, false); const float c = a - q->get(); q->setValueNotifyingHost(a); p.turn(7, -40, true, false);
            ok(a - q->get() < c * 0.5f && a - q->get() > 0, "fine moves"); p.resetSlot(7);
        }
        /* a held step: locks on every page, its own settings on TRIG */
        p.stepClick(3, none, true); ok(p.heldStep == 3, "long press: the step is held");
        p.page = P::P_FLTR1; { const float g = proc->param(p.slot(4).param)->get(); p.turn(4, -100, false, false); ok(p.slotLocked(4) && track().s[3].type == TRIG_LOCK && proc->param(p.slot(4).param)->get() == g, "a lock, the knob itself stays"); p.resetSlot(4); ok(!p.slotLocked(4), "double click: the lock away"); }
        p.page = P::P_TRIG; { const float n0 = proc->param(pidx(4, TP_T_NOTE))->get();
            p.turn(0, 40, false, false); p.turn(1, -40, false, false); p.turn(2, 40, false, false); p.turn(4, 400, false, false); p.turn(5, 20, false, false); p.turn(6, 30, false, false);
            const Step &x = track().s[3];
            ok(x.note != 255 && x.vel != 255 && x.len != 255 && proc->param(pidx(4, TP_T_NOTE))->get() == n0, "held step, TRIG page: its own note, velocity, length");
            ok(x.cond != C_NONE && p.slotValue(4) != "---", "held step: a condition"); ok(x.retrig && x.rtrLen > 4, "held step: a retrig");
            for (int k = 0; k < 8; ++k) p.resetSlot(k);
            ok(x.note == 255 && x.vel == 255 && x.cond == C_NONE && !x.retrig, "double click: the track's again"); }
        { const int was = (int)std::lround(proc->param(pidx(4, TP_T_NOTE))->get() * 127.0f); icon(8); ok(track().s[3].note == was + 1, "arrow up: the held step's note"); icon(11); ok(track().s[3].micro == 1, "arrow right: micro timing"); icon(14); ok(track().s[3].note == was + 2, "+: the held step's note"); }
        key("NO"); ok(p.heldStep < 0, "NO: lets go of the step");
        { auto *q = proc->param(pidx(4, TP_T_NOTE)); const float a = q->get(); icon(14); ok(q->get() > a, "+: transpose"); icon(15); ok(std::fabs(q->get() - a) < 1e-5f, "-: and back"); }
        run(60);
        /* YES, the keyboard */
        key("YES"); ok(run(6) > 0.01f, "YES: the track's note"); run(200);
        icon(12); ok(p.mode == P::M_KEYB, "KEYBOARD"); p.stepClick(5, none, false); ok(run(4) > 0.01f, "KEYBOARD: a note"); p.stepUp(5); run(200); ok(run(2) < 0.001f, "KEYBOARD: let go, it ends"); key("NO");
        /* length, pages */
        key("PAGE", shift); ok(track().length == 32, "FUNC + PAGE: the length"); key("PAGE"); ok(p.stepPage == 1, "PAGE: the next sixteen"); key("PAGE"); ok(p.stepPage == 0, "PAGE: around");
        icon(2); run(4); ok(proc->ownPlay.load(), "PLAY"); key("PAGE"); ok(p.stepPage == 1 && !e.fill.load(), "PAGE while it plays: the next sixteen");
        p.press("PAGE", -1, none, false); juce::Thread::sleep(300); p.poll(); ok(e.fill.load(), "PAGE held: FILL"); p.releaseKey("PAGE"); ok(!e.fill.load() && p.stepPage == 1, "let go: FILL ends");
        /* patterns, chain */
        key("PTN"); p.stepClick(1, none, false); ok(e.patIndex.load() == 0 && e.patNext.load() == 1, "PTN: waits for the end"); run(900); ok(e.patIndex.load() == 1, "PTN: then plays");
        key("PTN"); key("PTN"); p.stepClick(0, none, false); p.stepClick(2, none, false); ok(e.chainLen.load() == 2, "PTN: more than one, a chain"); key("NO");
        icon(3); run(4); ok(!proc->ownPlay.load(), "STOP");
        e.chainLen.store(0); e.queuePattern(0); run(4);
        /* song */
        key("SONG", shift); p.stepClick(0, none, false); p.stepClick(0, none, false); p.stepClick(1, none, false); ok(e.songLen.load() == 2 && e.song[0].reps == 2, "song edit: rows and repeats");
        key("NO"); ok(e.songLen.load() == 1, "song edit: NO takes the last away"); key("YES"); ok(e.songMode.load(), "song edit: YES plays it"); key("SONG", shift); key("SONG"); ok(!e.songMode.load(), "SONG: off");
        /* copy, clear, paste */
        const std::string t0 = patternText(e.pat[0]); icon(1, shift); icon(2, shift); ok(track().s[3].type == TRIG_NONE, "FUNC + PLAY: clear"); icon(3, shift); ok(patternText(e.pat[0]) == t0, "FUNC + STOP: paste");
        /* live recording: a note and a knob */
        icon(2, shift); icon(1); ok(e.recArm.load(), "REC"); icon(2); run(4); m.addEvent(juce::MidiMessage::noteOn(5, 62, 0.8f), 10); run(3); m.addEvent(juce::MidiMessage::noteOff(5, 62), 10); run(2);
        proc->param(pidx(4, TP_V0 + VP_F_FRQ))->setValueNotifyingHost(0.4f); run(6); { bool n = false, l = false; for (auto &x : track().s) n = n || (x.type == TRIG_NOTE && x.note == 62), l = l || x.hasLock(TP_V0 + VP_F_FRQ); ok(n, "live recording: the note"); ok(l, "live recording: the knob"); }
        icon(1); icon(3); run(300);
        /* tap, perform, one voice */
        icon(6); juce::Thread::sleep(500); icon(6); ok(std::fabs(30.0f + proc->param(gidx(G_TEMPO))->get() * 270.0f - 120.0f) < 6.0f, "TAP TEMPO");
        icon(17, shift); ok(proc->perform.load(), "FUNC + PRESET/KIT: PERFORM KIT"); icon(17, shift);
        key("VOICE"); ok(proc->param(pidx(4, TP_POLY))->get() < 0.5f, "VOICE: MONO"); key("VOICE");
        /* MIDI: channel n = track n, CC 74 around the knob */
        for (int c = 1; c <= 16; ++c) { e.flash.store(0); m.addEvent(juce::MidiMessage::noteOn(c, 60, 0.8f), 0); m.addEvent(juce::MidiMessage::noteOff(c, 60), 200); run(1); ok(e.flash.load() == 1u << (c - 1), "MIDI channel n plays track n"); }
        run(300);
        auto rms = [&](int cc) { proc->param(pidx(4, TP_MACH))->setValueNotifyingHost(choiceValue(M_SWARMER, NMACH)); proc->param(pidx(4, TP_V0 + VP_F_FRQ))->setValueNotifyingHost(0.5f); run(3); m.addEvent(juce::MidiMessage::controllerEvent(5, 74, cc), 0); m.addEvent(juce::MidiMessage::noteOn(5, 72, 0.8f), 1); run(30); const float r = b.getRMSLevel(0, 0, 512); m.addEvent(juce::MidiMessage::noteOff(5, 72), 0); run(300); return r; };
        const float lo = rms(10), mid = rms(64), hi = rms(120); ok(lo < mid * 0.8f && mid < hi && proc->param(pidx(4, TP_V0 + VP_F_FRQ))->get() == 0.5f, "CC 74: the cutoff around its knob");
        /* the project: saved and back */
        e.pat[3].t[2].s[7].type = TRIG_NOTE, e.pat[3].t[2].s[7].cond = C_AB, e.pat[3].t[2].s[7].condA = 2, e.pat[3].t[2].s[7].condB = 3, e.pat[3].t[2].s[7].retrig = 1, e.pat[3].t[2].s[7].rtrRate = 12;
        { juce::MemoryBlock mb; proc->getStateInformation(mb); auto p2 = std::make_unique<DgProcessor>(); p2->setStateInformation(mb.getData(), (int)mb.getSize()); bool same = true; for (int i = 0; i < NPAT; ++i) same = same && patternText(p2->engine().pat[i]) == patternText(e.pat[i]); ok(same, "the project keeps every pattern"); float dm = 0; for (int i = 0; i < (int)params().size(); ++i) dm = std::max(dm, std::fabs(p2->param(i)->get() - proc->param(i)->get())); ok(dm < 1e-5f, "the project keeps every knob"); }
        std::printf("the manual: %d checks, %d failed\n", all, bad);
        ed.reset();
        proc.reset();
        return bad ? 1 : 0;
    }
    if (std::getenv("DG_STANDARDTEST")) {   /* the measurable part of the plugin standard, on the real plugin (run with a fresh HOME) */
        using namespace td;
        int bad = 0;
        auto ok = [&](bool good, const juce::String &what) { std::printf("%s  %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); if (!good) ++bad; };
        juce::AudioBuffer<float> b(2, 512);
        juce::MidiBuffer m;
        auto run = [&](DgProcessor &p, int n) { float pk = 0; for (int i = 0; i < n; ++i) { p.processBlock(b, m); m.clear(); pk = juce::jmax(pk, b.getMagnitude(0, 512)); } return pk; };
        auto settle = [&](DgProcessor &p) { run(p, 4); p.pump(); run(p, 4); };
        const int N = numParams();
        auto differ = [&](const std::function<float(int)> &x, const std::function<float(int)> &y, float tol, int from, int to) {
            juce::StringArray d;
            for (int i = from; i < to; ++i)
                if (std::abs(x(i) - y(i)) > tol)
                    d.add(juce::String(params()[(size_t)i].id) + " " + juce::String(x(i), 3) + "/" + juce::String(y(i), 3));
            const int n = d.size();
            if (n > 6) d.removeRange(6, n - 6), d.add("... " + juce::String(n) + " in all");
            return d.joinIntoString(", ");
        };
        /* 1. a plugin just opened: every knob at its default, in the host's list and in the engine */
        settle(*proc);
        auto host = [&](int i) { return proc->param(i)->get(); };
        auto def = [](int i) { return params()[(size_t)i].def; };
        juce::String d = differ(host, def, 1e-4f, 0, N);
        ok(d.isEmpty(), "just opened: every knob at its default " + d);
        d = differ([&](int i) { return proc->engine().getParam(i); }, def, 1e-4f, 0, N);
        ok(d.isEmpty(), "just opened: the engine plays those same values " + d);
        /* 2. ... and those are INIT: loading INIT PATCH on an FM TONE track moves nothing */
        {
            const int t = 4, a = pidx(t, 0), z = a + NTP;
            std::vector<float> was((size_t)N);
            for (int i = 0; i < N; ++i) was[(size_t)i] = host(i);
            ok(choiceIndex(host(pidx(t, TP_MACH)), NMACH) == M_FMTONE, "track 5 starts on FM TONE");
            dgp::applyFactory(*proc, t, dgp::factory()[0]);
            settle(*proc);
            d = differ([&](int i) { return was[(size_t)i]; }, host, 1e-4f, a, z);
            ok(d.isEmpty(), "just opened = INIT PATCH " + d);
        }
        /* 3. silence and no load worth speaking of while nothing plays */
        {
            ok(run(*proc, 200) == 0.0f, "nothing played: silence");
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            run(*proc, 2000);
            const double pc = (juce::Time::getMillisecondCounterHiRes() - t0) / (2000.0 * 512.0 / 48.0) * 100.0;
            ok(pc < 3.0, "nothing played: " + juce::String(pc, 2) + " % of a core");
        }
        /* 4. every knob comes back with the project */
        {
            juce::Random r(7);
            for (int t = 0; t < NTR; ++t)
                proc->param(pidx(t, TP_MACH))->setValueNotifyingHost(choiceValue(t % NMACH, NMACH));
            settle(*proc);
            for (int i = 0; i < N; ++i)
                if (params()[(size_t)i].track < 0 || params()[(size_t)i].tp != TP_MACH) {
                    const int st = params()[(size_t)i].steps;
                    proc->param(i)->setValueNotifyingHost(st > 1 ? choiceValue(r.nextInt(st), st) : r.nextFloat());
                }
            settle(*proc);
            juce::MemoryBlock mb;
            proc->getStateInformation(mb);
            auto p2 = std::make_unique<DgProcessor>();
            p2->prepareToPlay(48000.0, 512);
            p2->setStateInformation(mb.getData(), (int)mb.getSize());
            settle(*p2);
            d = differ(host, [&](int i) { return p2->param(i)->get(); }, 1e-3f, 0, N);
            ok(d.isEmpty(), "every knob comes back with the project " + d);
            d = differ(host, [&](int i) { return p2->engine().getParam(i); }, 1e-3f, 0, N);
            ok(d.isEmpty(), "... and in its engine " + d);
        }
        /* 5. the window: the first time at most 100 % and ~70 % of the screen; a huge kept size still fits; the size is kept */
        {
            const double W = dgui::Panel::W, H = dgui::Panel::H + dgui::Bar::H;
            auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
            if (auto *s = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) area = s->userArea;
            auto open = [&](DgProcessor &p) { return std::unique_ptr<juce::AudioProcessorEditor>(p.createEditor()); };
            winsize::file().deleteFile();
            auto fresh = std::make_unique<DgProcessor>();
            auto ed = open(*fresh);
            ok(ed->getWidth() <= W + 1 && ed->getHeight() <= area.getHeight() * 0.72 && ed->getWidth() <= area.getWidth() * 0.72,
               "first window " + juce::String(ed->getWidth()) + " x " + juce::String(ed->getHeight()) + " on " + juce::String(area.getWidth()) + " x " + juce::String(area.getHeight()));
            const int w2 = (int)(W * 0.5);
            ed->setSize(w2, (int)std::lround(H * 0.5));
            ed.reset();
            ed = open(*fresh);
            ok(std::abs(ed->getWidth() - w2) <= 2, "size kept after closing: " + juce::String(ed->getWidth()));
            ed.reset();
            auto next = std::make_unique<DgProcessor>();
            ed = open(*next);
            ok(std::abs(ed->getWidth() - w2) <= 2, "size kept for a new instance: " + juce::String(ed->getWidth()));
            ed.reset();
            next->uiScale.store(3.9f), next->uiScaleSet.store(true);
            ed = open(*next);
            ok(ed->getWidth() <= area.getWidth() && ed->getHeight() <= area.getHeight(), "a huge kept size fits the screen: " + juce::String(ed->getWidth()) + " x " + juce::String(ed->getHeight()));
        }
        /* 6. the hands: a right click never moves a knob; one gesture from the press to the release; ALGO reads the same everywhere */
        {
            struct Count : juce::AudioProcessorParameter::Listener {
                int begun = 0, ended = 0;
                void parameterValueChanged(int, float) override {}
                void parameterGestureChanged(int, bool b) override { ++(b ? begun : ended); }
            } c;
            auto p3 = std::make_unique<DgProcessor>();
            p3->prepareToPlay(48000.0, 512);
            settle(*p3);
            std::unique_ptr<juce::AudioProcessorEditor> ed(p3->createEditor());
            auto *dg = dynamic_cast<DgEditor *>(ed.get());
            dg->getPanel().poll();
            const auto src = juce::Desktop::getInstance().getMainMouseSource();
            auto ev = [&](juce::Component &on, juce::Point<float> at, juce::Point<float> from, int button) {
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent(src, at, juce::ModifierKeys(button), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &on, &on, now, from, now, 1, true);
            };
            auto drag = [&](juce::Component &on, juce::Point<float> at, int button) {
                on.mouseDown(ev(on, at, at, button));
                on.mouseDrag(ev(on, at.translated(0.0f, 40.0f), at, button));
            };
            /* SOUND view: VOL of track 1's AMP */
            const int vol = pidx(0, TP_V0 + VP_VOL);
            auto &so = dg->getSound();
            const juce::Point<float> at(682.0f, 545.0f - (float)dgui::Bar::H);
            const float was = p3->param(vol)->get();
            p3->param(vol)->addListener(&c);
            drag(so, at, juce::ModifierKeys::rightButtonModifier);
            so.mouseUp(ev(so, at, at, juce::ModifierKeys::rightButtonModifier));
            ok(p3->param(vol)->get() == was && c.begun == 0, "SOUND: a right click leaves the knob alone");
            drag(so, at, juce::ModifierKeys::leftButtonModifier);
            so.mouseUp(ev(so, at, at, juce::ModifierKeys::leftButtonModifier));
            ok(p3->param(vol)->get() < was && c.begun == 1 && c.ended == 1, "SOUND: a drag moves it, one gesture");
            p3->param(vol)->removeListener(&c);
            /* the panel's encoder A: its gesture stays open while the hand rests */
            auto *enc = dg->getPanel().getComponentAt(712, 232 - dgui::Bar::H);
            auto *tune = p3->param(pidx(0, TP_SYN0));
            c = {};
            tune->addListener(&c);
            const auto mid = enc->getLocalBounds().getCentre().toFloat();
            drag(*enc, mid, juce::ModifierKeys::leftButtonModifier);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(700);
            const bool open = c.begun == 1 && c.ended == 0;
            enc->mouseUp(ev(*enc, mid, mid, juce::ModifierKeys::leftButtonModifier));
            juce::MessageManager::getInstance()->runDispatchLoopUntil(500);
            ok(open && c.begun == 1 && c.ended == 1, "encoder: one gesture from the press to the release " + juce::String(c.begun) + "/" + juce::String(c.ended));
            tune->removeListener(&c);
            juce::StringArray al;
            for (int i = 0; i < 128; ++i) al.addIfNotAlreadyThere(juce::String(paramText(pidx(0, TP_SYN0 + 3), (float)i / 127.0f, M_FMDRUM)));
            ok(al.joinIntoString(" ") == "1 2 3 4", "FM DRUM: ALGO reads 1..4: " + al.joinIntoString(" "));
            swtd::Tips words{ed.get(), "diggatoni", kTips};
            juce::StringArray dumb;
            for (const char *w : {"PAGES REC", "PAGES PLAY", "PAGES STOP", "NAV ARROWS", "STEPS LONG PRESS", "SONG", "FUNC", "ARP"})
                if (words.describe(w).isEmpty()) dumb.add(w);
            ok(dumb.isEmpty(), "tooltips have their words " + dumb.joinIntoString(", "));
        }
        std::printf("standard: %s\n", bad ? "FAILED" : "passed");
        return bad ? 1 : 0;
    }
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
    if (std::getenv("DG_HOLD")) {   /* (a held step with a condition and a retrig) */
        auto &hs = proc->engine().pat[0].t[0].s[8];
        hs.cond = td::C_AB, hs.condA = 1, hs.condB = 4, hs.retrig = 1, hs.rtrRate = 12, hs.note = 62;
        proc->engine().pat[0].t[0].s[4].cond = td::C_PCT, proc->engine().pat[0].t[0].s[4].condA = 10;
        dg->getPanel().stepClick(8, {}, true);
    }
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
