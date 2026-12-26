#pragma once
#include "Editors.h"

namespace sr
{
class OscPanel : public juce::Component
{
public:
    OscPanel(SpacialRunnerProcessor& p, int i)
        : index(i), power(p, oscId(i, "on")), oct(p, oscId(i, "oct")), semi(p, oscId(i, "semi")), unison(p, oscId(i, "unison")),
          wave(p, oscId(i, "wave"), waveNames()), warp(p, oscId(i, "warp"), warpNames()), display(p, i),
          phase(p, oscId(i, "phase"), "Phase")
    {
        const char* labels[] { "Level", "Pan", "WT Pos", "Warp", "Fine", "Detune", "Blend", "Rand" };
        for (int k = 0; k < numOscKnobs; ++k)
        {
            knobs[(size_t) k] = std::make_unique<Knob>(p, oscId(i, oscKnobId(k)), labels[k], i * numOscKnobs + k);
            addAndMakeVisible(*knobs[(size_t) k]);
        }
        for (juce::Component* c : std::initializer_list<juce::Component*> { &power, &oct, &semi, &unison, &wave, &warp, &display, &phase })
            addAndMakeVisible(c);
    }
    void paint(juce::Graphics& g) override
    {
        drawPanel(g, getLocalBounds().toFloat(), "OSC " + juce::String(index + 1));
        g.setColour(col::text.withAlpha(0.7f));
        g.setFont(juce::FontOptions(10.f));
        g.drawText("Oct", 8, 52, 70, 10, juce::Justification::centredLeft);
        g.drawText("Semi", 82, 52, 70, 10, juce::Justification::centredLeft);
        g.drawText("Unison", 156, 52, 70, 10, juce::Justification::centredLeft);
    }
    void resized() override
    {
        power.setBounds(6, 4, 22, 22);
        wave.setBounds(90, 5, getWidth() - 98, 20);
        oct.setBounds(8, 30, 70, 21);
        semi.setBounds(82, 30, 70, 21);
        unison.setBounds(156, 30, 68, 21);
        display.setBounds(8, 64, getWidth() - 16, 96);
        const int cell = (getWidth() - 8) / 5;
        const int order1[] { oWtPos, oDetune, oBlend, oPan, oLevel };
        for (int c = 0; c < 5; ++c) knobs[(size_t) order1[c]]->setBounds(4 + c * cell, 164, cell, 56);
        phase.setBounds(4, 222, cell, 56);
        knobs[oRand]->setBounds(4 + cell, 222, cell, 56);
        warp.setBounds(4 + cell * 2, 236, cell * 2 - 4, 22);
        knobs[oWarp]->setBounds(4 + cell * 4, 222, cell, 56);
        knobs[oFine]->setBounds(4 + cell * 2, 260, cell, 36);
    }
    void refresh() { display.repaint(); }
private:
    int index;
    Toggle power;
    Stepper oct, semi, unison;
    Combo wave, warp;
    WaveDisplay display;
    Knob phase;
    std::array<std::unique_ptr<Knob>, numOscKnobs> knobs;
};

class SubPanel : public juce::Component
{
public:
    explicit SubPanel(SpacialRunnerProcessor& p)
        : power(p, "sub_on"), wave(p, "sub_wave", { "Sine", "Triangle", "Saw", "Square" }), oct(p, "sub_oct"),
          pan(p, "sub_pan", "Pan"), level(p, "sub_level", "Level")
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &power, &wave, &oct, &pan, &level })
            addAndMakeVisible(c);
    }
    void paint(juce::Graphics& g) override
    {
        drawPanel(g, getLocalBounds().toFloat());
        g.setColour(col::text);
        g.setFont(juce::FontOptions(11.f));
        g.drawText("SUB", 0, 34, getWidth(), 14, juce::Justification::centred);
        g.drawText("Octave", 0, 116, getWidth(), 14, juce::Justification::centred);
    }
    void resized() override
    {
        power.setBounds(8, 4, 22, 22);
        wave.setBounds(3, 56, getWidth() - 6, 22);
        oct.setBounds(2, 92, getWidth() - 4, 22);
        pan.setBounds(4, 150, getWidth() - 8, 60);
        level.setBounds(4, 222, getWidth() - 8, 60);
    }
private:
    Toggle power;
    Combo wave;
    Stepper oct;
    Knob pan, level;
};

class FilterPanel : public juce::Component
{
public:
    explicit FilterPanel(SpacialRunnerProcessor& p) : proc(p), power(p, "flt_on")
    {
        static const char* cats[] { "Normal", "Multi", "Flanges / Phaser", "Misc" };
        int lastCat = -1, id = 1;
        for (auto& d : filterDefs())
        {
            if (d.cat != lastCat) { lastCat = d.cat; type.addSectionHeading(cats[lastCat]); }
            type.addItem(d.name, id++);
        }
        attachment = std::make_unique<APVTS::ComboBoxAttachment>(p.apvts, "flt_type", type);
        const char* labels[] { "CUTOFF", "RES", "DRIVE", "FAT/VAR", "PAN", "MIX" };
        for (int k = 0; k < numFltKnobs; ++k)
        {
            knobs[(size_t) k] = std::make_unique<Knob>(p, fltKnobId(k), labels[k], destFilter + k);
            addAndMakeVisible(*knobs[(size_t) k]);
        }
        addAndMakeVisible(power);
        addAndMakeVisible(type);
    }
    void paint(juce::Graphics& g) override
    {
        drawPanel(g, getLocalBounds().toFloat(), "FILTER");
        const juce::Rectangle<float> r(8.f, 32.f, (float) getWidth() - 16.f, 92.f);
        g.setColour(col::deep);
        g.fillRoundedRectangle(r, 5.f);
        // Curva orientativa segun familia
        const auto& d = filterDefs()[(size_t) juce::jlimit(0, (int) filterDefs().size() - 1, juce::roundToInt(proc.getValue("flt_type")))];
        const float cut = proc.getValue("flt_cut"), res = proc.getValue("flt_res");
        juce::Path p;
        for (int i = 0; i <= 200; ++i)
        {
            const float x = (float) i / 200.f, oct = (x - cut) * 10.f;
            const float bell = std::exp(-oct * oct * 2.f);
            float v = 0.55f;
            switch (d.fam)
            {
                case Fam::high: v = 0.55f - juce::jmax(0.f, -oct) * 0.12f + bell * res * 0.4f; break;
                case Fam::band: case Fam::formant: v = 0.1f + std::exp(-oct * oct * (0.3f + res * 2.f)) * 0.65f; break;
                case Fam::notch: case Fam::reject: v = 0.55f - bell * 0.5f; break;
                case Fam::peak: case Fam::bandEq: v = 0.45f + bell * res * 0.5f; break;
                case Fam::comb: case Fam::flange: case Fam::combs: case Fam::distComb:
                    v = 0.45f + 0.3f * res * std::cos(2.f * pi * std::pow(2.f, oct)); break;
                case Fam::phaser: case Fam::fphaser: case Fam::allpasses:
                    v = 0.55f - 0.35f * std::pow(std::abs(std::sin(oct * (float) juce::jmax(2, d.a) * 0.6f)), 8.f) * bell; break;
                default: v = 0.55f - juce::jmax(0.f, oct) * 0.12f + bell * res * 0.4f; break;
            }
            const juce::Point<float> pt(r.getX() + x * r.getWidth(), r.getBottom() - juce::jlimit(0.02f, 0.98f, v) * r.getHeight());
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        g.setColour(col::accent);
        g.strokePath(p, juce::PathStrokeType(1.8f));
    }
    void resized() override
    {
        power.setBounds(6, 4, 22, 22);
        type.setBounds(getWidth() - 158, 5, 150, 22);
        const int cell = (getWidth() - 8) / 6;
        for (int k = 0; k < numFltKnobs; ++k) knobs[(size_t) k]->setBounds(4 + k * cell, 134, cell, 62);
    }
private:
    SpacialRunnerProcessor& proc;
    Toggle power;
    juce::ComboBox type;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
    std::array<std::unique_ptr<Knob>, numFltKnobs> knobs;
};

class EnvView : public juce::Component
{
public:
    EnvView(SpacialRunnerProcessor& p, int i) : display(p, i)
    {
        const char* ids[] { "a", "h", "d", "s", "r" };
        const char* labels[] { "Attack", "Hold", "Decay", "Sustain", "Release" };
        for (int k = 0; k < 5; ++k)
        {
            knobs[(size_t) k] = std::make_unique<Knob>(p, envId(i, ids[k]), labels[k]);
            addAndMakeVisible(*knobs[(size_t) k]);
        }
        addAndMakeVisible(display);
    }
    void resized() override
    {
        display.setBounds(2, 2, getWidth() - 4, getHeight() - 62);
        const int cell = getWidth() / 5;
        for (int k = 0; k < 5; ++k) knobs[(size_t) k]->setBounds(k * cell, getHeight() - 56, cell, 54);
    }
    EnvDisplay display;
private:
    std::array<std::unique_ptr<Knob>, 5> knobs;
};

class LfoView : public juce::Component
{
public:
    LfoView(SpacialRunnerProcessor& p, int i)
        : editor(p, i), sync(p, lfoId(i, "sync"), "Sync"), mode(p, lfoId(i, "mode"), { "Free", "Trig", "Env" }),
          div(p, lfoId(i, "div"), divNames()), rate(p, lfoId(i, "rate"), "Rate"), smooth(p, lfoId(i, "smooth"), "Smooth")
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &editor, &sync, &mode, &div, &rate, &smooth })
            addAndMakeVisible(c);
    }
    void resized() override
    {
        editor.setBounds(2, 2, getWidth() - 4, getHeight() - 62);
        const int y = getHeight() - 56;
        rate.setBounds(2, y, 40, 54);
        div.setBounds(46, y + 4, 62, 20);
        sync.setBounds(46, y + 28, 62, 20);
        mode.setBounds(114, y + 16, 62, 22);
        smooth.setBounds(getWidth() - 44, y, 42, 54);
    }
    CurveEditor editor;
private:
    Toggle sync;
    Combo mode, div;
    Knob rate, smooth;
};

// Pestana de modulador: clic para verlo, arrastrar a una perilla para asignar
class ModTab : public juce::TextButton
{
public:
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() > 5)
            if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor(this))
                if (! c->isDragAndDropActive()) c->startDragging("mod:" + juce::String(source), this);
    }
    int source = 0;
};

class ModPanel : public juce::Component
{
public:
    explicit ModPanel(SpacialRunnerProcessor& p)
    {
        for (int i = 0; i < 3; ++i)
        {
            envs[(size_t) i] = std::make_unique<EnvView>(p, i);
            lfos[(size_t) i] = std::make_unique<LfoView>(p, i);
            addChildComponent(*envs[(size_t) i]);
            addChildComponent(*lfos[(size_t) i]);
        }
        for (int i = 0; i < 6; ++i)
        {
            auto& t = tabs[(size_t) i];
            t.source = i + 1;
            t.setButtonText(sourceNames()[i + 1]);
            t.onClick = [this, i] { (i < 3 ? envSel : lfoSel) = i % 3; update(); };
            addAndMakeVisible(t);
        }
        update();
    }
    void paint(juce::Graphics& g) override { drawPanel(g, getLocalBounds().toFloat()); }
    void resized() override
    {
        const int cell = (getWidth() - 8) / 6;
        for (int i = 0; i < 6; ++i) tabs[(size_t) i].setBounds(4 + i * cell, 4, cell - 2, 22);
        update();
    }
    void refresh()
    {
        for (auto& e : envs) if (e->isVisible()) e->display.repaint();
    }
    void reload() { for (auto& l : lfos) l->editor.pull(); }

private:
    void update()
    {
        const int half = getWidth() / 2, quarter = (half - 8) / 2, heightAvail = getHeight() - 32;
        for (int i = 0; i < 3; ++i)
        {
            const int e = (i - envSel + 3) % 3, l = (i - lfoSel + 3) % 3; // posicion 0 = seleccionado
            envs[(size_t) i]->setVisible(e < 2);
            lfos[(size_t) i]->setVisible(l < 2);
            envs[(size_t) i]->setBounds(4 + e * quarter, 28, quarter, heightAvail);
            lfos[(size_t) i]->setBounds(half + 4 + l * quarter, 28, quarter, heightAvail);
            tabs[(size_t) i].setToggleState(i == envSel, juce::dontSendNotification);
            tabs[(size_t) i + 3].setToggleState(i == lfoSel, juce::dontSendNotification);
        }
    }
    std::array<ModTab, 6> tabs;
    std::array<std::unique_ptr<EnvView>, 3> envs;
    std::array<std::unique_ptr<LfoView>, 3> lfos;
    int envSel = 0, lfoSel = 0;
};

inline void showAddFxMenu(SpacialRunnerProcessor& proc, juce::Component& target)
{
    juce::PopupMenu m;
    const auto names = fxNames();
    for (int i = 1; i < numFxTypes; ++i) m.addItem(i, names[i]);
    auto* p = &proc;
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target), [p](int r) { if (r > 0) p->addEffect(r); });
}

// Tira inferior: chips reordenables por arrastre
class RackStrip : public juce::Component
{
public:
    explicit RackStrip(SpacialRunnerProcessor& p) : proc(p) {}
    std::function<void()> onOpen;

    void paint(juce::Graphics& g) override
    {
        drawPanel(g, getLocalBounds().toFloat());
        const int count = proc.getNumEffects();
        g.setColour(col::text);
        g.setFont(juce::FontOptions(13.f, juce::Font::bold));
        g.drawText("FX RACK (" + juce::String(count) + " / 50 SLOTS)   - rueda para desplazar", 10, 4, 500, 18, juce::Justification::centredLeft);
        for (int i = scroll; i <= juce::jmin(numSlots - 1, scroll + visible() - 1); ++i)
        {
            const auto r = chip(i).toFloat();
            const bool used = i < count;
            g.setColour(used ? col::deep : col::deep.withAlpha(0.4f));
            g.fillRoundedRectangle(r, 6.f);
            g.setColour(i == dragOver ? col::cyan : col::line);
            g.drawRoundedRectangle(r, 6.f, 1.f);
            g.setColour(col::text);
            if (i == count) { g.drawText("+ ADD EFFECT", r.toNearestInt(), juce::Justification::centred); continue; }
            if (! used) continue;
            const int type = juce::roundToInt(proc.getValue(fxId(i, "type")));
            const int mode = juce::roundToInt(proc.getValue(fxId(i, "mode")));
            const juce::String sub = type == fxDist ? distNames()[mode] : type == fxFilter ? filterNames()[mode] : juce::String();
            g.setFont(juce::FontOptions(12.f, juce::Font::bold));
            g.drawText(fxNames()[type].toUpperCase(), r.reduced(8.f, 3.f).withHeight(16.f).toNearestInt(), juce::Justification::centredLeft);
            g.setFont(juce::FontOptions(11.f));
            g.drawText(sub, r.reduced(8.f, 3.f).withTrimmedTop(16.f).withTrimmedRight(20.f).toNearestInt(), juce::Justification::centredLeft);
            const auto led = led_(i).toFloat();
            g.setColour(proc.getValue(fxId(i, "on")) > .5f ? col::accent : col::line);
            g.fillRoundedRectangle(led.reduced(2.f), 2.f);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override { from = slotAt(e.getPosition()); dragOver = -1; }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (from < 0 || from >= proc.getNumEffects() || e.getDistanceFromDragStart() < 6) return;
        dragOver = juce::jlimit(0, proc.getNumEffects() - 1, slotAt({ e.x, 40 }) < 0 ? from : slotAt({ e.x, 40 }));
        repaint();
    }
    void mouseUp(const juce::MouseEvent& e) override
    {
        const int count = proc.getNumEffects();
        if (dragOver >= 0) proc.moveEffect(from, dragOver);
        else if (from >= 0 && from == count) showAddFxMenu(proc, *this);
        else if (from >= 0 && from < count)
        {
            if (led_(from).contains(e.getPosition()))
                proc.setValue(fxId(from, "on"), proc.getValue(fxId(from, "on")) > .5f ? 0.f : 1.f);
            else if (onOpen) onOpen();
        }
        from = dragOver = -1;
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w2) override
    {
        const float delta = std::abs(w2.deltaX) > std::abs(w2.deltaY) ? w2.deltaX : w2.deltaY;
        scroll = juce::jlimit(0, numSlots - visible(), scroll + (delta < 0 ? 1 : -1));
        repaint();
    }
private:
    int visible() const { return 10; }
    juce::Rectangle<int> chip(int i) const
    {
        const int cell = (getWidth() - 12) / visible();
        return { 8 + (i - scroll) * cell, 26, cell - 6, getHeight() - 32 };
    }
    juce::Rectangle<int> led_(int i) const { const auto c = chip(i); return { c.getRight() - 20, c.getBottom() - 19, 16, 16 }; }
    int slotAt(juce::Point<int> p) const
    {
        for (int i = scroll; i < juce::jmin(numSlots, scroll + visible()); ++i)
            if (chip(i).contains(p)) return i;
        return -1;
    }
    SpacialRunnerProcessor& proc;
    int scroll = 0, from = -1, dragOver = -1;
};

class FxRow : public juce::Component
{
public:
    FxRow(SpacialRunnerProcessor& p, int i, int type) : index(i), title(fxNames()[type]), power(p, fxId(i, "on"))
    {
        const auto names = fxKnobNames(type);
        for (int k = 0; k < numFxKnobs; ++k)
        {
            knobs[(size_t) k] = std::make_unique<Knob>(p, fxId(i, "p" + juce::String(k + 1)), names[k], destFx + i * numFxKnobs + k);
            addAndMakeVisible(*knobs[(size_t) k]);
        }
        juce::StringArray modes;
        if (type == fxDist) modes = distNames();
        if (type == fxFilter) modes = filterNames();
        if (type == fxDelay) modes = { "Stereo", "Ping-Pong", "Sync Stereo", "Sync Ping-Pong" };
        if (type == fxComp) modes = { "OTT", "OTT Upward", "OTT Downward", "Single Band" };
        if (! modes.isEmpty())
        {
            mode.addItemList(modes, 1);
            attachment = std::make_unique<juce::ParameterAttachment>(*p.apvts.getParameter(fxId(i, "mode")),
                [this](float v) { mode.setSelectedItemIndex(juce::roundToInt(v), juce::dontSendNotification); });
            attachment->sendInitialUpdate();
            mode.onChange = [this] { attachment->setValueAsCompleteGesture((float) mode.getSelectedItemIndex()); };
            addAndMakeVisible(mode);
        }
        auto* proc = &p;
        up.onClick = [proc, i] { proc->moveEffect(i, i - 1); };
        down.onClick = [proc, i] { proc->moveEffect(i, i + 1); };
        remove.onClick = [proc, i] { proc->removeEffect(i); };
        for (juce::Component* c : std::initializer_list<juce::Component*> { &power, &up, &down, &remove })
            addAndMakeVisible(c);
    }
    void paint(juce::Graphics& g) override
    {
        drawPanel(g, getLocalBounds().toFloat().reduced(2.f));
        g.setColour(col::text);
        g.setFont(juce::FontOptions(13.f, juce::Font::bold));
        g.drawText(juce::String(index + 1) + ". " + title, 40, 8, 170, 18, juce::Justification::centredLeft);
    }
    void resized() override
    {
        power.setBounds(10, 8, 22, 22);
        mode.setBounds(40, 36, 170, 22);
        for (int k = 0; k < numFxKnobs; ++k) knobs[(size_t) k]->setBounds(230 + k * 100, 6, 70, 60);
        up.setBounds(getWidth() - 130, 22, 34, 24);
        down.setBounds(getWidth() - 92, 22, 34, 24);
        remove.setBounds(getWidth() - 48, 22, 34, 24);
    }
private:
    int index;
    juce::String title;
    Toggle power;
    juce::ComboBox mode;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    std::array<std::unique_ptr<Knob>, numFxKnobs> knobs;
    juce::TextButton up { "^" }, down { "v" }, remove { "X" };
};

class RackView : public juce::Component
{
public:
    explicit RackView(SpacialRunnerProcessor& p) : proc(p)
    {
        viewport.setViewedComponent(&list, false);
        viewport.setScrollBarsShown(true, false);
        add.onClick = [this] { showAddFxMenu(proc, add); };
        addAndMakeVisible(viewport);
        addAndMakeVisible(add);
    }
    void paint(juce::Graphics& g) override { drawPanel(g, getLocalBounds().toFloat(), "FX RACK"); }
    void resized() override
    {
        add.setBounds(getWidth() - 150, 5, 138, 22);
        viewport.setBounds(8, 32, getWidth() - 16, getHeight() - 40);
        layout();
    }
    void refresh() // llamado desde el timer: reconstruye solo si cambian los tipos
    {
        juce::String sig;
        const int count = proc.getNumEffects();
        for (int i = 0; i < count; ++i) sig << juce::roundToInt(proc.getValue(fxId(i, "type"))) << ",";
        if (sig == signature) return;
        signature = sig;
        rows.clear();
        for (int i = 0; i < count; ++i)
        {
            rows.push_back(std::make_unique<FxRow>(proc, i, juce::roundToInt(proc.getValue(fxId(i, "type")))));
            list.addAndMakeVisible(*rows.back());
        }
        layout();
    }
private:
    void layout()
    {
        const int width = viewport.getWidth() - 12;
        list.setSize(width, (int) rows.size() * 74);
        for (int i = 0; i < (int) rows.size(); ++i) rows[(size_t) i]->setBounds(0, i * 74, width, 74);
    }
    SpacialRunnerProcessor& proc;
    juce::TextButton add { "+ ADD EFFECT" };
    juce::Component list;
    juce::Viewport viewport;
    std::vector<std::unique_ptr<FxRow>> rows;
    juce::String signature { "?" };
};

class MatrixView : public juce::Component
{
public:
    explicit MatrixView(SpacialRunnerProcessor& p)
    {
        juce::StringArray dests;
        for (int d = 0; d < numDests; ++d) dests.add(destName(d));
        for (int i = 0; i < numRoutes; ++i)
        {
            auto& r = rows[(size_t) i];
            r.src = std::make_unique<Combo>(p, modId(i, "src"), sourceNames());
            r.dst = std::make_unique<Combo>(p, modId(i, "dst"), dests);
            r.amt.setSliderStyle(juce::Slider::LinearHorizontal);
            r.amt.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
            r.attachment = std::make_unique<APVTS::SliderAttachment>(p.apvts, modId(i, "amt"), r.amt);
            list.addAndMakeVisible(*r.src);
            list.addAndMakeVisible(*r.dst);
            list.addAndMakeVisible(r.amt);
        }
        viewport.setViewedComponent(&list, false);
        viewport.setScrollBarsShown(true, false);
        addAndMakeVisible(viewport);
    }
    void paint(juce::Graphics& g) override { drawPanel(g, getLocalBounds().toFloat(), "MOD MATRIX  (Source -> Destination -> Depth)"); }
    void resized() override
    {
        viewport.setBounds(8, 32, getWidth() - 16, getHeight() - 40);
        list.setSize(viewport.getWidth() - 12, numRoutes * 28);
        for (int i = 0; i < numRoutes; ++i)
        {
            rows[(size_t) i].src->setBounds(8, i * 28 + 2, 180, 23);
            rows[(size_t) i].dst->setBounds(200, i * 28 + 2, 300, 23);
            rows[(size_t) i].amt.setBounds(512, i * 28 + 2, list.getWidth() - 520, 23);
        }
    }
private:
    struct Row
    {
        std::unique_ptr<Combo> src, dst;
        juce::Slider amt;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };
    juce::Component list;
    juce::Viewport viewport;
    std::array<Row, numRoutes> rows;
};

class GlobalView : public juce::Component
{
public:
    explicit GlobalView(SpacialRunnerProcessor& p)
        : voices(p, "voices"), bend(p, "bend"), pitch(p, "pitch", "Pitch", destPitch), master(p, "master", "Master"),
          glide(p, "glide", "Glide")
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &voices, &bend, &pitch, &master, &glide })
            addAndMakeVisible(c);
    }
    void paint(juce::Graphics& g) override
    {
        drawPanel(g, getLocalBounds().toFloat(), "GLOBAL");
        g.setColour(col::text);
        g.drawText("Voces (POLY)", 40, 60, 140, 18, juce::Justification::centredLeft);
        g.drawText("Rango Pitch Bend", 220, 60, 140, 18, juce::Justification::centredLeft);
        g.drawText("DASTMAN  |  AUDIO RX LABS", 40, getHeight() - 36, 300, 18, juce::Justification::centredLeft);
    }
    void resized() override
    {
        voices.setBounds(40, 84, 100, 26);
        bend.setBounds(220, 84, 100, 26);
        pitch.setBounds(420, 60, 80, 90);
        master.setBounds(540, 60, 80, 90);
        glide.setBounds(660, 60, 80, 90);
    }
private:
    Stepper voices, bend;
    Knob pitch, master, glide;
};
}