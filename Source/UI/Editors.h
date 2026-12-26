#pragma once
#include "Widgets.h"

namespace sr
{
inline bool isAudioFile(const juce::String& f)
{
    return f.endsWithIgnoreCase(".wav") || f.endsWithIgnoreCase(".aif") || f.endsWithIgnoreCase(".aiff");
}

class WaveDisplay : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    WaveDisplay(SpacialRunnerProcessor& p, int index) : proc(p), osc(index) {}
    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour(col::deep);
        g.fillRoundedRectangle(r, 6.f);
        const auto data = proc.getUiData();
        if (data == nullptr) return;
        const int wave = juce::roundToInt(proc.getValue(oscId(osc, "wave")));
        const float wt = proc.getValue(oscId(osc, "wtpos"));
        const auto colour = osc == 0 ? col::cyan : osc == 1 ? col::pink : col::accent;
        const auto* sample = data->sample[(size_t) osc].get();
        const int points = juce::jmax(2, getWidth() - 8);
        juce::Path path;
        for (int i = 0; i < points; ++i)
        {
            const float t = (float) i / (float) (points - 1);
            const float v = (wave == wSample && sample != nullptr)
                ? sample->audio.getSample(0, (int) (t * (float) (sample->length - 1)))
                : data->table(osc, wave)->read(wt, 0, juce::jmin(t, 0.9999f));
            const juce::Point<float> pt(4.f + (float) i, r.getCentreY() - v * r.getHeight() * 0.4f);
            if (i == 0) path.startNewSubPath(pt); else path.lineTo(pt);
        }
        juce::Path fill(path);
        fill.lineTo(r.getRight() - 4.f, r.getCentreY());
        fill.lineTo(4.f, r.getCentreY());
        fill.closeSubPath();
        g.setColour(colour.withAlpha(0.18f));
        g.fillPath(fill);
        g.setColour(colour);
        g.strokePath(path, juce::PathStrokeType(1.8f));
    }
    bool isInterestedInFileDrag(const juce::StringArray& f) override { return f.size() > 0 && isAudioFile(f[0]); }
    void filesDropped(const juce::StringArray& f, int, int) override { proc.loadSample(osc, juce::File(f[0])); }
private:
    SpacialRunnerProcessor& proc;
    int osc;
};

// Lienzo de dibujo: OSC 1-3 y X-Shaper A/B
class DrawEditor : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit DrawEditor(SpacialRunnerProcessor& p) : proc(p)
    {
        target.addItemList({ "OSC 1", "OSC 2", "OSC 3", "X-Shaper A", "X-Shaper B" }, 1);
        target.setSelectedId(1, juce::dontSendNotification);
        target.onChange = [this] { pull(); };
        tool.addItemList({ "Freehand", "Brush (suave)", "Linea" }, 1);
        tool.setSelectedId(1, juce::dontSendNotification);
        grid.addItemList({ "Off", "1/4", "1/8", "1/16", "1/32" }, 1);
        grid.setSelectedId(4, juce::dontSendNotification);
        smooth.onClick = [this]
        {
            auto copy = values;
            const int n = (int) copy.size();
            for (int i = 0; i < n; ++i)
            {
                float s = 0;
                for (int k = -4; k <= 4; ++k) s += copy[(size_t) (isOsc() ? (i + k + n) % n : juce::jlimit(0, n - 1, i + k))];
                values[(size_t) i] = s / 9.f;
            }
            push();
        };
        invert.onClick = [this] { for (auto& v : values) v = -v; push(); };
        shape.onClick = [this]
        {
            shapeIndex = (shapeIndex + 1) % 4;
            for (int i = 0; i < drawSize; ++i)
            {
                const float t = (float) i / drawSize;
                values[(size_t) i] = shapeIndex == 0 ? std::sin(2.f * pi * t) : shapeIndex == 1 ? 1.f - 2.f * t
                                   : shapeIndex == 2 ? (t < .5f ? 1.f : -1.f) : 1.f - 4.f * std::abs(t - .5f);
            }
            push();
        };
        load.onClick = [this]
        {
            if (! isOsc()) return;
            const int osc = target.getSelectedItemIndex();
            chooser = std::make_unique<juce::FileChooser>("Cargar sample", juce::File(), "*.wav;*.aif;*.aiff");
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this, osc](const juce::FileChooser& fc)
                {
                    if (fc.getResult().existsAsFile()) proc.loadSample(osc, fc.getResult());
                });
        };
        asTable.onClick = [this] { if (isOsc()) proc.setValue(oscId(target.getSelectedItemIndex(), "wave"), (float) wSampleWt); };
        asSample.onClick = [this] { if (isOsc()) proc.setValue(oscId(target.getSelectedItemIndex(), "wave"), (float) wSample); };
        for (juce::Component* c : std::initializer_list<juce::Component*> { &target, &tool, &grid, &smooth, &invert, &shape, &load, &asTable, &asSample })
            addAndMakeVisible(c);
        pull();
    }
    void pull()
    {
        const auto m = proc.getModel();
        const int t = target.getSelectedItemIndex();
        values = t < 3 ? m.draw[(size_t) t] : m.shaper[(size_t) (t - 3)];
        repaint();
    }
    void paint(juce::Graphics& g) override
    {
        drawPanel(g, getLocalBounds().toFloat(), "DRAW / BRUSH MODE");
        const auto r = canvas();
        g.setColour(col::deep);
        g.fillRoundedRectangle(r, 5.f);
        const int div = gridSteps() > 0 ? gridSteps() : 8;
        g.setColour(col::line.withAlpha(0.4f));
        for (int i = 1; i < div; ++i) g.drawVerticalLine((int) (r.getX() + r.getWidth() * (float) i / (float) div), r.getY(), r.getBottom());
        for (int i = 1; i < 8; ++i) g.drawHorizontalLine((int) (r.getY() + r.getHeight() * (float) i / 8.f), r.getX(), r.getRight());
        juce::Path p;
        for (int i = 0; i < drawSize; ++i)
        {
            const juce::Point<float> pt(r.getX() + r.getWidth() * (float) i / (drawSize - 1),
                                        r.getCentreY() - values[(size_t) i] * r.getHeight() * 0.47f);
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        g.setGradientFill({ col::accent, r.getX(), 0.f, col::pink, r.getRight(), 0.f, false });
        g.strokePath(p, juce::PathStrokeType(2.5f));
        g.setColour(col::text.withAlpha(0.5f));
        g.setFont(juce::FontOptions(11.f));
        g.drawText("Arrastra un .wav / .aiff aqui", r.reduced(6.f).toNearestInt(), juce::Justification::bottomRight);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced(8);
        auto head = r.removeFromTop(22);
        target.setBounds(head.removeFromRight(110));
        auto bar = r.removeFromBottom(24);
        const int unit = bar.getWidth() / 16;
        tool.setBounds(bar.removeFromLeft(unit * 3).reduced(1));
        grid.setBounds(bar.removeFromLeft(unit * 2).reduced(1));
        for (auto* b : { &smooth, &invert, &shape, &load, &asTable, &asSample })
            b->setBounds(bar.removeFromLeft(unit * 11 / 6).reduced(1));
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        dragging = canvas().contains(e.position);
        if (! dragging) return;
        lineStart = toData(e.position);
        previous = lineStart;
        before = values;
        stroke(lineStart, lineStart);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const auto now = toData(e.position);
        if (tool.getSelectedItemIndex() == 2) { values = before; stroke(lineStart, now); }
        else stroke(previous, now);
        previous = now;
    }
    void mouseUp(const juce::MouseEvent&) override { if (dragging) push(); dragging = false; }
    bool isInterestedInFileDrag(const juce::StringArray& f) override { return f.size() > 0 && isAudioFile(f[0]); }
    void filesDropped(const juce::StringArray& f, int, int) override
    {
        if (isOsc()) proc.loadSample(target.getSelectedItemIndex(), juce::File(f[0]));
    }

private:
    bool isOsc() const { return target.getSelectedItemIndex() < 3; }
    int gridSteps() const { const int i = grid.getSelectedItemIndex(); return i <= 0 ? 0 : 2 << i; }
    juce::Rectangle<float> canvas() const { return getLocalBounds().reduced(8).withTrimmedTop(26).withTrimmedBottom(28).toFloat(); }
    juce::Point<float> toData(juce::Point<float> pt) const
    {
        const auto r = canvas();
        float x = juce::jlimit(0.f, 1.f, (pt.x - r.getX()) / r.getWidth());
        const int steps = gridSteps();
        if (steps > 0 && tool.getSelectedItemIndex() == 2) x = std::round(x * (float) steps) / (float) steps;
        return { x * (drawSize - 1), juce::jlimit(-1.f, 1.f, (r.getCentreY() - pt.y) / (r.getHeight() * 0.47f)) };
    }
    void stroke(juce::Point<float> a, juce::Point<float> b)
    {
        if (a.x > b.x) std::swap(a, b);
        const int from = (int) a.x, to = (int) b.x;
        const int radius = tool.getSelectedItemIndex() == 1 ? 24 : 0;
        for (int i = juce::jmax(0, from - radius); i <= juce::jmin(drawSize - 1, to + radius); ++i)
        {
            const float t = to == from ? 1.f : juce::jlimit(0.f, 1.f, (float) (i - from) / (float) (to - from));
            const float v = a.y + (b.y - a.y) * t;
            if (radius == 0) values[(size_t) i] = v;
            else
            {
                const int dist = i < from ? from - i : i > to ? i - to : 0;
                const float weight = 0.35f * (0.5f + 0.5f * std::cos(pi * (float) dist / (float) radius));
                values[(size_t) i] += (v - values[(size_t) i]) * weight;
            }
        }
        repaint();
    }
    void push()
    {
        const int t = target.getSelectedItemIndex();
        if (t < 3)
        {
            proc.setDraw(t, values);
            proc.setValue(oscId(t, "wave"), (float) wDraw);
        }
        else proc.setShaper(t - 3, values);
        repaint();
    }

    SpacialRunnerProcessor& proc;
    juce::ComboBox target, tool, grid;
    juce::TextButton smooth { "Smooth" }, invert { "Invert" }, shape { "Shape" }, load { "Sample..." },
                     asTable { "To WT" }, asSample { "As Sample" };
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<float, drawSize> values {}, before {};
    juce::Point<float> lineStart, previous;
    int shapeIndex = 0;
    bool dragging = false;
};

// Puntos: arrastrar. Doble clic: crear/borrar. Arrastrar fondo en vertical: curvar segmento.
class CurveEditor : public juce::Component
{
public:
    CurveEditor(SpacialRunnerProcessor& p, int index) : proc(p), lfo(index) { pull(); }
    void pull() { curve = proc.getModel().lfo[(size_t) lfo]; repaint(); }
    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour(col::deep);
        g.fillRoundedRectangle(r, 5.f);
        juce::Path p;
        for (int i = 0; i <= 160; ++i)
        {
            const auto pt = toScreen((float) i / 160.f, curveValue(curve, (float) i / 160.f));
            if (i == 0) p.startNewSubPath(pt); else p.lineTo(pt);
        }
        g.setColour(col::accent);
        g.strokePath(p, juce::PathStrokeType(1.8f));
        for (auto& c : curve) g.fillEllipse(juce::Rectangle<float>(7.f, 7.f).withCentre(toScreen(c.x, c.y)));
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        point = hit(e.position);
        segment = -1;
        if (point < 0)
        {
            const float x = fromScreen(e.position).x;
            for (int i = 0; i + 1 < (int) curve.size(); ++i)
                if (x >= curve[(size_t) i].x && x <= curve[(size_t) i + 1].x) { segment = i; tensionStart = curve[(size_t) i].tension; break; }
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (point >= 0)
        {
            const auto v = fromScreen(e.position);
            auto& c = curve[(size_t) point];
            c.y = v.y;
            if (point > 0 && point < (int) curve.size() - 1)
                c.x = juce::jlimit(curve[(size_t) point - 1].x, curve[(size_t) point + 1].x, v.x);
        }
        else if (segment >= 0)
        {
            const bool rising = curve[(size_t) segment + 1].y >= curve[(size_t) segment].y;
            const float d = (float) e.getDistanceFromDragStartY() / 80.f;
            curve[(size_t) segment].tension = juce::jlimit(-1.f, 1.f, tensionStart + (rising ? d : -d));
        }
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { proc.setLfoCurve(lfo, curve); }
    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        const int i = hit(e.position);
        if (i > 0 && i < (int) curve.size() - 1) curve.erase(curve.begin() + i);
        else if (i < 0 && curve.size() < 24)
        {
            const auto v = fromScreen(e.position);
            auto it = std::find_if(curve.begin(), curve.end(), [&v](const CurvePoint& c) { return c.x > v.x; });
            curve.insert(it, { v.x, v.y, 0.f });
        }
        point = segment = -1;
        proc.setLfoCurve(lfo, curve);
        repaint();
    }
private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced(6.f); }
    juce::Point<float> toScreen(float x, float y) const { const auto r = area(); return { r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight() }; }
    juce::Point<float> fromScreen(juce::Point<float> p) const
    {
        const auto r = area();
        return { juce::jlimit(0.f, 1.f, (p.x - r.getX()) / r.getWidth()), juce::jlimit(0.f, 1.f, (r.getBottom() - p.y) / r.getHeight()) };
    }
    int hit(juce::Point<float> p) const
    {
        for (int i = 0; i < (int) curve.size(); ++i)
            if (toScreen(curve[(size_t) i].x, curve[(size_t) i].y).getDistanceFrom(p) < 8.f) return i;
        return -1;
    }
    SpacialRunnerProcessor& proc;
    int lfo, point = -1, segment = -1;
    float tensionStart = 0;
    Curve curve;
};

// Arrastrar en vertical sobre Attack / Decay / Release cambia su curvatura
class EnvDisplay : public juce::Component
{
public:
    EnvDisplay(SpacialRunnerProcessor& p, int index) : proc(p), env(index) {}
    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour(col::deep);
        g.fillRoundedRectangle(r, 5.f);
        const auto a = r.reduced(6.f);
        auto get = [this](const char* n) { return proc.getValue(envId(env, n)); };
        const float unit = a.getWidth() / 4.f, s = get("s");
        const float x1 = a.getX() + unit * (0.05f + get("a"));
        const float x2 = x1 + unit * get("h");
        const float x3 = x2 + unit * (0.05f + get("d"));
        const float x4 = a.getRight() - unit * (0.05f + get("r"));
        auto yAt = [&a](float v) { return a.getBottom() - v * a.getHeight(); };
        juce::Path p;
        p.startNewSubPath(a.getX(), yAt(0));
        auto segmentTo = [&](float xa, float va, float xb, float vb, float tension)
        {
            for (int i = 1; i <= 24; ++i)
            {
                const float t = (float) i / 24.f;
                p.lineTo(xa + (xb - xa) * t, yAt(va + (vb - va) * bendCurve(t, tension)));
            }
        };
        segmentTo(a.getX(), 0, x1, 1, get("ac"));
        p.lineTo(x2, yAt(1));
        segmentTo(x2, 1, x3, s, get("dc"));
        p.lineTo(x4, yAt(s));
        segmentTo(x4, s, a.getRight(), 0, get("rc"));
        g.setColour(col::accent);
        g.strokePath(p, juce::PathStrokeType(1.8f));
        for (auto pt : { juce::Point<float>(x1, yAt(1)), juce::Point<float>(x3, yAt(s)), juce::Point<float>(x4, yAt(s)) })
            g.fillEllipse(juce::Rectangle<float>(7.f, 7.f).withCentre(pt));
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        const float x = e.position.x / (float) juce::jmax(1, getWidth());
        which = x < 0.25f ? "ac" : x < 0.65f ? "dc" : "rc";
        start = proc.getValue(envId(env, which));
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        const float d = (float) e.getDistanceFromDragStartY() / 80.f;
        proc.setValue(envId(env, which), juce::jlimit(-1.f, 1.f, start + (which == juce::String("ac") ? d : -d)));
        repaint();
    }
private:
    SpacialRunnerProcessor& proc;
    int env;
    const char* which = "ac";
    float start = 0;
};
}