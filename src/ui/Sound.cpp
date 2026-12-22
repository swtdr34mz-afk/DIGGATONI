/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
#include "Sound.h"
#include "Lcd.h"
#include "../SwtdGesture.h"

using namespace td;

namespace dgui
{
namespace
{
using namespace lcd;
/* the layout (panel units, 1290 x 1056) */
constexpr float TR_X = 14.0f, TR_W = 150.0f, TR_Y = 14.0f, TR_H = 64.0f;
constexpr float X0 = 178.0f, GAP = 14.0f, COLW = (1290.0f - X0 - GAP - 14.0f) * 0.5f, X1 = X0 + COLW + GAP;
constexpr float STEP_Y = 14.0f, STEP_H = 44.0f, PAGE_W = 34.0f;
constexpr float G_Y = 66.0f, G_H = 123.0f, HEAD = 22.0f;
constexpr float SX = X0 + 4.0f * (PAGE_W + 4.0f) + 8.0f, SW = (1276.0f - SX) / 16.0f;

std::vector<int> range(int a, int b) { std::vector<int> v; for (int i = a; i < b; ++i) v.push_back(i); return v; }
juce::String trackName(int t) { return "T" + juce::String(t + 1); }
} // namespace

const std::vector<Sound::Group> &Sound::groups()
{
    static const std::vector<Group> g = [] {
        auto row = [](int r) { return G_Y + (float)r * G_H; };
        const int V = TP_V0;
        return std::vector<Group>{
            {"SYN 1", range(0, 8), false, X0, row(0), COLW},
            {"SYN 2", range(8, 16), false, X1, row(0), COLW},
            {"SYN 3", range(16, 24), false, X0, row(1), COLW},
            {"SYN 4", range(24, 32), false, X1, row(1), COLW},
            {"FILTER 1", range(V + VP_F_ATK, V + VP_F_DEL), false, X0, row(2), COLW},
            {"FILTER 2", range(V + VP_F_DEL, V + VP_A_ATK), false, X1, row(2), COLW},
            {"AMP", range(V + VP_A_ATK, V + VP_X_BR), false, X0, row(3), COLW},
            {"FX AND SENDS", range(V + VP_X_BR, TP_S_CHR + 1), false, X1, row(3), COLW},
            {"LFO 1", range(TP_L1, TP_L2), false, X0, row(4), COLW},
            {"LFO 2", range(TP_L2, TP_L3), false, X1, row(4), COLW},
            {"LFO 3", range(TP_L3, TP_L3 + 8), false, X0, row(5), COLW},
            {"MASTER", {G_OVERDRIVE, G_SWING, G_ACCENT, G_TEMPO, G_VOLUME, G_OS}, true, X1, row(5), COLW},
            {"DELAY", range(G_DLY_TIM, G_REV_PRE), true, X0, row(6), COLW},
            {"REVERB", range(G_REV_PRE, G_CHR_DEP), true, X1, row(6), COLW},
            {"CHORUS", range(G_CHR_DEP, G_CMP_THR), true, X0, row(7), COLW},
            {"COMPRESSOR", range(G_CMP_THR, G_OVERDRIVE), true, X1, row(7), COLW},
        };
    }();
    return g;
}

Sound::Sound(DgProcessor &p) : proc(p)
{
    setWantsKeyboardFocus(true);
    setOpaque(true);
}

int Sound::machine(int t) const { return choiceIndex(proc.param(pidx(t, TP_MACH))->get(), NMACH); }
TrackSeq &Sound::seq(int t) { auto &e = proc.engine(); return e.pat[e.patIndex.load()].t[t]; }

int Sound::paramOf(int g, int k) const
{
    const auto &gr = groups()[(size_t)g];
    const int tp = gr.tps[(size_t)k];
    return gr.global ? gidx(tp) : pidx(track(), tp);
}

juce::Rectangle<float> Sound::knobR(int g, int k) const
{
    const auto &gr = groups()[(size_t)g];
    const int n = juce::jmax(8, (int)gr.tps.size());
    const float cw = (gr.w - 16.0f) / (float)n;
    const float x = gr.x + 8.0f + (gr.w - 16.0f - cw * (float)gr.tps.size()) * 0.5f + cw * (float)k;
    return {x, gr.y + HEAD + 4.0f, cw, G_H - HEAD - 12.0f};
}

juce::String Sound::knobName(int g, int k) const
{
    if (g < 4) {
        const char *n = synNameFor(machine(track()), g * 8 + k, proc.param(pidx(track(), TP_SYN0))->get());
        return n && *n ? juce::String(n) : juce::String();
    }
    return params()[(size_t)paramOf(g, k)].label;
}

float Sound::shown(int pi)
{
    const float v = proc.param(pi)->get();
    const auto &d = params()[(size_t)pi];
    if (lockS < 0 || d.track < 0 || d.tp >= NLOCKABLE) return v;
    return seq(track()).s[lockS].lockOr(d.tp, v);
}

void Sound::setKnob(int pi, float v)
{
    v = juce::jlimit(0.0f, 1.0f, v);
    const auto &d = params()[(size_t)pi];
    if (lockS >= 0 && d.track >= 0 && d.tp < NLOCKABLE) {   /* a held step: a lock (an empty step: a trigless lock) */
        Step &st = seq(track()).s[lockS];
        if (st.setLock(d.tp, v) && st.type == TRIG_NONE) st.type = TRIG_LOCK;
        return;
    }
    if (pi == gidx(G_TEMPO)) proc.ownTempo.store(true);
    auto *p = proc.param(pi);
    swtd::gestureTouch(this, p);
    p->setValueNotifyingHost(v);
}

std::vector<juce::Rectangle<float>> Sound::boxes() const
{
    std::vector<juce::Rectangle<float>> r;
    for (int g = 0; g < (int)groups().size(); ++g)
        for (int k = 0; k < (int)groups()[(size_t)g].tps.size(); ++k) r.push_back(knobR(g, k));
    return r;
}

Sound::Where Sound::at(juce::Point<float> q) const
{
    for (int t = 0; t < NTR; ++t)
        if (juce::Rectangle<float>(TR_X, TR_Y + (float)t * TR_H, TR_W, TR_H - 6.0f).contains(q)) return {H_TRACK, t};
    for (int i = 0; i < 4; ++i)
        if (juce::Rectangle<float>(X0 + (float)i * (PAGE_W + 4.0f), STEP_Y, PAGE_W, STEP_H).contains(q)) return {H_PAGE, i};
    for (int s = 0; s < 16; ++s)
        if (juce::Rectangle<float>(SX + (float)s * SW, STEP_Y, SW - 4.0f, STEP_H).contains(q)) return {H_STEP, s};
    const auto &gs = groups();
    if (juce::Rectangle<float>(gs[0].x + 8.0f, gs[0].y, 330.0f, HEAD).contains(q)) return {H_MACH};
    if (juce::Rectangle<float>(gs[4].x + 8.0f, gs[4].y, 330.0f, HEAD).contains(q)) return {H_FMACH};
    for (int g = 0; g < (int)gs.size(); ++g)
        for (int k = 0; k < (int)gs[(size_t)g].tps.size(); ++k)
            if (knobR(g, k).contains(q) && (g >= 4 || knobName(g, k).isNotEmpty())) return {H_KNOB, g, k};
    return {};
}

void Sound::paint(juce::Graphics &g)
{
    glass(g, (float)getWidth(), (float)getHeight());
    const int t = track();
    auto &tr = seq(t);
    const auto mouse = getMouseXYRelative().toFloat();
    const auto hov = isMouseOver(true) ? at(mouse) : Where{};
    const uint32_t mutes = proc.engine().muteMask.load();

    /* the tracks */
    for (int i = 0; i < NTR; ++i) {
        const juce::Rectangle<float> r(TR_X, TR_Y + (float)i * TR_H, TR_W, TR_H - 8.0f);
        const bool on = i == t, over = hov.what == H_TRACK && hov.a == i, muted = (mutes >> i) & 1u;
        if (on) { g.setColour(OR.withAlpha(0.10f)); g.fillRoundedRectangle(r, 4.0f); }
        juce::Path box;
        box.addRoundedRectangle(r, 4.0f);
        glowStroke(g, box, on ? OR : OR.withAlpha(over ? 0.55f : 0.3f), on ? 1.6f : 1.0f);
        dotText(g, trackName(i) + (muted ? " M" : ""), r.reduced(10.0f, 7.0f).removeFromTop(20.0f), 15.0f, OR, juce::Justification::centredLeft, on || over);
        dotText(g, MACH_NAME[machine(i)], r.reduced(10.0f, 8.0f).removeFromBottom(11.0f), 9.0f, OR, juce::Justification::centredLeft, on);
    }

    /* the pages and the steps of the selected track */
    for (int i = 0; i < 4; ++i) {
        const juce::Rectangle<float> r(X0 + (float)i * (PAGE_W + 4.0f), STEP_Y, PAGE_W, STEP_H);
        const bool used = tr.length > i * 16;
        juce::Path box;
        box.addRectangle(r);
        if (i == page) { g.setColour(SAND.withAlpha(0.2f)); g.fillRect(r); }
        glowStroke(g, box, i == page ? SAND : OR.withAlpha(used ? 0.45f : 0.18f), 1.2f);
        dotText(g, juce::String(i + 1), r, 12.0f, i == page ? SAND : OR, juce::Justification::centred, used);
    }
    const int now = proc.engine().stepNow[t].load();
    for (int k = 0; k < 16; ++k) {
        const int s = page * 16 + k;
        const juce::Rectangle<float> r(SX + (float)k * SW, STEP_Y, SW - 5.0f, STEP_H);
        const Step &st = tr.s[s];
        const bool inLen = s < tr.length;
        const float a = inLen ? 1.0f : 0.35f;
        juce::Path box;
        box.addRectangle(r);
        glowStroke(g, box, OR.withAlpha(k % 4 == 0 ? 0.6f : 0.35f).withMultipliedAlpha(a), 1.1f);
        if (st.type == TRIG_NOTE) {   /* a trig: a lit key; a trigless lock: a thin bar */
            g.setColour(OR.withAlpha(0.18f * a)); g.fillRect(r.reduced(2.0f));
            g.setColour(HOT.withAlpha(0.95f * a)); g.fillRect(r.reduced(5.0f).removeFromTop(r.getHeight() * 0.42f));
        } else if (st.type == TRIG_LOCK) {
            g.setColour(HOT.withAlpha(0.7f * a)); g.fillRect(r.reduced(5.0f).removeFromTop(4.0f));
        }
        bool anyLock = false;
        for (const auto &l : st.lock) anyLock = anyLock || l.p != 255;
        if (anyLock) { g.setColour(YEL); g.fillRect(r.getRight() - 10.0f, r.getY() + 5.0f, 5.0f, 5.0f); }
        if (s == now) { juce::Path n; n.addRectangle(r.expanded(2.0f)); glowStroke(g, n, HOT, 1.6f); }
        if (s == lockS) { juce::Path n; n.addRectangle(r.expanded(3.0f)); glowStroke(g, n, YEL, 2.0f); }
        dotText(g, juce::String(s + 1), r.reduced(6.0f, 5.0f).removeFromBottom(10.0f), 9.0f, st.type == TRIG_NOTE ? HOT : OR,
                juce::Justification::centredLeft, inLen);
    }

    /* the groups */
    const auto &gs = groups();
    const int mach = machine(t);
    const int fm = choiceIndex(proc.param(pidx(t, TP_FMACH))->get(), NFMACH);
    for (int gi = 0; gi < (int)gs.size(); ++gi) {
        const auto &gr = gs[(size_t)gi];
        const auto col = gr.global ? SAND : OR;
        juce::String head = gr.name;
        if (gi == 0) head << " - " << MACH_NAME[mach] << (riftMachine(mach) ? " (RIFT BY DE_PATTERNING)" : "") << " >";
        if (gi == 4) head << " - " << FMACH_NAME[fm] << " >";
        frame(g, juce::Rectangle<float>(gr.x, gr.y + 6.0f, gr.w, G_H - 12.0f), head, col);
        if (gr.global)
            dotText(g, "ALL TRACKS", juce::Rectangle<float>(gr.x + gr.w - 112.0f, gr.y + 12.0f, 100.0f, 12.0f), 8.5f, col,
                    juce::Justification::centredRight, false);
        else if (lockS >= 0)
            dotText(g, "LOCKS ON STEP " + juce::String(lockS + 1), juce::Rectangle<float>(gr.x + gr.w - 200.0f, gr.y + 12.0f, 188.0f, 12.0f),
                    8.5f, YEL, juce::Justification::centredRight);
        for (int k = 0; k < (int)gr.tps.size(); ++k) {
            const auto r = knobR(gi, k);
            const juce::String name = knobName(gi, k);
            const bool none = name.isEmpty();
            const int pi = paramOf(gi, k);
            const auto &d = params()[(size_t)pi];
            const float v = shown(pi);
            const bool locked = lockS >= 0 && !gr.global && d.tp < NLOCKABLE && tr.s[lockS].hasLock(d.tp);
            const bool over = hov.what == H_KNOB && hov.a == gi && hov.b == k;
            const float rad = juce::jmin(21.0f, r.getWidth() * 0.27f);
            const juce::Point<float> c(r.getCentreX(), r.getY() + 22.0f + rad);
            const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
            const auto kc = locked ? YEL : col;
            dotText(g, none ? juce::String("-") : name.toUpperCase(), r.withHeight(14.0f).reduced(2.0f, 0.0f), 10.0f, kc, juce::Justification::centred, !none);
            if (none) { segKnob(g, juce::Rectangle<float>(rad * 2.0f + 14.0f, rad * 2.0f + 14.0f).withCentre(c), 0.0f, a0, a1, false, col, true); continue; }
            const bool bip = d.kind == K_BI || d.kind == K_PAN;
            segKnob(g, juce::Rectangle<float>(rad * 2.0f + 14.0f, rad * 2.0f + 14.0f).withCentre(c), v, a0, a1, bip, over ? kc.brighter(0.35f) : kc);
            dotText(g, juce::String(paramText(pi, v, gr.global ? -1 : mach)).toUpperCase(),
                    juce::Rectangle<float>(r.getX() + 2.0f, c.y + rad + 10.0f, r.getWidth() - 4.0f, 12.0f), 9.5f, kc);
        }
    }
}

void Sound::mouseDown(const juce::MouseEvent &e)
{
    grabKeyboardFocus();
    drag = at(e.position);
    const int t = track();
    switch (drag.what) {
    case H_TRACK:
        proc.selTrack.store(drag.a);
        lockS = -1;
        break;
    case H_PAGE: page = drag.a; break;
    case H_MACH: choose(false); break;
    case H_FMACH: choose(true); break;
    case H_STEP: {
        const int s = page * 16 + drag.a;
        if (e.mods.isPopupMenu()) { lockS = lockS == s ? -1 : s; break; }   /* hold the step (again: let go) */
        Step &st = seq(t).s[s];
        if (st.type == TRIG_NOTE) st.clear();
        else st.type = TRIG_NOTE;
        break;
    }
    case H_KNOB:
        if (e.mods.isPopupMenu()) {   /* the host's menu (MIDI learn), as on the panel */
            auto *p = proc.param(paramOf(drag.a, drag.b));
            drag = {};
            if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
                if (auto *ctx = ed->getHostContext())
                    if (auto menu = ctx->getContextMenuForParameter(p)) menu->showNativeMenu(ed->getMouseXYRelative());
            break;
        }
        dragY = e.position.y;
        dragVal = shown(paramOf(drag.a, drag.b));
        if (lockS < 0) swtd::gestureBegin(proc.param(paramOf(drag.a, drag.b)));
        break;
    default: break;
    }
    repaint();
}

void Sound::mouseDrag(const juce::MouseEvent &e)
{
    if (drag.what != H_KNOB) return;
    const int pi = paramOf(drag.a, drag.b);
    const auto &d = params()[(size_t)pi];
    float nv = dragVal + (dragY - e.position.y) / (e.mods.isShiftDown() ? 900.0f : 220.0f);
    if (d.steps > 1) nv = choiceValue(choiceIndex(juce::jlimit(0.0f, 1.0f, nv), d.steps), d.steps);
    nv = juce::jlimit(0.0f, 1.0f, nv);
    if (pi == gidx(G_TEMPO)) proc.ownTempo.store(true);
    if (lockS >= 0 && d.track >= 0 && d.tp < NLOCKABLE) setKnob(pi, nv);
    else proc.param(pi)->setValueNotifyingHost(nv);   /* (inside the gesture mouseDown opened) */
    repaint();
}

void Sound::mouseUp(const juce::MouseEvent &)
{
    if (drag.what == H_KNOB && lockS < 0) swtd::gestureEnd(proc.param(paramOf(drag.a, drag.b)));
    drag = {};
}

void Sound::mouseDoubleClick(const juce::MouseEvent &e)
{
    const auto w = at(e.position);
    if (w.what == H_TRACK) {   /* hear the track */
        proc.audition(w.a, (int)std::lround(proc.param(pidx(w.a, TP_T_NOTE))->get() * 127.0f));
        return;
    }
    if (w.what != H_KNOB) return;
    const int pi = paramOf(w.a, w.b);
    const auto &d = params()[(size_t)pi];
    if (lockS >= 0 && d.track >= 0 && d.tp < NLOCKABLE) seq(track()).s[lockS].clearLock(d.tp);   /* a lock: away */
    else { auto *p = proc.param(pi); swtd::gestureTouch(this, p); p->setValueNotifyingHost(d.def); }
    repaint();
}

void Sound::mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w)
{
    const auto h = at(e.position);
    if (h.what != H_KNOB) return;
    const int steps = swtd::wheelSteps(this, w);
    if (steps == 0) return;
    const int pi = paramOf(h.a, h.b);
    const auto &d = params()[(size_t)pi];
    const float step = d.steps > 1 ? 1.0f / (float)(d.steps - 1) : (e.mods.isShiftDown() ? 0.002f : 0.01f);
    setKnob(pi, shown(pi) + (float)steps * step);
    repaint();
}

void Sound::choose(bool filter)
{
    const int t = track();
    const int n = filter ? NFMACH : NMACH, tp = filter ? TP_FMACH : TP_MACH;
    const int cur = choiceIndex(proc.param(pidx(t, tp))->get(), n);
    const bool rift = choiceIndex(proc.param(gidx(G_OS))->get(), 2) == 1;
    juce::PopupMenu m;
    m.addSectionHeader(trackName(t) + (filter ? " FILTER" : " MACHINE"));
    /* in RIFT's own MACHINE SEL order: the stock four, FASCIA ORGAN SILT LIGATURE CONTOUR SPALL STRATA, then JUNCTION */
    static const int ORDER[NMACH] = {M_FMTONE, M_FMDRUM, M_WAVETONE, M_SWARMER, M_FASCIA, M_ORGAN, M_SILT, M_LIGATURE,
                                     M_CONTOUR, M_SPALL, M_STRATA, M_JUNCTION};
    for (int j = 0; j < n; ++j) {
        const int i = filter ? j : ORDER[j];
        if (!filter && riftMachine(i) && !rift && i != cur) continue;   /* RIFT's machines only on the RIFT OS */
        if (!filter && i == M_FASCIA) m.addSectionHeader("RIFT - by de_patterning");
        if (!filter && i == M_JUNCTION) m.addSectionHeader("RIFT DRUMS");
        m.addItem(i + 1, filter ? FMACH_NAME[i] : MACH_NAME[i], true, i == cur);
    }
    juce::Component::SafePointer<Sound> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self, t, n, tp](int r) {
        if (self == nullptr || r <= 0) return;
        auto *p = self->proc.param(pidx(t, tp));
        swtd::gestureTouch(self.getComponent(), p);
        p->setValueNotifyingHost(choiceValue(r - 1, n));
        self->repaint();
    });
}

bool Sound::keyPressed(const juce::KeyPress &k)
{
    if (k == juce::KeyPress::escapeKey && lockS >= 0) { lockS = -1; repaint(); return true; }
    if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey) {
        proc.selTrack.store(juce::jlimit(0, NTR - 1, track() + (k == juce::KeyPress::upKey ? -1 : 1)));
        lockS = -1;
        repaint();
        return true;
    }
    return onKey ? onKey(k) : false;
}

void Sound::timerCallback()
{
    /* drawn only when something changed: a value, the running step, the selected track */
    double s = (double)track() * 7.0 + (double)page * 13.0 + (double)lockS;
    const int t = track();
    for (int tp = 0; tp < NTP; ++tp) s += proc.param(pidx(t, tp))->get() * (double)(tp + 1);
    for (int gp = 0; gp < NGLOBAL; ++gp) s += proc.param(gidx(gp))->get() * (double)(gp + 101);
    s += proc.engine().stepNow[t].load() * 1000.0 + (double)proc.engine().muteMask.load() * 3.0;
    if (s != sum || ++tick % 15 == 0) repaint();
    sum = s;
}
} // namespace dgui
