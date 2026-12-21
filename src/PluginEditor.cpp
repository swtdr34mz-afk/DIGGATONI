/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DIGGATONI) */
#include "PluginEditor.h"
#include "WindowSize.h"
#include "../common/SwtdHelp.h"
#include "../common/SwtdWelcome.h"
#include "Presets.h"

namespace dgui
{
juce::Rectangle<float> Bar::box(int b) const
{
    if (b == 4) return {168.0f, 7.0f, 34.0f, (float)H - 14.0f};    /* the sound: back, its name (the list), next, SAVE */
    if (b == 5) return {206.0f, 7.0f, 264.0f, (float)H - 14.0f};
    if (b == 6) return {474.0f, 7.0f, 34.0f, (float)H - 14.0f};
    if (b == 7) return {512.0f, 7.0f, 58.0f, (float)H - 14.0f};
    if (b == 8) return {574.0f, 7.0f, 58.0f, (float)H - 14.0f};   /* KIT: all sixteen sounds */
    if (b >= 2) return {650.0f + (float)(b - 2) * 104.0f, 7.0f, 96.0f, (float)H - 14.0f};   /* the views */
    return {(float)Panel::W - (b == 0 ? 112.0f : 58.0f), 7.0f, 46.0f, (float)H - 14.0f};
}

void Bar::paint(juce::Graphics &g)
{
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2a2220), 0, 0, juce::Colour(0xff141010), 0, (float)H, false));
    g.fillRect(0.0f, 0.0f, (float)Panel::W, (float)H);
    g.setColour(juce::Colour(0xff080606));
    g.fillRect(0.0f, (float)H - 2.0f, (float)Panel::W, 2.0f);
    g.setColour(juce::Colour(0xff3fdacf));
    g.setFont(font(19.0f, true));
    g.drawText("DIGGATONI", juce::Rectangle<float>(18.0f, 0.0f, 300.0f, (float)H), juce::Justification::centredLeft);
    for (int b = 4; b < 9; ++b) {   /* the sound's strip, KIT */
        auto r = box(b);
        g.setGradientFill(juce::ColourGradient(b == 5 ? juce::Colour(0xff0d1416) : juce::Colour(0xff3a3530), r.getX(), r.getY(),
                                               b == 5 ? juce::Colour(0xff081012) : juce::Colour(0xff26221e), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(juce::Colour(0xff0c0b0a));
        g.drawRoundedRectangle(r, 5.0f, 1.2f);
        if (b == 5) {
            g.setColour(juce::Colour(0xff3fdacf).withAlpha(0.35f));
            g.drawRoundedRectangle(r.reduced(1.0f), 5.0f, 1.0f);
            g.setColour(juce::Colour(0xffaef4ff));
            g.setFont(font(15.0f, true));
            g.drawFittedText(preset, r.reduced(10.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour(juce::Colour(0xff6fa8a8));
            juce::Path tri;   /* (it opens a list) */
            tri.addTriangle(r.getRight() - 18.0f, r.getCentreY() - 3.0f, r.getRight() - 8.0f, r.getCentreY() - 3.0f, r.getRight() - 13.0f, r.getCentreY() + 3.0f);
            g.fillPath(tri);
        } else {
            g.setColour(juce::Colour(0xffeae2d2));
            g.setFont(font(b == 7 ? 15.0f : 17.0f, true));
            g.drawText(b == 4 ? "<" : b == 6 ? ">" : b == 7 ? "SAVE" : "KIT", r, juce::Justification::centred);
        }
    }
    g.setColour(juce::Colour(0xffd8cfc2));
    g.setFont(font(15.0f, true));
    g.drawText("SIZE", juce::Rectangle<float>((float)Panel::W - 190.0f, 0, 66, (float)H), juce::Justification::centredRight);
    for (int b = 0; b < 4; ++b) {
        auto r = box(b);
        const bool lit = (b == 2 && view == 1) || (b == 3 && view == 2);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3530), r.getX(), r.getY(), juce::Colour(0xff26221e), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(juce::Colour(0xff0c0b0a));
        g.drawRoundedRectangle(r, 5.0f, 1.2f);
        g.setColour(juce::Colour(0xffeae2d2));
        if (lit) {
            g.setColour(juce::Colour(0xff3fdacf).withAlpha(0.85f));
            g.drawRoundedRectangle(r.reduced(1.0f), 5.0f, 1.6f);
        }
        g.setColour(lit ? juce::Colour(0xffaef4ff) : juce::Colour(0xffeae2d2));
        g.setFont(font(b >= 2 ? 15.0f : 17.0f, true));
        g.drawText(b == 0 ? "A-" : b == 1 ? "A+" : b == 2 ? (view == 1 ? "PANEL" : "SOUND") : (view == 2 ? "PANEL" : "SEQ"), r, juce::Justification::centred);
    }
}

void Bar::mouseDown(const juce::MouseEvent &e)
{
    const auto p = e.position;
    for (int b = 0; b < 2; ++b)
        if (box(b).contains(p) && onSize)
            onSize(b == 0 ? -0.1f : 0.1f);
    for (int b = 4; b < 9; ++b)
        if (box(b).contains(p) && onPreset)
            onPreset(b - 4);
    for (int b = 2; b < 4; ++b)
        if (box(b).contains(p)) {
            const int want = b - 1;
            view = view == want ? 0 : want;
            repaint();
            if (onView) onView();
        }
}
} // namespace dgui

DgEditor::DgEditor(DgProcessor &p) : AudioProcessorEditor(p), proc(p), panel(p), sound(p), seqView(p)
{
    addAndMakeVisible(bar);
    addAndMakeVisible(holder);
    holder.addAndMakeVisible(panel);
    holder.addChildComponent(sound);
    holder.addChildComponent(seqView);
    sound.onKey = [this](const juce::KeyPress &k) { return panel.keyPressed(k); };
    seqView.onKey = [this](const juce::KeyPress &k) { return panel.keyPressed(k); };
    bar.onView = [this] {
        sound.setVisible(bar.view == 1);
        seqView.setVisible(bar.view == 2);
        panel.setVisible(bar.view == 0);
        if (bar.view == 1) sound.grabKeyboardFocus(); else if (bar.view == 2) seqView.grabKeyboardFocus();
        proc.uiView.store(bar.view);   /* it opens again where it was left */
    };
    if (const char *v = std::getenv("DG_VIEW")) proc.uiView.store(juce::jlimit(0, 2, std::atoi(v)));   /* (the snapshot tool's) */
    if (const char *m = std::getenv("DG_MACH")) {   /* (the snapshot tool's: track 1 on this machine, RIFT on) */
        proc.param(td::gidx(td::G_OS))->setValueNotifyingHost(1.0f);
        const int mi = juce::jlimit(0, td::NMACH - 1, std::atoi(m));
        proc.param(td::pidx(0, td::TP_MACH))->setValueNotifyingHost(td::choiceValue(mi, td::NMACH));
        for (int k = 0; k < 32; ++k) proc.param(td::pidx(0, td::TP_SYN0 + k))->setValueNotifyingHost(td::SYN_DEF[mi][k]);
    }
    if (const char *pg = std::getenv("DG_PAGE")) panel.page = (dgui::Panel::Page)juce::jlimit(0, (int)dgui::Panel::NPAGE - 1, std::atoi(pg));   /* (the snapshot tool's) */
    if (proc.uiView.load() != 0) { bar.view = juce::jlimit(0, 2, proc.uiView.load()); bar.onView(); }
    addAndMakeVisible(kofi);
    addAndMakeVisible(help);
    tips.setFinder([](juce::Component &c, juce::Point<int>) {
        swtd::Found f;
        f.param = dgui::Panel::tipParam(c, f.label);
        return f;
    });
    bar.onPreset = [this](int a) { presetAction(a); };
    panel.onSound = [this](int a) {   /* the panel's PRESET key: the list; FUNC + it or YES: SAVE; FUNC + NO: RELOAD */
        if (a == 0) presetAction(4);   /* PRESET/KIT: the kit menu (the track's sound in it) */
        else if (a == 1) presetAction(3);
        else presetReload();
    };
    ticker.f = [this] { presetLabel(); };
    ticker.startTimerHz(10);
    presetLabel();
    /* the first start: the welcome card (an instrument to learn: INIT, three SIGNATURE sounds, show yours on Discord) */
    welcome::firstRun("DIGGATONI", dgp::folder().getChildFile(".here").existsAsFile());
    dgp::folder().getChildFile(".here").replaceWithText("1");
    if (welcome::pending("DIGGATONI") && std::getenv("DG_NOWELCOME") == nullptr) {
        auto *c = new welcome::Card({"DIGGATONI", "DIGGATONI", {"SIGNATURE POLY", "SIGNATURE PAD", "SIGNATURE BASS"}, juce::Colour(0xff3fdacf)});
        juce::Component::SafePointer<DgEditor> self(this);   /* (MSVC: not built inside the lambda) */
        c->onClose = [self] { welcome::seen("DIGGATONI"); juce::MessageManager::callAsync([self] { if (self) self->welcomeCard.reset(); }); };
        welcomeCard.reset(c);
        addAndMakeVisible(c);
    }
    zoom = std::make_unique<szoom::Driver>(holder, panel, (float)dgui::Panel::W, (float)dgui::Panel::H, juce::Colour(0xffff6a2c),
                                           juce::Colour(0xff0b0a0a), &panel.sharp);
    zoom->setSections(panel.zoomSections());
    const double W = dgui::Panel::W, H = dgui::Panel::H + dgui::Bar::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    const double fit = juce::jlimit(0.4, 2.0, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    const double kept = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet.load();
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * fit), (int)(H * fit));
    if (auto *c = getConstrainer())
        c->setFixedAspectRatio(W / H);
    /* the first time: at most 100 %, at most ~70 % of the screen (hosts add their own frame) */
    double s = keptSet ? kept : winsize::last(juce::jmin(1.0, fit * 0.72));
    s = juce::jlimit(0.4, fit, s);
    bar.onSize = [this, fit](float d) {
        const double sc = juce::jlimit(0.4, fit, (double)getWidth() / dgui::Panel::W + d);
        setSize((int)std::lround(dgui::Panel::W * sc), (int)std::lround((dgui::Panel::H + dgui::Bar::H) * sc));
    };
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    swtd::fitToScreen(*this);
}

DgEditor::~DgEditor() { winsize::remember((double)proc.uiScale.load()); }

void DgEditor::resized()
{
    const float s = (float)getWidth() / (float)dgui::Panel::W;
    const int bh = (int)std::lround(dgui::Bar::H * s);
    bar.setTransform(juce::AffineTransform::scale(s));
    bar.setBounds(0, 0, dgui::Panel::W, dgui::Bar::H);
    holder.setBounds(0, bh, getWidth(), juce::jmax(1, getHeight() - bh));
    panel.setBounds(0, 0, dgui::Panel::W, dgui::Panel::H);
    if (zoom)
        zoom->resized();
    for (auto *v : {(juce::Component *)&sound, (juce::Component *)&seqView}) {
        v->setBounds(0, 0, dgui::Panel::W, dgui::Panel::H);
        v->setTransform(panel.getTransform());
    }
    if (welcomeCard)
        welcomeCard->setBounds(getLocalBounds());
    /* Ko-fi: on the bar, between the hint and SIZE, as tall as the A- / A+ keys */
    {   /* ? and Ko-fi: a pair, centred in the free space between the views and SIZE, as tall as the A- / A+ keys */
        const float mid = ((float)dgui::Panel::W - 190.0f + 858.0f) * 0.5f;
        help.setBounds(juce::Rectangle<float>((mid - 34.0f - 15.0f) * s, 8.0f * s, 30.0f * s, 30.0f * s).toNearestInt());
        kofi.setBounds(juce::Rectangle<float>((mid + 34.0f - 15.0f) * s, 8.0f * s, 30.0f * s, 30.0f * s).toNearestInt());
    }
    if (!sized)
        return;
    proc.uiScale.store(s);
    proc.uiScaleSet.store(true);
    winsize::remember((double)s);
}

/* ------------------------------------------------------------------------------------------- the sound's strip --- */
void DgEditor::presetLabel()
{
    const int t = juce::jlimit(0, td::NTR - 1, proc.selTrack.load());
    const auto n = proc.presetName[t].isEmpty() ? juce::String("(UNSAVED)") : proc.presetName[t];
    const auto s = "T" + juce::String(t + 1).paddedLeft('0', 2) + "  " + n.toUpperCase();
    if (s != bar.preset) {
        bar.preset = s;
        bar.repaint();
    }
}

void DgEditor::presetReload()
{
    const int t = juce::jlimit(0, td::NTR - 1, proc.selTrack.load());
    const auto name = proc.presetName[t];
    for (const auto &f : dgp::factory())
        if (name == f.name) {
            dgp::applyFactory(proc, t, f);
            panel.message("RELOAD", name.toUpperCase());
            return;
        }
    for (const auto &e : dgp::own())
        if (e.file.getFileNameWithoutExtension() == name)
            if (auto x = juce::XmlDocument::parse(e.file); x && dgp::applyXml(proc, t, *x)) {
                panel.message("RELOAD", name.toUpperCase());
                return;
            }
    panel.message("RELOAD", "NO SAVED SOUND");
}

void DgEditor::presetStep(int dir)
{
    const int t = juce::jlimit(0, td::NTR - 1, proc.selTrack.load());
    const auto &fac = dgp::factory();
    const auto mine = dgp::own();
    const int total = (int)fac.size() + (int)mine.size();
    int at = -1;
    for (int i = 0; i < (int)fac.size(); ++i)
        if (proc.presetName[t] == fac[(size_t)i].name) at = i;
    for (int i = 0; i < (int)mine.size(); ++i)
        if (proc.presetName[t] == mine[(size_t)i].file.getFileNameWithoutExtension()) at = (int)fac.size() + i;
    const int to = ((at < 0 ? (dir > 0 ? -1 : 0) : at) + dir + total) % total;
    if (to < (int)fac.size()) {
        dgp::applyFactory(proc, t, fac[(size_t)to]);
        proc.presetName[t] = fac[(size_t)to].name;
    } else if (auto x = juce::XmlDocument::parse(mine[(size_t)(to - (int)fac.size())].file); x && dgp::applyXml(proc, t, *x)) {
        proc.presetName[t] = mine[(size_t)(to - (int)fac.size())].file.getFileNameWithoutExtension();
    }
    panel.repaint();
}

void DgEditor::presetAction(int a)
{
    const int t = juce::jlimit(0, td::NTR - 1, proc.selTrack.load());
    if (a == 0 || a == 2) {
        presetStep(a == 0 ? -1 : 1);
        return;
    }
    auto sp = juce::Component::SafePointer<DgEditor>(this);
    if (a == 3) {   /* SAVE: a name, into the preset folder (a sub-folder by "Bass/Name") */
        auto *w = new juce::AlertWindow("SAVE SOUND", "Track " + juce::String(t + 1) + ": a name (a folder first makes a category: Bass/Deep Sub)", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor("name", proc.presetName[t].startsWith("SIGNATURE") || proc.presetName[t] == "INIT PATCH" ? juce::String() : proc.presetName[t]);
        w->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
        w->addButton("CANCEL", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        w->enterModalState(true, juce::ModalCallbackFunction::create([sp, w, t](int r) {
            if (!sp || r != 1) return;
            auto name = w->getTextEditorContents("name").trim().replaceCharacters("\\:*?\"<>|", "_________");
            if (name.isEmpty()) return;
            auto f = dgp::folder().getChildFile(name + ".dgsnd");
            f.getParentDirectory().createDirectory();
            if (auto x = dgp::toXml(sp->proc, t, f.getFileNameWithoutExtension()); x && x->writeTo(f))
                sp->proc.presetName[t] = f.getFileNameWithoutExtension();
        }), true);
        return;
    }
    if (a == 4) {   /* KIT: all sixteen tracks and the effects; PERFORM KIT */
        kitMenu();
        return;
    }
    /* the list: INIT, the SIGNATURE sounds, the player's own (by folder), then the folder itself */
    juce::PopupMenu m;
    const auto &fac = dgp::factory();
    m.addSectionHeader("TRACK " + juce::String(t + 1));
    for (int i = 0; i < (int)fac.size(); ++i) {
        if (i == 1) m.addSectionHeader("SIGNATURE");
        m.addItem(1 + i, fac[(size_t)i].name, true, proc.presetName[t] == fac[(size_t)i].name);
    }
    const auto mine = dgp::own();
    if (!mine.empty()) {
        m.addSectionHeader("YOUR SOUNDS");
        std::vector<juce::String> cats;
        int cur = -1;
        for (size_t i = 0; i < mine.size(); ++i) {
            cats.push_back(mine[i].category);
            if (mine[i].file.getFileNameWithoutExtension() == proc.presetName[t]) cur = (int)i;
        }
        swtd::presets::addGrouped(m, cats, cur, [&](juce::PopupMenu &menu, int i) {
            menu.addItem(100 + i, mine[(size_t)i].file.getFileNameWithoutExtension(), true, i == cur);
        });
    }
    m.addSeparator();
    m.addItem(90, "Import a sound...");
    m.addItem(91, "Open the preset folder");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&bar).withTargetScreenArea(
                        bar.localAreaToGlobal(bar.box(5).toNearestInt())),
                    [sp, t, mine](int r) {
                        if (!sp || r == 0) return;
                        auto &p = sp->proc;
                        const auto &fac = dgp::factory();
                        if (r >= 1 && r <= (int)fac.size()) {
                            dgp::applyFactory(p, t, fac[(size_t)r - 1]);
                            p.presetName[t] = fac[(size_t)r - 1].name;
                        } else if (r >= 100 && r - 100 < (int)mine.size()) {
                            const auto &f = mine[(size_t)r - 100].file;
                            if (auto x = juce::XmlDocument::parse(f); x && dgp::applyXml(p, t, *x))
                                p.presetName[t] = f.getFileNameWithoutExtension();
                        } else if (r == 91) {
                            dgp::folder().startAsProcess();
                        } else if (r == 90) {
                            auto ch = std::make_shared<juce::FileChooser>("Import a DIGGATONI sound", juce::File(), "*.dgsnd");
                            ch->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [sp, t, ch](const juce::FileChooser &fc) {
                                const auto f = fc.getResult();
                                if (!sp || !f.existsAsFile()) return;
                                auto to = dgp::folder().getChildFile(f.getFileName());
                                f.copyFileTo(to);
                                if (auto x = juce::XmlDocument::parse(to); x && dgp::applyXml(sp->proc, t, *x))
                                    sp->proc.presetName[t] = to.getFileNameWithoutExtension();
                            });
                        }
                        sp->panel.repaint();
                    });
}

/* ----------------------------------------------------------------------------------------------- the kits --- */
static juce::File kitFolder()
{
    auto f = swtd::folder::of("DIGGATONI").getChildFile("Kits");
    f.createDirectory();
    return f;
}

void DgEditor::kitMenu()
{
    auto sp = juce::Component::SafePointer<DgEditor>(this);
    juce::PopupMenu m;
    const int pat = proc.engine().patIndex.load();
    m.addSectionHeader("KIT: " + proc.kitName.toUpperCase() + "  (PATTERN A" + juce::String(pat + 1).paddedLeft('0', 2) + ")");
    m.addItem(1, "INIT KIT");
    const auto mine = swtd::presets::scan(kitFolder(), "*.dgkit");
    if (!mine.empty()) {
        m.addSectionHeader("YOUR KITS");
        std::vector<juce::String> cats;
        for (auto &e : mine) cats.push_back(e.category);
        swtd::presets::addGrouped(m, cats, -1, [&](juce::PopupMenu &menu, int i) {
            menu.addItem(100 + i, mine[(size_t)i].file.getFileNameWithoutExtension(), true, mine[(size_t)i].file.getFileNameWithoutExtension() == proc.kitName);
        });
    }
    m.addSeparator();
    m.addItem(2, "Save the kit...");
    m.addItem(3, "PERFORM KIT (the sounds stay when the pattern changes)", true, proc.perform.load());
    m.addItem(6, "The track's sound...");
    m.addSeparator();
    m.addItem(4, "Import a kit...");
    m.addItem(5, "Open the kit folder");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&bar).withTargetScreenArea(bar.localAreaToGlobal(bar.box(8).toNearestInt())),
                    [sp, mine](int r) {
                        if (!sp || r == 0) return;
                        auto &p = sp->proc;
                        auto loadFile = [sp](const juce::File &f) {
                            auto x = juce::XmlDocument::parse(f);
                            if (!x || !x->hasTagName("DIGGATONI_KIT")) return;
                            const auto &defs = td::params();
                            sp->proc.applyKit([&](int i, float def) { return (float)x->getDoubleAttribute(defs[(size_t)i].id, def); });
                            juce::StringArray pn;
                            pn.addTokens(x->getStringAttribute("sounds"), "|", "");
                            for (int t = 0; t < td::NTR; ++t) sp->proc.presetName[t] = t < pn.size() ? pn[t] : juce::String();
                            sp->proc.kitName = f.getFileNameWithoutExtension();
                            sp->panel.message("KIT", sp->proc.kitName.toUpperCase());
                        };
                        if (r == 1) {
                            p.applyKit([](int, float def) { return def; });
                            for (auto &n : p.presetName) n = {};
                            p.kitName = "INIT KIT";
                            sp->panel.message("KIT", "INIT KIT");
                        } else if (r >= 100 && r - 100 < (int)mine.size()) {
                            loadFile(mine[(size_t)r - 100].file);
                        } else if (r == 3) {
                            p.perform.store(!p.perform.load());
                            sp->panel.message("PERFORM KIT", p.perform.load() ? "ON" : "OFF");
                        } else if (r == 6) {
                            sp->presetAction(1);
                        } else if (r == 5) {
                            kitFolder().startAsProcess();
                        } else if (r == 4) {
                            auto ch = std::make_shared<juce::FileChooser>("Import a DIGGATONI kit", juce::File(), "*.dgkit");
                            ch->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [sp, ch, loadFile](const juce::FileChooser &fc) {
                                const auto f = fc.getResult();
                                if (!sp || !f.existsAsFile()) return;
                                auto to = kitFolder().getChildFile(f.getFileName());
                                f.copyFileTo(to);
                                loadFile(to);
                            });
                        } else if (r == 2) {
                            auto *w = new juce::AlertWindow("SAVE KIT", "All sixteen tracks and the effects: a name (a folder first makes a category: Drums/Dusty)", juce::MessageBoxIconType::NoIcon);
                            w->addTextEditor("name", p.kitName == "INIT KIT" ? juce::String() : p.kitName);
                            w->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
                            w->addButton("CANCEL", 0, juce::KeyPress(juce::KeyPress::escapeKey));
                            w->enterModalState(true, juce::ModalCallbackFunction::create([sp, w](int res) {
                                if (!sp || res != 1) return;
                                auto name = w->getTextEditorContents("name").trim().replaceCharacters("\\:*?\"<>|", "_________");
                                if (name.isEmpty()) return;
                                auto f = kitFolder().getChildFile(name + ".dgkit");
                                f.getParentDirectory().createDirectory();
                                if (auto x = sp->proc.kitXml(f.getFileNameWithoutExtension()); x && x->writeTo(f)) {
                                    sp->proc.kitName = f.getFileNameWithoutExtension();
                                    sp->panel.message("KIT SAVED", sp->proc.kitName.toUpperCase());
                                }
                            }), true);
                        }
                    });
}
