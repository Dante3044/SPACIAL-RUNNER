#pragma once
#include "../PluginProcessor.h"
#include "../LookAndFeel/SpacialLookAndFeel.h"

namespace sr
{
using APVTS = juce::AudioProcessorValueTreeState;

// Perilla con asignacion de modulacion: clic derecho, arrastrar un modulador, Alt+arrastre = depth
class ModSlider : public juce::Slider, public juce::DragAndDropTarget
{
public:
    ModSlider(SpacialRunnerProcessor& p, int destination) : proc(p), dest(destination)
    {
        setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters(pi * 1.25f, pi * 2.75f, true);
    }
    void refresh()
    {
        if (dest < 0) return;
        float total = 0; bool any = false;
        for (int r = 0; r < numRoutes; ++r)
            if (matches(r)) { total += proc.getValue(modId(r, "amt")); any = true; }
        auto& props = getProperties();
        const bool had = props.contains("modAmt");
        if (any && (! had || std::abs((float) props["modAmt"] - total) > 0.001f)) { props.set("modAmt", total); repaint(); }
        if (! any && had) { props.remove("modAmt"); repaint(); }
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        depthRoute = -1;
        if (e.mods.isPopupMenu() && dest >= 0) { showMenu(); return; }
        if (e.mods.isAltDown() && dest >= 0)
        {
            for (int r = 0; r < numRoutes; ++r) if (matches(r)) depthRoute = r;
            if (depthRoute >= 0) { depthStart = proc.getValue(modId(depthRoute, "amt")); return; }
        }
        juce::Slider::mouseDown(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (depthRoute >= 0)
        {
            proc.setValue(modId(depthRoute, "amt"), juce::jlimit(-1.f, 1.f, depthStart - (float) e.getDistanceFromDragStartY() / 150.f));
            refresh();
            return;
        }
        if (! e.mods.isPopupMenu()) juce::Slider::mouseDrag(e);
    }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (depthRoute < 0 && ! e.mods.isPopupMenu()) juce::Slider::mouseUp(e);
        depthRoute = -1;
    }
    bool isInterestedInDragSource(const SourceDetails& d) override { return dest >= 0 && d.description.toString().startsWith("mod:"); }
    void itemDropped(const SourceDetails& d) override
    {
        proc.addRoute(d.description.toString().substring(4).getIntValue(), dest, 0.3f);
        refresh();
    }

private:
    bool matches(int r) const
    {
        return juce::roundToInt(proc.getValue(modId(r, "src"))) > 0 && juce::roundToInt(proc.getValue(modId(r, "dst"))) == dest;
    }
    void showMenu()
    {
        juce::PopupMenu menu;
        menu.addSectionHeader("Asignar modulacion");
        const auto names = sourceNames();
        for (int s = 1; s < numSources; ++s) menu.addItem(s, names[s]);
        menu.addSeparator();
        for (int r = 0; r < numRoutes; ++r)
            if (matches(r))
            {
                const auto name = names[juce::roundToInt(proc.getValue(modId(r, "src")))];
                juce::PopupMenu sub;
                const float depths[] { -1.f, -.5f, -.25f, .25f, .5f, 1.f };
                for (int i = 0; i < 6; ++i) sub.addItem(1000 + r * 10 + i, "Depth " + juce::String((int) (depths[i] * 100)) + "%");
                sub.addItem(1000 + r * 10 + 9, "Quitar");
                menu.addSubMenu(name + " (" + juce::String(proc.getValue(modId(r, "amt")), 2) + ")", sub);
            }
        juce::Component::SafePointer<ModSlider> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [safe](int result)
        {
            if (safe == nullptr || result <= 0) return;
            if (result < numSources) safe->proc.addRoute(result, safe->dest, 0.3f);
            else
            {
                const int r = (result - 1000) / 10, i = (result - 1000) % 10;
                const float depths[] { -1.f, -.5f, -.25f, .25f, .5f, 1.f };
                if (i == 9) safe->proc.setValue(modId(r, "src"), 0.f);
                else safe->proc.setValue(modId(r, "amt"), depths[i]);
            }
            safe->refresh();
        });
    }
    SpacialRunnerProcessor& proc;
    int dest, depthRoute = -1;
    float depthStart = 0;
};

class Knob : public juce::Component
{
public:
    ModSlider slider;
    Knob(SpacialRunnerProcessor& p, const juce::String& id, const juce::String& text, int dest = -1)
        : slider(p, dest), name(text)
    {
        addAndMakeVisible(slider);
        addAndMakeVisible(label);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(juce::FontOptions(11.f));
        label.setText(name, juce::dontSendNotification);
        label.setBorderSize({});
        attachment = std::make_unique<APVTS::SliderAttachment>(p.apvts, id, slider);
        slider.onValueChange = [this]
        {
            if (slider.isMouseButtonDown()) label.setText(juce::String(slider.getValue(), 2), juce::dontSendNotification);
        };
        slider.onDragEnd = [this] { label.setText(name, juce::dontSendNotification); };
    }
    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds(r.removeFromBottom(13));
        slider.setBounds(r);
    }
private:
    juce::String name;
    juce::Label label;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

struct Combo : public juce::ComboBox
{
    Combo(SpacialRunnerProcessor& p, const juce::String& id, const juce::StringArray& items)
    {
        addItemList(items, 1);
        attachment = std::make_unique<APVTS::ComboBoxAttachment>(p.apvts, id, *this);
    }
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

struct Toggle : public juce::ToggleButton
{
    Toggle(SpacialRunnerProcessor& p, const juce::String& id, const juce::String& text = {}) : juce::ToggleButton(text)
    {
        attachment = std::make_unique<APVTS::ButtonAttachment>(p.apvts, id, *this);
    }
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

struct Stepper : public juce::Slider
{
    Stepper(SpacialRunnerProcessor& p, const juce::String& id)
    {
        setSliderStyle(juce::Slider::IncDecButtons);
        setTextBoxStyle(juce::Slider::TextBoxLeft, false, 30, 20);
        setIncDecButtonsMode(juce::Slider::incDecButtonsDraggable_Vertical);
        attachment = std::make_unique<APVTS::SliderAttachment>(p.apvts, id, *this);
    }
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

class Keyboard : public juce::Component
{
public:
    explicit Keyboard(SpacialRunnerProcessor& p) : proc(p) {}
    void paint(juce::Graphics& g) override
    {
        forEachKey([&](int note, juce::Rectangle<float> r, bool black)
        {
            const bool down = proc.isNoteHeld(note);
            const auto base = black ? col::deep : juce::Colour(0xff6c647d);
            g.setGradientFill({ down ? col::accent : base.darker(0.3f), r.getX(), r.getY(),
                                down ? col::pink : base.brighter(0.1f), r.getX(), r.getBottom(), false });
            g.fillRoundedRectangle(r.reduced(0.7f), 2.f);
        });
    }
    void mouseDown(const juce::MouseEvent& e) override { press(noteAt(e.position)); }
    void mouseDrag(const juce::MouseEvent& e) override { press(noteAt(e.position)); }
    void mouseUp(const juce::MouseEvent&) override { press(-1); }

private:
    static constexpr int first = 24, last = 96;
    static bool isBlack(int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }

    template <typename Fn> void forEachKey(Fn fn) const
    {
        int whites = 0;
        for (int n = first; n <= last; ++n) if (! isBlack(n)) ++whites;
        const float keyW = (float) getWidth() / (float) whites, keyH = (float) getHeight();
        for (int pass = 0; pass < 2; ++pass)
        {
            int idx = 0;
            for (int n = first; n <= last; ++n)
            {
                const bool black = isBlack(n);
                if (! black && pass == 0) fn(n, juce::Rectangle<float>((float) idx * keyW, 0.f, keyW, keyH), false);
                if (black && pass == 1) fn(n, juce::Rectangle<float>((float) idx * keyW - keyW * 0.3f, 0.f, keyW * 0.6f, keyH * 0.62f), true);
                if (! black) ++idx;
            }
        }
    }
    int noteAt(juce::Point<float> pt) const
    {
        int hit = -1;
        forEachKey([&](int n, juce::Rectangle<float> r, bool) { if (r.contains(pt)) hit = n; });
        return hit;
    }
    void press(int note)
    {
        if (note == current) return;
        if (current >= 0) proc.uiNote(current, false);
        current = note;
        if (current >= 0) proc.uiNote(current, true);
        repaint();
    }
    SpacialRunnerProcessor& proc;
    int current = -1;
};
}