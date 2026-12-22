/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "PluginEditor.h"
#ifndef JucePlugin_VersionString
#define JucePlugin_VersionString "0.0"
#endif

using namespace td;

DgProcessor::DgProcessor()
    : AudioProcessor(BusesProperties().withOutput("Main", juce::AudioChannelSet::stereo(), true))
{
    const auto &defs = params();
    for (int i = 0; i < (int)defs.size(); ++i) {
        const ParamDef &d = defs[(size_t)i];
        juce::NormalisableRange<float> r(0.0f, 1.0f, d.steps > 1 ? 1.0f / (float)(d.steps - 1) : 0.0f);
        const int idx = i;
        auto *p = new juce::AudioParameterFloat(
            juce::ParameterID{d.id, 1}, d.name, r, d.def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([this, idx](float v, int) {
                const auto &dd = params()[(size_t)idx];
                const int m = dd.track >= 0 ? choiceIndex(ps.size() > (size_t)pidx(dd.track, TP_MACH) ? ps[(size_t)pidx(dd.track, TP_MACH)]->get() : 0.0f, NMACH) : -1;
                return juce::String(paramText(idx, v, m));
            }));
        ps.push_back(p);
        addParameter(p);
    }
    for (int t = 0; t < NTR; ++t)
        lastMach[t] = choiceIndex(ps[(size_t)pidx(t, TP_MACH)]->get(), NMACH);
    for (int i = 0; i < NPAT; ++i)
        kitVals[i].assign(kitParams().size(), 0.0f), kitHas[i].store(false);
    startTimerHz(20);
}

const std::vector<int> &DgProcessor::kitParams()
{
    static const std::vector<int> k = [] {
        std::vector<int> v;
        for (int i = 0; i < NTR * NTP; ++i) v.push_back(i);   /* every track's sound */
        for (int g = G_DLY_TIM; g <= G_OVERDRIVE; ++g) v.push_back(gidx(g));   /* delay, reverb, chorus, compressor, overdrive */
        return v;
    }();
    return k;
}

void DgProcessor::applyKit(const std::function<float(int, float)> &value)
{
    const auto &defs = params();
    for (int i : kitParams()) {
        auto *p = ps[(size_t)i];
        swtd::gestureBegin(p);
        p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, value(i, defs[(size_t)i].def)));
        swtd::gestureEnd(p);
    }
    for (int t = 0; t < NTR; ++t)
        lastMach[t] = choiceIndex(ps[(size_t)pidx(t, TP_MACH)]->get(), NMACH);   /* (its SYN knobs stay as loaded) */
}

std::unique_ptr<juce::XmlElement> DgProcessor::kitXml(const juce::String &name)
{
    auto x = std::make_unique<juce::XmlElement>("DIGGATONI_KIT");
    x->setAttribute("name", name);
    const auto &defs = params();
    for (int i : kitParams())
        x->setAttribute(defs[(size_t)i].id, (double)ps[(size_t)i]->get());
    juce::StringArray pn;
    for (auto &n : presetName) pn.add(n);
    x->setAttribute("sounds", pn.joinIntoString("|"));
    return x;
}

bool DgProcessor::isBusesLayoutSupported(const BusesLayout &l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DgProcessor::prepareToPlay(double sampleRate, int)
{
    sr = sampleRate;
    eng->prepare((float)sr);
    setLatencySamples(Engine::latencyFor((float)sr));
}

void DgProcessor::timerCallback()
{
    if (const int k = kitToHost.exchange(-1); k >= 0) {   /* a pattern change loaded a kit: the host's knobs follow */
        const auto &kp = kitParams();
        for (size_t j = 0; j < kp.size(); ++j)
            ps[(size_t)kp[j]]->setValueNotifyingHost(kitVals[k][j]);
        for (int t = 0; t < NTR; ++t)
            lastMach[t] = choiceIndex(ps[(size_t)pidx(t, TP_MACH)]->get(), NMACH);
        kitGiven.store(true);
    }
    for (int t = 0; t < NTR; ++t) {
        const int m = choiceIndex(ps[(size_t)pidx(t, TP_MACH)]->get(), NMACH);
        if (m == lastMach[t])
            continue;
        lastMach[t] = m;
        for (int k = 0; k < 32; ++k) {
            auto *p = ps[(size_t)pidx(t, TP_SYN0 + k)];
            swtd::gestureBegin(p);
            p->setValueNotifyingHost(SYN_DEF[m][k]);
            swtd::gestureEnd(p);
        }
    }
}

void DgProcessor::processBlock(juce::AudioBuffer<float> &buf, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    {   /* the parameters; LIVE RECORDING: a knob of the selected track turned while it plays, a lock */
        const int st = juce::jlimit(0, NTR - 1, selTrack.load());
        const bool rec = eng->recArm.load();
        if (forcePat >= 0 && kitGiven.exchange(false))
            forcePat = -1;   /* (the host's knobs hold the new kit now) */
        for (size_t i = 0; i < ps.size(); ++i) {
            if (forcePat >= 0 && ((int)i < NTR * NTP || ((int)i >= gidx(G_DLY_TIM) && (int)i <= gidx(G_OVERDRIVE))))
                continue;   /* (until then the kit's values stay in the engine) */
            const float v = ps[i]->get();
            if (rec && v != eng->getParam((int)i) && (int)i >= pidx(st, 0) && (int)i < pidx(st, NLOCKABLE))
                eng->recLock(st, (int)i - pidx(st, 0), v);
            eng->setParam((int)i, v);
        }
    }
    /* the transport: the host's while it plays, else the own one (PLAY on the panel) */
    Transport tr;
    double bpm = 30.0 + ps[(size_t)gidx(G_TEMPO)]->get() * 270.0;
    bool hostPlay = false, hostPos = false;
    double hostPpq = 0.0;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            hostPlay = pos->getIsPlaying();
            if (auto b = pos->getBpm())   /* playing with the host: always its tempo; stopped: ours once it was tapped or turned */
                if (hostPlay || !ownTempo.load()) bpm = *b;
            if (auto q = pos->getPpqPosition())
                hostPpq = *q, hostPos = true;
        }
    hostPlaying.store(hostPlay);
    if (hostPlay && !hostPos) {   /* (a host that plays but tells no position: counted here) */
        hostPpq = hostWas ? hostCount : 0.0;
        hostCount = hostPpq + bpm / 60.0 * n / sr;
    }
    hostWas = hostPlay;
    if (hostPlay) {
        tr.playing = true, tr.ppq = hostPpq, tr.bpm = bpm;
        ownWas = false;
    } else if (ownPlay.load()) {
        if (!ownWas)
            ownPpq = 0.0, eng->restart();
        ownWas = true;
        tr.playing = true, tr.ppq = ownPpq, tr.bpm = bpm;
        ownPpq += bpm / 60.0 * n / sr;
    } else {
        ownWas = false;
        tr.bpm = bpm;
    }
    /* a note from the panel */
    if (const int a = auditionReq.exchange(0); a > 0) {
        const int t = (a - 1) / 128, nt = (a - 1) % 128;
        eng->noteOn(t, nt, 0.85f);
        auditionOff[t] = (int)(sr * 0.25), auditionNote[t] = nt;
    }
    {   /* the panel's keyboard */
        int s1, n1, s2, n2;
        fifo.prepareToRead(fifo.getNumReady(), s1, n1, s2, n2);
        for (int i = 0; i < n1 + n2; ++i) {
            const int v = fifoBuf[(size_t)(i < n1 ? s1 + i : s2 + i - n1)];
            const int t = (v >> 1) & 127, nt = (v >> 8) & 127;
            if (v & 1)
                eng->noteOn(t, nt, 0.85f);
            else
                eng->noteOff(t, nt);
        }
        fifo.finishedRead(n1 + n2);
    }
    bpmNow.store((float)bpm);
    float *L = buf.getWritePointer(0), *R = buf.getWritePointer(1);
    /* MIDI: channel n plays track n; the block cut at every event (sample-exact) */
    int pos = 0;
    Transport seg = tr;
    auto runTo = [&](int to) {
        if (to <= pos)
            return;
        eng->process(L + pos, R + pos, to - pos, seg);
        if (seg.playing)
            seg.ppq += seg.bpm / 60.0 * (to - pos) / sr;
        pos = to;
    };
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        runTo(juce::jlimit(0, n, meta.samplePosition));
        const int t = m.getChannel() - 1;
        if (m.isNoteOn())
            eng->noteOn(t, m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())
            eng->noteOff(t, m.getNoteNumber());
        else if (m.isController() && m.getControllerNumber() == 74)   /* the filter, around its knob (64: where it stands) */
            eng->cutMod[t].store((float)(m.getControllerValue() - 64) / 127.0f);
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            eng->allNotesOff();
    }
    runTo(n);
    for (int t = 0; t < NTR; ++t)
        if (auditionOff[t] > 0 && (auditionOff[t] -= n) <= 0)
            eng->noteOff(t, auditionNote[t]);
    for (int c = 2; c < buf.getNumChannels(); ++c)
        buf.clear(c, 0, n);
    /* KITS: the pattern changed - the old one keeps the sounds as they are, the new one's kit comes in (not in PERFORM) */
    if (const int pn = eng->patIndex.load(); pn != lastPat) {
        if (!perform.load()) {
            const auto &kp = kitParams();
            for (size_t j = 0; j < kp.size(); ++j)
                kitVals[lastPat][j] = eng->getParam(kp[j]);
            kitHas[lastPat].store(true);
            if (kitHas[pn].load()) {
                for (size_t j = 0; j < kp.size(); ++j)
                    eng->setParam(kp[j], kitVals[pn][j]);
                forcePat = pn;
                kitGiven.store(false);
                kitToHost.store(pn);
            }
        }
        lastPat = pn;
    }
}

void DgProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    juce::XmlElement x("DIGGATONI");
    x.setAttribute("version", JucePlugin_VersionString);
    if (uiScaleSet.load())
        x.setAttribute("uiScale", (double)uiScale.load());
    x.setAttribute("ownTempo", ownTempo.load());
        x.setAttribute("uiView", uiView.load());
    {
        juce::StringArray pn;
        for (auto &n : presetName) pn.add(n);
        x.setAttribute("presets", pn.joinIntoString("|"));
    }
    auto *pe = x.createNewChildElement("PARAMS");
    const auto &defs = params();
    for (size_t i = 0; i < ps.size(); ++i)
        if (std::abs(ps[i]->get() - defs[i].def) > 1.0e-6f)
            pe->setAttribute(defs[i].id, (double)ps[i]->get());
    auto *pp = x.createNewChildElement("PATTERNS");
    pp->setAttribute("current", eng->patIndex.load());
    for (int i = 0; i < NPAT; ++i)
        if (!eng->pat[i].empty()) {
            auto *e = pp->createNewChildElement("P");
            e->setAttribute("i", i);
            e->addTextElement(patternText(eng->pat[i]));
        }
    {   /* the chain and the song */
        juce::String c, so;
        for (int i = 0; i < eng->chainLen.load(); ++i)
            c << eng->chain[i] << ' ';
        for (int i = 0; i < eng->songLen.load(); ++i)
            so << (int)eng->song[i].pat << ':' << (int)eng->song[i].reps << ' ';
        pp->setAttribute("chain", c.trim());
        pp->setAttribute("song", so.trim());
        pp->setAttribute("songMode", eng->songMode.load() ? 1 : 0);
        pp->setAttribute("mutes", (int)eng->muteMask.load());
        pp->setAttribute("perform", perform.load() ? 1 : 0);
        pp->setAttribute("kitName", kitName);
        for (int i = 0; i < NPAT; ++i)
            if (kitHas[i].load() && i != eng->patIndex.load()) {   /* (the playing pattern's kit: the parameters themselves) */
                auto *k = pp->createNewChildElement("KIT");
                k->setAttribute("i", i);
                juce::String v;
                const auto &kp = kitParams();
                const auto &defs = params();
                for (size_t j = 0; j < kp.size(); ++j)
                    if (std::abs(kitVals[i][j] - defs[(size_t)kp[j]].def) > 1.0e-6f)
                        v << (int)j << ':' << juce::String(kitVals[i][j], 6) << ' ';
                k->addTextElement(v.trim());
            }
        pp->setAttribute("track", selTrack.load());
    }
    copyXmlToBinary(x, dest);
}

void DgProcessor::setStateInformation(const void *data, int size)
{
    auto x = getXmlFromBinary(data, size);
    if (!x || !x->hasTagName("DIGGATONI"))
        return;
    ownTempo.store(x->getBoolAttribute("ownTempo", false));
    uiView.store(juce::jlimit(0, 2, x->getIntAttribute("uiView", 0)));
    if (x->hasAttribute("uiScale")) {
        uiScale.store((float)x->getDoubleAttribute("uiScale", 1.0));
        uiScaleSet.store(true);
    }
    {
        juce::StringArray pn;
        pn.addTokens(x->getStringAttribute("presets"), "|", "");
        for (int t = 0; t < NTR; ++t) presetName[t] = t < pn.size() ? pn[t] : juce::String();
    }
    const auto &defs = params();
    if (auto *pe = x->getChildByName("PARAMS"))
        for (size_t i = 0; i < ps.size(); ++i)
            ps[i]->setValueNotifyingHost((float)pe->getDoubleAttribute(defs[i].id, defs[i].def));
    for (int t = 0; t < NTR; ++t)
        lastMach[t] = choiceIndex(ps[(size_t)pidx(t, TP_MACH)]->get(), NMACH);   /* (the saved SYN knobs stay) */
    if (auto *pp = x->getChildByName("PATTERNS")) {
        for (auto &p : eng->pat)
            p.clear();
        for (auto *e : pp->getChildWithTagNameIterator("P")) {
            const int i = e->getIntAttribute("i", -1);
            if (i >= 0 && i < NPAT)
                patternFromText(e->getAllSubText().toStdString(), eng->pat[i]);
        }
        eng->patIndex.store(juce::jlimit(0, NPAT - 1, pp->getIntAttribute("current", 0)));
        juce::StringArray c, so;
        c.addTokens(pp->getStringAttribute("chain"), " ", "");
        c.removeEmptyStrings();
        int n = 0;
        for (auto &t : c)
            if (n < Engine::NCHAIN) eng->chain[n++] = juce::jlimit(0, NPAT - 1, t.getIntValue());
        eng->chainLen.store(n);
        so.addTokens(pp->getStringAttribute("song"), " ", "");
        so.removeEmptyStrings();
        n = 0;
        for (auto &t : so)
            if (n < Engine::NSONG)
                eng->song[n++] = {(uint8_t)juce::jlimit(0, NPAT - 1, t.upToFirstOccurrenceOf(":", false, false).getIntValue()),
                                  (uint8_t)juce::jlimit(1, 99, t.fromFirstOccurrenceOf(":", false, false).getIntValue())};
        eng->songLen.store(n);
        eng->songMode.store(pp->getIntAttribute("songMode", 0) != 0);
        eng->muteMask.store((uint32_t)pp->getIntAttribute("mutes", 0));
        perform.store(pp->getIntAttribute("perform", 0) != 0);
        kitName = pp->getStringAttribute("kitName", "INIT KIT");
        for (int i = 0; i < NPAT; ++i) kitHas[i].store(false);
        for (auto *k : pp->getChildWithTagNameIterator("KIT")) {
            const int i = k->getIntAttribute("i", -1);
            if (i < 0 || i >= NPAT) continue;
            const auto &kp = kitParams();
            const auto &defs = params();
            for (size_t j = 0; j < kp.size(); ++j) kitVals[i][j] = defs[(size_t)kp[j]].def;
            juce::StringArray tok;
            tok.addTokens(k->getAllSubText(), " ", "");
            for (auto &t : tok) {
                const int j = t.upToFirstOccurrenceOf(":", false, false).getIntValue();
                if (j >= 0 && j < (int)kp.size()) kitVals[i][(size_t)j] = t.fromFirstOccurrenceOf(":", false, false).getFloatValue();
            }
            kitHas[i].store(true);
        }
        lastPat = eng->patIndex.load();
        forcePat = -1;
        selTrack.store(juce::jlimit(0, NTR - 1, pp->getIntAttribute("track", 0)));
    }
}

juce::AudioProcessorEditor *DgProcessor::createEditor() { return new DgEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new DgProcessor(); }
