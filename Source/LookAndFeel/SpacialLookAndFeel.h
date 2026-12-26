#pragma once
#include "../Common.h"

namespace sr
{
namespace col
{
    const juce::Colour bg     { 0xff1b1726 };
    const juce::Colour panel  { 0xff2a2438 };
    const juce::Colour deep   { 0xff17131f };
    const juce::Colour line   { 0xff4a405e };
    const juce::Colour accent { 0xffb28cff };
    const juce::Colour pink   { 0xffe561d6 };
    const juce::Colour cyan   { 0xff5fd3e8 };
    const juce::Colour text   { 0xffd9d2ea };
}

inline void drawPanel(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title = {})
{
    g.setGradientFill({ col::panel.brighter(0.06f), r.getX(), r.getY(), col::panel.darker(0.2f), r.getX(), r.getBottom(), false });
    g.fillRoundedRectangle(r, 8.f);
    g.setColour(col::line.withAlpha(0.7f));
    g.drawRoundedRectangle(r.reduced(0.5f), 8.f, 1.f);
    if (title.isNotEmpty())
    {
        g.setColour(col::text);
        g.setFont(juce::FontOptions(14.f, juce::Font::bold));
        g.drawText(title, r.withHeight(28.f).withTrimmedLeft(32.f).toNearestInt(), juce::Justification::centredLeft);
    }
}

class SpacialLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SpacialLookAndFeel()
    {
        setColour(juce::ComboBox::textColourId, col::text);
        setColour(juce::PopupMenu::backgroundColourId, col::deep);
        setColour(juce::PopupMenu::textColourId, col::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, col::line);
        setColour(juce::PopupMenu::headerTextColourId, col::accent);
        setColour(juce::TextButton::textColourOffId, col::text);
        setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        setColour(juce::Slider::textBoxTextColourId, col::text);
        setColour(juce::Slider::textBoxOutlineColourId, col::line);
        setColour(juce::Slider::backgroundColourId, col::deep);
        setColour(juce::Slider::trackColourId, col::accent);
        setColour(juce::Slider::thumbColourId, col::accent);
        setColour(juce::Label::textColourId, col::text);
        setColour(juce::AlertWindow::backgroundColourId, col::panel);
        setColour(juce::AlertWindow::textColourId, col::text);
        setColour(juce::TextEditor::backgroundColourId, col::deep);
        setColour(juce::TextEditor::textColourId, col::text);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float pos,
                          float startAngle, float endAngle, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(2.f);
        const float radius = juce::jmin(area.getWidth(), area.getHeight()) * 0.5f;
        const auto c = area.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const float ring = radius - 2.f;

        auto arc = [&](float from, float to, float rad, juce::Colour colour, float thickness)
        {
            juce::Path p;
            p.addCentredArc(c.x, c.y, rad, rad, 0.f, from, to, true);
            g.setColour(colour);
            g.strokePath(p, juce::PathStrokeType(thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        arc(startAngle, endAngle, ring, col::deep, 3.5f);
        arc(startAngle, angle, ring, col::accent, 3.f);

        const float body = radius - 6.f;
        g.setGradientFill({ juce::Colour(0xff4b4260), c.x, c.y - body, col::deep, c.x, c.y + body, false });
        g.fillEllipse(c.x - body, c.y - body, body * 2.f, body * 2.f);
        g.setColour(col::text);
        g.drawLine({ c.getPointOnCircumference(body * 0.35f, angle), c.getPointOnCircumference(body * 0.9f, angle) }, 2.f);

        const auto& props = s.getProperties();
        if (props.contains("modAmt"))
        {
            const float amt = (float) props["modAmt"];
            const float to = juce::jlimit(startAngle, endAngle, angle + amt * (endAngle - startAngle));
            arc(juce::jmin(angle, to), juce::jmax(angle, to), radius, amt >= 0 ? col::cyan : col::pink, 2.f);
        }
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced(2.f);
        const bool on = b.getToggleState();
        const auto colour = on ? col::accent : col::line.brighter(over ? 0.3f : 0.f);
        if (b.getButtonText().isEmpty())
        {
            const float rad = juce::jmin(r.getWidth(), r.getHeight()) * 0.36f;
            const auto c = r.getCentre();
            juce::Path p;
            p.addCentredArc(c.x, c.y, rad, rad, 0.f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
            p.startNewSubPath(c.x, c.y - rad * 1.25f);
            p.lineTo(c.x, c.y - rad * 0.2f);
            g.setColour(colour);
            g.strokePath(p, juce::PathStrokeType(2.f));
            return;
        }
        const auto box = r.withWidth(14.f).withSizeKeepingCentre(14.f, 14.f);
        g.setColour(on ? col::accent : col::deep);
        g.fillRoundedRectangle(box, 3.f);
        g.setColour(colour);
        g.drawRoundedRectangle(box, 3.f, 1.f);
        g.setColour(col::text);
        g.setFont(juce::FontOptions(12.f));
        g.drawText(b.getButtonText(), r.withTrimmedLeft(19.f).toNearestInt(), juce::Justification::centredLeft);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced(0.5f);
        auto fill = b.getToggleState() ? col::accent.withAlpha(0.35f) : col::deep;
        if (over || down) fill = fill.brighter(0.15f);
        g.setColour(fill);
        g.fillRoundedRectangle(r, 5.f);
        g.setColour(b.getToggleState() ? col::accent : col::line);
        g.drawRoundedRectangle(r, 5.f, 1.f);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox&) override
    {
        const auto r = juce::Rectangle<int>(0, 0, width, height).toFloat().reduced(0.5f);
        g.setColour(col::deep);
        g.fillRoundedRectangle(r, 4.f);
        g.setColour(col::line);
        g.drawRoundedRectangle(r, 4.f, 1.f);
        juce::Path p;
        const float cx = (float) width - 11.f, cy = (float) height * 0.5f;
        p.addTriangle(cx - 4.f, cy - 2.f, cx + 4.f, cy - 2.f, cx, cy + 3.f);
        g.setColour(col::text);
        g.fillPath(p);
    }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(juce::FontOptions(13.f)); }
};
}