#pragma once
#include "SynthVoice.h"
#include "DSP/Effects.h"

namespace sr
{
struct ParamRefs
{
    using P = std::atomic<float>*;
    struct Osc { P on, wave, warp, oct, semi, unison, phase, knob[numOscKnobs]; } osc[numOsc];
    struct Env { P a, h, d, s, r, ac, dc, rc; } env[numEnv];
    struct LfoP { P rate, smooth, sync, div, mode; } lfo[numLfo];
    struct Fx { P type, on, mode, knob[numFxKnobs]; } fx[numSlots];
    struct Mod { P src, dst, amt; } mod[numRoutes];
    P subOn, subWave, subOct, subPan, subLevel, fltOn, fltType, flt[numFltKnobs];
    P mono, legato, glide, voices, bendRange, pitch, master;

    void bind(juce::AudioProcessorValueTreeState& s)
    {
        auto g = [&s](const juce::String& id) { auto* p = s.getRawParameterValue(id); jassert(p != nullptr); return p; };
        for (int i = 0; i < numOsc; ++i)
        {
            auto& o = osc[i];
            o.on = g(oscId(i, "on")); o.wave = g(oscId(i, "wave")); o.warp = g(oscId(i, "warp"));
            o.oct = g(oscId(i, "oct")); o.semi = g(oscId(i, "semi")); o.unison = g(oscId(i, "unison"));
            o.phase = g(oscId(i, "phase"));
            for (int k = 0; k < numOscKnobs; ++k) o.knob[k] = g(oscId(i, oscKnobId(k)));
        }
        for (int i = 0; i < numEnv; ++i)
            env[i] = { g(envId(i, "a")), g(envId(i, "h")), g(envId(i, "d")), g(envId(i, "s")),
                       g(envId(i, "r")), g(envId(i, "ac")), g(envId(i, "dc")), g(envId(i, "rc")) };
        for (int i = 0; i < numLfo; ++i)
            lfo[i] = { g(lfoId(i, "rate")), g(lfoId(i, "smooth")), g(lfoId(i, "sync")), g(lfoId(i, "div")), g(lfoId(i, "mode")) };
        for (int i = 0; i < numSlots; ++i)
        {
            fx[i].type = g(fxId(i, "type")); fx[i].on = g(fxId(i, "on")); fx[i].mode = g(fxId(i, "mode"));
            for (int k = 0; k < numFxKnobs; ++k) fx[i].knob[k] = g(fxId(i, "p" + juce::String(k + 1)));
        }
        for (int i = 0; i < numRoutes; ++i) mod[i] = { g(modId(i, "src")), g(modId(i, "dst")), g(modId(i, "amt")) };
        subOn = g("sub_on"); subWave = g("sub_wave"); subOct = g("sub_oct"); subPan = g("sub_pan"); subLevel = g("sub_level");
        fltOn = g("flt_on"); fltType = g("flt_type");
        for (int k = 0; k < numFltKnobs; ++k) flt[k] = g(fltKnobId(k));
        mono = g("mono"); legato = g("legato"); glide = g("glide"); voices = g("voices");
        bendRange = g("bend"); pitch = g("pitch"); master = g("master");
    }
};

class SynthEngine
{
public:
    std::atomic<int> activeVoices { 0 };

    void prepare(double sampleRate)
    {
        fs = sampleRate;
        for (auto& v : voices) v.prepare(sampleRate);
        stackSize = 0;
        masterSmooth = 0;
    }
    void update(const ParamRefs& p, double bpm) noexcept
    {
        auto f = [](ParamRefs::P a) { return a->load(std::memory_order_relaxed); };
        auto i = [&f](ParamRefs::P a) { return juce::roundToInt(f(a)); };
        for (int o = 0; o < numOsc; ++o)
        {
            auto& d = set.osc[o]; const auto& s = p.osc[o];
            d.on = f(s.on) > .5f; d.wave = i(s.wave); d.warp = i(s.warp); d.oct = i(s.oct);
            d.semi = i(s.semi); d.unison = i(s.unison); d.phase = f(s.phase);
            for (int k = 0; k < numOscKnobs; ++k) d.knob[k] = f(s.knob[k]);
        }
        for (int e = 0; e < numEnv; ++e)
        {
            const auto& s = p.env[e];
            set.env[e] = { f(s.a), f(s.h), f(s.d), f(s.s), f(s.r), f(s.ac), f(s.dc), f(s.rc) };
        }
        for (int l = 0; l < numLfo; ++l)
        {
            const auto& s = p.lfo[l];
            set.lfo[l] = { f(s.rate), f(s.smooth), f(s.sync) > .5f, i(s.div), i(s.mode) };
        }
        set.routeCount = 0;
        for (const auto& m : p.mod)
        {
            const int src = i(m.src);
            if (src > 0 && src < numSources)
                set.routes[set.routeCount++] = { src, juce::jlimit(0, numDests - 1, i(m.dst)), f(m.amt) };
        }
        set.subOn = f(p.subOn) > .5f; set.subWave = i(p.subWave); set.subOct = i(p.subOct);
        set.subPan = f(p.subPan); set.subLevel = f(p.subLevel);
        set.filterOn = f(p.fltOn) > .5f; set.filterType = i(p.fltType);
        for (int k = 0; k < numFltKnobs; ++k) set.filter[k] = f(p.flt[k]);
        set.mono = f(p.mono) > .5f; set.legato = f(p.legato) > .5f;
        set.glide = f(p.glide) * f(p.glide) * 2.f;
        set.voiceLimit = juce::jlimit(1, maxVoices, i(p.voices));
        set.pitch = f(p.pitch);
        set.bend = bendNorm * f(p.bendRange);
        set.wheel = wheel;
        set.bpm = bpm > 1.0 ? bpm : 120.0;
        masterGain = f(p.master) * f(p.master) * 2.f;
    }

    void midi(const juce::uint8* d, int size) noexcept
    {
        if (size < 2) return;
        const int status = d[0] & 0xf0, a = d[1] & 127, b = size > 2 ? d[2] & 127 : 0;
        if (status == 0x90 && b > 0) noteOn(a, (float) b / 127.f);
        else if (status == 0x80 || status == 0x90) noteOff(a);
        else if (status == 0xe0) bendNorm = (float) (a + (b << 7) - 8192) / 8192.f;
        else if (status == 0xb0)
        {
            if (a == 1) wheel = (float) b / 127.f;
            if (a == 64)
            {
                sustain = b >= 64;
                if (! sustain)
                    for (int n = 0; n < 128; ++n)
                        if (sustained[(size_t) n]) { sustained[(size_t) n] = false; noteOff(n); }
            }
            if (a == 120 || a == 123) panic();
        }
    }
    void noteOn(int note, float vel) noexcept
    {
        sustained[(size_t) note] = false;
        if (set.mono)
        {
            removeFromStack(note);
            const bool overlapping = stackSize > 0;
            if (stackSize < 128) stack[(size_t) stackSize++] = note;
            for (int i = 1; i < maxVoices; ++i) if (voices[(size_t) i].held) voices[(size_t) i].release();
            auto& v = voices[0];
            const float from = v.active ? v.currentPitch() : (set.glide > 0 ? lastPitch : (float) note);
            v.start(note, vel, from, ! (set.legato && overlapping), set, freePhase);
            v.age = ++counter;
            newest = 0;
        }
        else
        {
            int chosen = -1, sounding = 0;
            for (int i = 0; i < maxVoices; ++i)
            {
                if (voices[(size_t) i].active) ++sounding;
                if (voices[(size_t) i].active && voices[(size_t) i].note == note) chosen = i;
            }
            if (chosen < 0 && sounding < set.voiceLimit)
                for (int i = 0; i < maxVoices && chosen < 0; ++i)
                    if (! voices[(size_t) i].active) chosen = i;
            if (chosen < 0)
            {
                juce::uint64 best = ~(juce::uint64) 0;
                for (int i = 0; i < maxVoices; ++i)
                {
                    auto& v = voices[(size_t) i];
                    const juce::uint64 score = v.age + (v.held ? (juce::uint64) 1 << 40 : 0);
                    if (v.active && score < best) { best = score; chosen = i; }
                }
            }
            if (chosen < 0) chosen = 0;
            auto& v = voices[(size_t) chosen];
            v.start(note, vel, set.glide > 0 ? lastPitch : (float) note, true, set, freePhase);
            v.age = ++counter;
            newest = chosen;
        }
        lastPitch = (float) note;
    }
    void noteOff(int note) noexcept
    {
        if (sustain) { sustained[(size_t) note] = true; return; }
        removeFromStack(note);
        if (set.mono && voices[0].note == note && stackSize > 0)
        {
            voices[0].start(stack[(size_t) stackSize - 1], 0.8f, voices[0].currentPitch(), ! set.legato, set, freePhase);
            return;
        }
        for (auto& v : voices)
            if (v.active && v.held && v.note == note) v.release();
    }
    void panic() noexcept
    {
        stackSize = 0; sustain = false; sustained.fill(false);
        for (auto& v : voices) v.release();
    }

    // n <= ctrlBlock
    void render(float* l, float* r, int n, const SynthData& data, FxChain* chain, const ParamRefs& p) noexcept
    {
        std::fill(l, l + n, 0.f);
        std::fill(r, r + n, 0.f);
        const float dt = (float) n / (float) fs;
        for (int i = 0; i < numLfo; ++i)
        {
            globalLfo[i].advance(set.lfo[i], data.lfo[(size_t) i].data(), dt, set.bpm);
            if (globalLfo[i].phase >= 1.f) globalLfo[i].phase = 0.f;
            freePhase[i] = globalLfo[i].phase;
        }
        int count = 0;
        for (auto& v : voices)
            if (v.active) { v.render(l, r, n, set, data); ++count; }
        activeVoices.store(count, std::memory_order_relaxed);

        if (chain != nullptr)
        {
            float src[numSources] {};
            const auto& nv = voices[(size_t) newest];
            if (nv.active) std::copy(nv.sources, nv.sources + numSources, src);
            else for (int i = 0; i < numLfo; ++i) src[sLfo1 + i] = globalLfo[i].value;
            src[sWheel] = set.wheel;

            for (auto& item : chain->items)
            {
                const auto& f = p.fx[item.slot];
                if (f.on->load() < .5f || juce::roundToInt(f.type->load()) != item.unit->type) continue;
                FxParams params {};
                for (int k = 0; k < numFxKnobs; ++k)
                {
                    float v = f.knob[k]->load();
                    const int dest = destFx + item.slot * numFxKnobs + k;
                    for (int m = 0; m < set.routeCount; ++m)
                        if (set.routes[m].dst == dest) v += set.routes[m].amt * src[set.routes[m].src];
                    params.v[k] = juce::jlimit(0.f, 1.f, v);
                }
                params.mode = juce::roundToInt(f.mode->load());
                params.bpm = set.bpm;
                params.data = &data;
                item.unit->process(l, r, n, params);
            }
        }

        for (int i = 0; i < n; ++i)
        {
            masterSmooth += (masterGain - masterSmooth) * 0.005f;
            l[i] = limit(l[i] * masterSmooth);
            r[i] = limit(r[i] * masterSmooth);
        }
    }

private:
    static float limit(float x) noexcept
    {
        if (! std::isfinite(x)) return 0.f;
        const float a = std::abs(x);
        if (a <= 0.85f) return x;
        const float y = 0.85f + 0.14f * std::tanh((a - 0.85f) / 0.14f);
        return x > 0 ? y : -y;
    }
    void removeFromStack(int note) noexcept
    {
        int w2 = 0;
        for (int i = 0; i < stackSize; ++i)
            if (stack[(size_t) i] != note) stack[(size_t) w2++] = stack[(size_t) i];
        stackSize = w2;
    }

    double fs = 44100.0;
    VoiceSettings set {};
    std::array<SynthVoice, maxVoices> voices;
    std::array<int, 128> stack {};
    std::array<bool, 128> sustained {};
    Lfo globalLfo[numLfo];
    float freePhase[numLfo] {};
    int stackSize = 0, newest = 0;
    juce::uint64 counter = 0;
    bool sustain = false;
    float bendNorm = 0, wheel = 0, lastPitch = 60.f, masterGain = 0.7f, masterSmooth = 0;
};
}