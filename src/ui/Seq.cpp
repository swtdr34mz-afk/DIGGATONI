/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
#include "Seq.h"
#include "Lcd.h"

using namespace td;

namespace dgui
{
namespace
{
using namespace lcd;
/* the layout (panel units, 1290 x 1056) */
const juce::Colour GREY(0xffa9adb2);   /* the off beats' steps */
constexpr float TOP_Y = 14.0f, TOP_H = 40.0f, PAGE_W = 44.0f;
constexpr float G_Y = 70.0f, ROW_H = (1056.0f - G_Y - 14.0f) / 16.0f;
constexpr float NAME_X = 14.0f, NAME_W = 150.0f, MUTE_X = 170.0f, MUTE_W = 36.0f;
constexpr float SX = 216.0f, SW = (1276.0f - SX) / 16.0f;
constexpr float PAT_X = 14.0f + 4.0f * (PAGE_W + 6.0f) + 24.0f, PAT_W = (1276.0f - PAT_X) / 16.0f;
juce::Rectangle<float> rowR(int t) { return {0.0f, G_Y + (float)t * ROW_H, 1290.0f, ROW_H}; }
} // namespace

Seq::Seq(DgProcessor &p) : proc(p)
{
    setWantsKeyboardFocus(true);
    setOpaque(true);
}

TrackSeq &Seq::seq(int t) { auto &e = proc.engine(); return e.pat[e.patIndex.load()].t[t]; }
int Seq::defVel(int t) const { return (int)std::lround(proc.param(pidx(t, TP_T_VEL))->get() * 127.0f); }

Seq::Where Seq::at(juce::Point<float> q) const
{
    for (int i = 0; i < 4; ++i)
        if (juce::Rectangle<float>(14.0f + (float)i * (PAGE_W + 6.0f), TOP_Y, PAGE_W, TOP_H).contains(q)) return {H_PAGE, i};
    for (int i = 0; i < NPAT; ++i)
        if (juce::Rectangle<float>(PAT_X + (float)i * PAT_W, TOP_Y, PAT_W - 5.0f, TOP_H).contains(q)) return {H_PAT, i};
    for (int t = 0; t < NTR; ++t) {
        const auto r = rowR(t);
        if (q.y < r.getY() || q.y >= r.getBottom()) continue;
        if (q.x >= NAME_X && q.x < NAME_X + NAME_W) return {H_NAME, t};
        if (q.x >= MUTE_X && q.x < MUTE_X + MUTE_W) return {H_MUTE, t};
        if (q.x >= SX && q.x < SX + 16.0f * SW) return {H_STEP, t, (int)((q.x - SX) / SW)};
    }
    return {};
}

void Seq::paint(juce::Graphics &g)
{
    glass(g, (float)getWidth(), (float)getHeight());
    auto &e = proc.engine();
    const int pat = e.patIndex.load(), sel = juce::jlimit(0, NTR - 1, proc.selTrack.load());
    const uint32_t mutes = e.muteMask.load();
    const auto hov = isMouseOver(true) ? at(getMouseXYRelative().toFloat()) : Where{};

    /* on top: the pages, the patterns */
    for (int i = 0; i < 4; ++i) {
        const juce::Rectangle<float> r(14.0f + (float)i * (PAGE_W + 6.0f), TOP_Y, PAGE_W, TOP_H);
        juce::Path b;
        b.addRectangle(r);
        if (i == page) { g.setColour(SAND.withAlpha(0.2f)); g.fillRect(r); }
        glowStroke(g, b, i == page ? SAND : OR.withAlpha(0.45f), 1.2f);
        dotText(g, juce::String(i * 16 + 1) + "-", r.reduced(3.0f), 10.0f, i == page ? SAND : OR);
    }
    for (int i = 0; i < NPAT; ++i) {
        const juce::Rectangle<float> r(PAT_X + (float)i * PAT_W, TOP_Y, PAT_W - 5.0f, TOP_H);
        bool used = false;
        for (int t = 0; t < NTR && !used; ++t)
            for (int s = 0; s < NSTEP && !used; ++s) used = e.pat[i].t[t].s[s].type != TRIG_NONE;
        juce::Path b;
        b.addRectangle(r);
        if (i == pat) { g.setColour(OR.withAlpha(0.2f)); g.fillRect(r); }
        glowStroke(g, b, i == pat ? HOT : OR.withAlpha(used ? 0.5f : 0.2f), i == pat ? 1.6f : 1.0f);
        dotText(g, "A" + juce::String(i + 1).paddedLeft('0', 2), r.reduced(3.0f), 10.0f, i == pat ? HOT : OR, juce::Justification::centred, used || i == pat);
    }

    for (int t = 0; t < NTR; ++t) {
        const auto row = rowR(t);
        auto &tr = e.pat[pat].t[t];
        const bool on = t == sel, muted = (mutes >> t) & 1u;
        const float a = muted ? 0.4f : 1.0f;
        /* the name */
        const juce::Rectangle<float> nr(NAME_X, row.getY() + 3.0f, NAME_W, row.getHeight() - 8.0f);
        if (on) { g.setColour(OR.withAlpha(0.1f)); g.fillRoundedRectangle(nr, 4.0f); }
        juce::Path nb;
        nb.addRoundedRectangle(nr, 4.0f);
        glowStroke(g, nb, on ? OR : OR.withAlpha(hov.what == H_NAME && hov.a == t ? 0.55f : 0.28f), on ? 1.5f : 1.0f);
        const int mach = choiceIndex(proc.param(pidx(t, TP_MACH))->get(), NMACH);
        dotText(g, "T" + juce::String(t + 1), nr.reduced(9.0f, 5.0f).removeFromTop(18.0f), 13.0f, OR, juce::Justification::centredLeft, on);
        dotText(g, MACH_NAME[mach], nr.reduced(9.0f, 6.0f).removeFromBottom(10.0f), 8.5f, OR, juce::Justification::centredLeft, on);
        dotText(g, juce::String(tr.length), nr.reduced(9.0f, 5.0f).removeFromTop(18.0f), 9.0f, SAND, juce::Justification::centredRight, false);
        /* mute */
        const juce::Rectangle<float> mr(MUTE_X, row.getY() + 3.0f, MUTE_W, row.getHeight() - 8.0f);
        juce::Path mb;
        mb.addRoundedRectangle(mr, 3.0f);
        if (muted) { g.setColour(YEL.withAlpha(0.2f)); g.fillRoundedRectangle(mr, 3.0f); }
        glowStroke(g, mb, muted ? YEL : OR.withAlpha(0.35f), 1.1f);
        dotText(g, "M", mr, 11.0f, muted ? YEL : OR, juce::Justification::centred, muted);
        /* the steps */
        const int now = e.stepNow[t].load();
        /* the beats: steps 1-4 and 9-12 in colour, 5-8 and 13-16 grey */
        for (int q = 0; q < 4; ++q) {
            g.setColour((q & 1 ? GREY : OR).withAlpha(q & 1 ? 0.07f : 0.13f));
            g.fillRect(SX + (float)q * 4.0f * SW - 1.0f, row.getY(), 4.0f * SW, row.getHeight() - 2.0f);
        }
        for (int k = 0; k < 16; ++k) {
            const int s = page * 16 + k;
            const Step &st = tr.s[s];
            const juce::Rectangle<float> r(SX + (float)k * SW + 2.0f, row.getY() + 3.0f, SW - 6.0f, row.getHeight() - 8.0f);
            const float aa = a * (s < tr.length ? 1.0f : 0.3f);
            const juce::Colour beat = (k / 4) & 1 ? GREY : OR;
            juce::Path b;
            b.addRectangle(r);
            glowStroke(g, b, beat.withAlpha((k % 4 == 0 ? 0.75f : 0.4f) * aa), 1.0f);
            if (st.type == TRIG_NOTE) {
                const int v = st.vel == 255 ? defVel(t) : st.vel;
                const auto f = r.reduced(4.0f);
                g.setColour(beat.withAlpha(0.18f * aa));
                g.fillRect(f);
                g.setColour((st.accent ? HOT : beat).withAlpha(0.95f * aa));
                g.fillRect(f.withTrimmedTop(f.getHeight() * (1.0f - juce::jlimit(0.08f, 1.0f, (float)v / 127.0f))));
            } else if (st.type == TRIG_LOCK) {
                g.setColour(HOT.withAlpha(0.7f * aa));
                g.fillRect(r.reduced(4.0f).removeFromBottom(4.0f));
            }
            bool anyLock = false;
            for (const auto &l : st.lock) anyLock = anyLock || l.p != 255;
            if (anyLock) { g.setColour(YEL.withAlpha(aa)); g.fillRect(r.getRight() - 9.0f, r.getY() + 4.0f, 5.0f, 5.0f); }
            if (st.type == TRIG_NOTE && (st.cond != C_NONE || st.retrig))   /* a condition, a retrig: a word on the step */
                dotText(g, st.cond != C_NONE ? juce::String(condText(st.cond, st.condA, st.condB)) : "R" + juce::String((int)RTR_RATES[juce::jmin<int>(st.rtrRate, 16)]),
                        r.reduced(5.0f, 6.0f).removeFromBottom(12.0f), 9.0f, juce::Colour(0xff0a0d10).withAlpha(aa), juce::Justification::centred, true);
            if (st.slide) { g.setColour(SAND.withAlpha(aa)); g.fillRect(r.getX() + 4.0f, r.getY() + 4.0f, 9.0f, 2.0f); }
            if (s == now && proc.engine().stepNow[t].load() >= 0 && (proc.ownPlay.load() || proc.hostPlaying.load())) {
                juce::Path n;
                n.addRectangle(r.expanded(1.5f));
                glowStroke(g, n, HOT, 1.6f);
            }
        }
    }
}

void Seq::mouseDown(const juce::MouseEvent &ev)
{
    grabKeyboardFocus();
    drag = at(ev.position);
    auto &e = proc.engine();
    switch (drag.what) {
    case H_PAGE: page = drag.a; break;
    case H_PAT: e.chainLen.store(0), e.queuePattern(drag.a); break;   /* (playing: at the end of the pattern) */
    case H_MUTE: e.muteMask.fetch_xor(1u << drag.a); break;
    case H_NAME:
        proc.selTrack.store(drag.a);
        if (ev.mods.isPopupMenu()) trackMenu(drag.a);
        break;
    case H_STEP: {
        const int t = drag.a, s = page * 16 + drag.b;
        if (ev.mods.isPopupMenu()) { stepMenu(t, s); drag = {}; break; }
        Step &st = seq(t).s[s];
        if (st.type == TRIG_NOTE) { st.clear(); drag = {}; }
        else { st.type = TRIG_NOTE; dragY = ev.position.y; dragVel = st.vel == 255 ? defVel(t) : st.vel; }
        break;
    }
    default: break;
    }
    repaint();
}

void Seq::mouseDrag(const juce::MouseEvent &ev)
{
    if (drag.what != H_STEP) return;
    Step &st = seq(drag.a).s[page * 16 + drag.b];
    if (std::fabs(ev.position.y - dragY) < 3.0f) return;
    st.vel = (uint8_t)juce::jlimit(1, 127, dragVel + (int)std::lround((dragY - ev.position.y) * 0.8f));
    repaint();
}

void Seq::mouseDoubleClick(const juce::MouseEvent &ev)
{
    const auto w = at(ev.position);
    if (w.what == H_NAME) proc.audition(w.a, (int)std::lround(proc.param(pidx(w.a, TP_T_NOTE))->get() * 127.0f));
}

void Seq::stepMenu(int t, int s)
{
    const Step &st = seq(t).s[s];
    juce::PopupMenu m;
    m.addSectionHeader("T" + juce::String(t + 1) + " STEP " + juce::String(s + 1));
    m.addItem(1, "Accent", true, st.accent != 0);
    m.addItem(2, "Slide", true, st.slide != 0);
    m.addItem(3, "Trigless lock", st.type != TRIG_LOCK);
    m.addItem(4, "Velocity: track's default", st.vel != 255);
    juce::PopupMenu c, pc, ab, fp, ge, rt, rl;
    const auto &cl = condList();
    const int cur = condIndex(st.cond, st.condA, st.condB);
    for (int i = 0; i < (int)cl.size(); ++i) {
        auto &to = cl[(size_t)i].cond == C_PCT ? pc : cl[(size_t)i].cond == C_AB ? ab : cl[(size_t)i].cond == C_FILLPCT ? fp
                   : cl[(size_t)i].cond == C_GE || cl[(size_t)i].cond == C_LT ? ge : c;
        to.addItem(1000 + i, i == 0 ? juce::String("None") : juce::String(condText(cl[(size_t)i].cond, cl[(size_t)i].a, cl[(size_t)i].b)), true, i == cur);
    }
    c.addSubMenu("Probability", pc), c.addSubMenu("A:B", ab), c.addSubMenu("FILL with probability", fp), c.addSubMenu("From / until loop N", ge);
    m.addSubMenu("Condition" + (cur ? ": " + juce::String(condText(st.cond, st.condA, st.condB)) : juce::String()), c);
    rt.addItem(2000, "Off", true, !st.retrig);
    for (int i = 0; i < 17; ++i) rt.addItem(2001 + i, "1/" + juce::String((int)RTR_RATES[i]), true, st.retrig && st.rtrRate == i);
    m.addSubMenu("Retrig", rt);
    for (int q : {2, 4, 8, 12, 16, 32, 64}) rl.addItem(2100 + q, juce::String((float)q * 0.25f, 1) + " steps", true, st.rtrLen == q);
    m.addSubMenu("Retrig length", rl);
    m.addItem(5, "Clear locks");
    m.addItem(6, "Clear");
    juce::Component::SafePointer<Seq> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self, t, s](int r) {
        if (self == nullptr || r <= 0) return;
        Step &x = self->seq(t).s[s];
        if (r >= 1000) {
            if (x.type == TRIG_NONE) x.type = TRIG_NOTE;
            if (r < 2000) { const auto d = condList()[(size_t)(r - 1000)]; x.condA = d.a, x.condB = d.b, x.cond = d.cond; }
            else if (r == 2000) x.retrig = 0;
            else if (r < 2100) x.rtrRate = (uint8_t)(r - 2001), x.retrig = 1;
            else x.rtrLen = (uint8_t)(r - 2100);
            self->repaint();
            return;
        }
        switch (r) {
        case 1: x.accent = x.accent ? 0 : 1; break;
        case 2: x.slide = x.slide ? 0 : 1; break;
        case 3: x.type = TRIG_LOCK; break;
        case 4: x.vel = 255; break;
        case 5: for (auto &l : x.lock) l.p = 255; break;
        case 6: x.clear(); break;
        default: break;
        }
        self->repaint();
    });
}

void Seq::trackMenu(int t)
{
    const auto &tr = seq(t);
    juce::PopupMenu m, len;
    m.addSectionHeader("T" + juce::String(t + 1));
    for (int l : {8, 16, 24, 32, 48, 64}) len.addItem(100 + l, juce::String(l) + " steps", true, tr.length == l);
    m.addSubMenu("Length", len);
    m.addItem(1, "Copy");
    m.addItem(2, "Paste", clip);
    m.addItem(3, "Clear");
    juce::Component::SafePointer<Seq> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self, t](int r) {
        if (self == nullptr || r <= 0) return;
        auto &x = self->seq(t);
        if (r > 100) x.length = (uint8_t)(r - 100);
        else if (r == 1) { self->copied = x; self->clip = true; }
        else if (r == 2) x = self->copied;
        else if (r == 3) { for (auto &s : x.s) s.clear(); }
        self->repaint();
    });
}

bool Seq::keyPressed(const juce::KeyPress &k)
{
    if (k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey) {
        page = juce::jlimit(0, 3, page + (k == juce::KeyPress::leftKey ? -1 : 1));
        repaint();
        return true;
    }
    return onKey ? onKey(k) : false;
}

void Seq::timerCallback()
{
    auto &e = proc.engine();
    double s = (double)e.patIndex.load() * 7.0 + (double)e.muteMask.load() * 3.0 + (double)proc.selTrack.load();
    for (int t = 0; t < NTR; ++t) s += (double)e.stepNow[t].load() * (double)(t + 1) * 101.0;
    if (s != sum || ++tick % 10 == 0) repaint();
    sum = s;
}
} // namespace dgui
