#pragma once
#include "../Common.h"

namespace sr
{
inline float bendCurve(float t, float tension) noexcept
{
    if (std::abs(tension) < 0.01f) return t;
    const float k = tension * 6.f;
    return (std::exp(k * t) - 1.f) / (std::exp(k) - 1.f);
}

struct CurvePoint { float x, y, tension; };
using Curve = std::vector<CurvePoint>;

inline Curve defaultCurve() { return { { 0, .5f, .4f }, { .25f, 1, -.4f }, { .5f, .5f, .4f }, { .75f, 0, -.4f }, { 1, .5f, 0 } }; }

inline float curveValue(const Curve& c, float x)
{
    for (size_t i = 0; i + 1 < c.size(); ++i)
        if (x <= c[i + 1].x)
        {
            const float len = c[i + 1].x - c[i].x;
            const float t = len > 1.0e-5f ? juce::jlimit(0.f, 1.f, (x - c[i].x) / len) : 1.f;
            return c[i].y + (c[i + 1].y - c[i].y) * bendCurve(t, c[i].tension);
        }
    return c.empty() ? 0.f : c.back().y;
}

inline juce::String curveToString(const Curve& c)
{
    juce::StringArray a;
    for (auto& p : c) { a.add(juce::String(p.x)); a.add(juce::String(p.y)); a.add(juce::String(p.tension)); }
    return a.joinIntoString(" ");
}
inline Curve curveFromString(const juce::String& s)
{
    auto a = juce::StringArray::fromTokens(s, " ", "");
    Curve c;
    for (int i = 0; i + 2 < a.size() && c.size() < 24; i += 3)
        c.push_back({ a[i].getFloatValue(), a[i + 1].getFloatValue(), a[i + 2].getFloatValue() });
    return c.size() >= 2 ? c : defaultCurve();
}

struct EnvSettings { float a, h, d, s, r, ac, dc, rc; };
inline float envTime(float x) { return 0.001f + x * x * x * 10.f; }

struct Envelope
{
    enum Stage { idle, attack, hold, decay, sustain, release };
    Stage stage = idle;
    float t = 0, value = 0, start = 0;

    void noteOn()  { stage = attack; t = 0; start = value; }
    void noteOff() { if (stage != idle) { stage = release; t = 0; start = value; } }
    void reset()   { stage = idle; value = 0; }

    float advance(const EnvSettings& e, float dt) noexcept
    {
        t += dt;
        switch (stage)
        {
            case attack:
            {
                const float x = t / envTime(e.a);
                if (x >= 1.f) { value = 1.f; stage = hold; t = 0; }
                else value = start + (1.f - start) * bendCurve(x, e.ac);
                break;
            }
            case hold:
                value = 1.f;
                if (t >= e.h * e.h * 4.f) { stage = decay; t = 0; }
                break;
            case decay:
            {
                const float x = t / envTime(e.d);
                if (x >= 1.f) { value = e.s; stage = sustain; }
                else value = 1.f + (e.s - 1.f) * bendCurve(x, e.dc);
                break;
            }
            case sustain: value = e.s; break;
            case release:
            {
                const float x = t / envTime(e.r);
                if (x >= 1.f) { value = 0; stage = idle; }
                else value = start * (1.f - bendCurve(x, e.rc));
                break;
            }
            case idle: value = 0; break;
        }
        return value;
    }
};

struct LfoSettings { float rate, smooth; bool sync; int div, mode; }; // mode: 0 Free, 1 Trig, 2 Env

struct Lfo
{
    float phase = 0, value = 0;

    float advance(const LfoSettings& s, const float* table, float dt, double bpm) noexcept
    {
        const float hz = s.sync ? (float) (bpm / 60.0) / divBeats(s.div) : 0.02f * std::pow(2.f, s.rate * 11.f);
        phase += hz * dt;
        if (phase >= 1.f) phase = s.mode == 2 ? 1.f : phase - std::floor(phase);
        const float target = table[juce::jlimit(0, curveSize, (int) (phase * curveSize))];
        const float tau = s.smooth * s.smooth * 0.5f;
        value = tau < 1.0e-4f ? target : value + (target - value) * (1.f - std::exp(-dt / tau));
        return value;
    }
};
}