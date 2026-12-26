#pragma once
#include "DSP/Wavetable.h"
#include "DSP/Modulation.h"
#include "DSP/Filters.h"

namespace sr
{
struct OscSettings { bool on; int wave, warp, oct, semi, unison; float phase, knob[numOscKnobs]; };
struct Route { int src, dst; float amt; };

struct VoiceSettings
{
    OscSettings osc[numOsc];
    bool subOn = false; int subWave = 0, subOct = -1; float subPan = .5f, subLevel = 0;
    bool filterOn = true; int filterType = 3; float filter[numFltKnobs] {};
    EnvSettings env[numEnv] {};
    LfoSettings lfo[numLfo] {};
    Route routes[numRoutes] {}; int routeCount = 0;
    float pitch = 0, bend = 0, wheel = 0, glide = 0;
    bool mono = false, legato = false;
    int voiceLimit = 16;
    double bpm = 120.0;
};

class SynthVoice
{
public:
    bool active = false, held = false;
    int note = 60;
    juce::uint64 age = 0;
    float sources[numSources] {};

    void prepare(double sampleRate) { fs = (float) sampleRate; filter.prepare(sampleRate); kill(); }
    void kill() noexcept
    {
        active = held = false;
        for (auto& e : env) e.reset();
        filter.reset();
        lastAmp = 0;
    }

    void start(int midiNote, float vel, float fromPitch, bool retrigger, const VoiceSettings& s, const float* freeLfoPhase) noexcept
    {
        const bool wasActive = active;
        note = midiNote;
        held = active = true;
        pitch = fromPitch;
        if (! retrigger && wasActive) return; // legato
        velocity = vel;
        for (auto& e : env) e.noteOn();
        for (int i = 0; i < numLfo; ++i) lfo[i].phase = s.lfo[i].mode == 0 ? freeLfoPhase[i] : 0.f;
        if (! wasActive)
        {
            filter.reset();
            for (int o = 0; o < numOsc; ++o)
            {
                for (int u = 0; u < maxUnison; ++u)
                {
                    const float p = s.osc[o].phase + rng.nextFloat() * s.osc[o].knob[oRand];
                    phase[o][u] = p - std::floor(p);
                    samplePos[o][u] = -1.0;
                }
                prevOut[o] = 0;
            }
            subPhase = 0;
        }
    }
    void release() noexcept { held = false; for (auto& e : env) e.noteOff(); }

    void render(float* outL, float* outR, int n, const VoiceSettings& s, const SynthData& data) noexcept
    {
        const float dt = (float) n / fs;
        const float glideCoef = s.glide < 0.002f ? 1.f : 1.f - std::exp(-dt * 5.f / s.glide);
        pitch += ((float) note - pitch) * glideCoef;

        for (int i = 0; i < numEnv; ++i) sources[sEnv1 + i] = env[i].advance(s.env[i], dt);
        for (int i = 0; i < numLfo; ++i) sources[sLfo1 + i] = lfo[i].advance(s.lfo[i], data.lfo[(size_t) i].data(), dt, s.bpm);
        sources[sVelocity] = velocity;
        sources[sWheel] = s.wheel;

        float mod[destFx] {};
        for (int i = 0; i < s.routeCount; ++i)
            if (s.routes[i].dst < destFx) mod[s.routes[i].dst] += s.routes[i].amt * sources[s.routes[i].src];

        auto value = [&mod](int dest, float base) { return juce::jlimit(0.f, 1.f, base + mod[dest]); };
        const float globalPitch = pitch + s.pitch + s.bend + mod[destPitch] * 24.f;

        struct Prepared
        {
            bool on = false; int count = 1, warp = 0; float wt = 0, amt = 0;
            const Wavetable* table = nullptr; const Sample* sample = nullptr;
            float inc[maxUnison], gl[maxUnison], gr[maxUnison]; int level[maxUnison];
        } p[numOsc];

        for (int o = 0; o < numOsc; ++o)
        {
            const auto& os = s.osc[o];
            auto& q = p[o];
            q.on = os.on;
            if (! q.on) { prevOut[o] = 0; continue; }
            const int base = o * numOscKnobs;
            const float level = value(base + oLevel, os.knob[oLevel]);
            const float pan = value(base + oPan, os.knob[oPan]);
            const float detune = value(base + oDetune, os.knob[oDetune]);
            const float blend = value(base + oBlend, os.knob[oBlend]);
            q.wt = value(base + oWtPos, os.knob[oWtPos]);
            q.amt = value(base + oWarp, os.knob[oWarp]);
            q.warp = os.warp;
            q.count = juce::jlimit(1, maxUnison, os.unison);
            if (os.wave == wSample && data.sample[(size_t) o]) q.sample = data.sample[(size_t) o].get();
            q.table = data.table(o, os.wave);

            const float semis = globalPitch + (float) (os.oct * 12 + os.semi)
                              + (value(base + oFine, os.knob[oFine]) - 0.5f) * 2.f;
            float power = 0;
            float weight[maxUnison];
            for (int u = 0; u < q.count; ++u)
            {
                const float pos = q.count > 1 ? (float) u / (float) (q.count - 1) * 2.f - 1.f : 0.f;
                const bool centre = q.count < 3 || std::abs(pos) <= 1.f / (float) (q.count - 1) + 0.001f;
                weight[u] = centre ? 1.f : 0.15f + blend * 0.85f;
                power += weight[u] * weight[u];
            }
            const float norm = level * level / std::sqrt(juce::jmax(1.f, power));
            for (int u = 0; u < q.count; ++u)
            {
                const float pos = q.count > 1 ? (float) u / (float) (q.count - 1) * 2.f - 1.f : 0.f;
                const float st = semis + pos * detune * detune;
                const float pn = juce::jlimit(0.f, 1.f, pan + pos * blend * 0.5f);
                q.gl[u] = std::cos(pn * pi * 0.5f) * weight[u] * norm;
                q.gr[u] = std::sin(pn * pi * 0.5f) * weight[u] * norm;
                if (q.sample != nullptr)
                {
                    q.inc[u] = std::pow(2.f, (st - 60.f) / 12.f) * (float) (q.sample->rate / (double) fs);
                    if (samplePos[o][u] < 0.0 || samplePos[o][u] >= q.sample->length)
                        samplePos[o][u] = (double) (q.wt * 0.99f) * q.sample->length;
                }
                else
                {
                    q.inc[u] = juce::jmin(0.49f, 440.f * std::pow(2.f, (st - 69.f) / 12.f) / fs);
                    const float harmonicBoost = (q.warp == 1 || q.warp == 2) ? 1.f + q.amt * 7.f
                                              : (q.warp >= 3 && q.warp <= 9) ? 1.f + q.amt * 2.f : 1.f;
                    q.level[u] = Wavetable::levelFor(q.inc[u] * harmonicBoost);
                }
            }
        }

        const Wavetable* basic = data.factory->t[wBasic].get();
        const float subInc = juce::jmin(0.49f, 440.f * std::pow(2.f, (globalPitch + (float) s.subOct * 12.f - 69.f) / 12.f) / fs);
        const int subLevelIdx = Wavetable::levelFor(subInc);
        const float subG = s.subLevel * s.subLevel;
        const float subL = std::cos(s.subPan * pi * 0.5f) * subG, subR = std::sin(s.subPan * pi * 0.5f) * subG;
        const float subPos = (float) s.subWave / 3.f;

        float bufL[ctrlBlock], bufR[ctrlBlock];
        static constexpr int modulator[numOsc] { 1, 0, 1 }; // fuente FM/AM/RM

        for (int i = 0; i < n; ++i)
        {
            float l = 0, r = 0;
            for (int o = 0; o < numOsc; ++o)
            {
                auto& q = p[o];
                if (! q.on) continue;
                const float m = prevOut[modulator[o]];
                float mono = 0;
                for (int u = 0; u < q.count; ++u)
                {
                    float v;
                    if (q.sample != nullptr)
                    {
                        double& pos = samplePos[o][u];
                        const int idx = (int) pos;
                        const float fr = (float) (pos - idx);
                        const float* a = q.sample->audio.getReadPointer(0);
                        const float* b = q.sample->audio.getReadPointer(1);
                        const float sl = a[idx] + (a[idx + 1] - a[idx]) * fr;
                        const float sr2 = b[idx] + (b[idx + 1] - b[idx]) * fr;
                        l += sl * q.gl[u] * 1.4f; r += sr2 * q.gr[u] * 1.4f;
                        mono += sl;
                        pos += q.inc[u];
                        while (pos >= q.sample->length) pos -= q.sample->length;
                        continue;
                    }
                    float& ph = phase[o][u];
                    float gain = 1.f;
                    const float wp = warpPhase(ph, q.amt, q.warp, m, gain);
                    v = q.table->read(q.wt, q.level[u], wp) * gain;
                    l += v * q.gl[u]; r += v * q.gr[u];
                    mono += v;
                    ph += q.inc[u];
                    if (ph >= 1.f) ph -= 1.f;
                }
                prevOut[o] = juce::jlimit(-1.f, 1.f, mono / (float) q.count);
            }
            if (s.subOn)
            {
                const float v = basic->read(subPos, subLevelIdx, subPhase);
                l += v * subL; r += v * subR;
                subPhase += subInc;
                if (subPhase >= 1.f) subPhase -= 1.f;
            }
            bufL[i] = l * 0.5f; bufR[i] = r * 0.5f;
        }

        if (s.filterOn)
        {
            float wl[ctrlBlock], wr[ctrlBlock];
            std::copy(bufL, bufL + n, wl); std::copy(bufR, bufR + n, wr);
            float fv[numFltKnobs];
            for (int k = 0; k < numFltKnobs; ++k) fv[k] = value(destFilter + k, s.filter[k]);
            filter.set(s.filterType, fv[fCut], fv[fRes], fv[fDrive], fv[fFat]);
            filter.process(wl, wr, n);
            const float gl = juce::jmin(1.f, 2.f - 2.f * fv[fPan]), gr = juce::jmin(1.f, 2.f * fv[fPan]);
            for (int i = 0; i < n; ++i)
            {
                bufL[i] += (wl[i] * gl - bufL[i]) * fv[fMix];
                bufR[i] += (wr[i] * gr - bufR[i]) * fv[fMix];
            }
        }

        const float amp = sources[sEnv1] * (0.3f + 0.7f * velocity);
        const float step = (amp - lastAmp) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            lastAmp += step;
            outL[i] += bufL[i] * lastAmp;
            outR[i] += bufR[i] * lastAmp;
        }
        if (env[0].stage == Envelope::idle) { active = false; lastAmp = 0; }
    }

    float currentPitch() const noexcept { return pitch; }

private:
    static float frac(float x) noexcept { return x - std::floor(x); }
    static float warpPhase(float p, float a, int mode, float m, float& gain) noexcept
    {
        float q = p;
        const float t = 2.f * p - 1.f, sg = t < 0 ? -1.f : 1.f, bi = (a - 0.5f) * 4.f;
        switch (mode)
        {
            case 1: q = frac(p * (1.f + a * 7.f)); gain = juce::jmin(1.f, juce::jmin(p, 1.f - p) * 8.f); break;
            case 2: q = frac(p * (1.f + a * 7.f)); break;
            case 3: q = 0.5f + 0.5f * sg * std::pow(std::abs(t), 1.f / (1.f + a * 3.f)); break;
            case 4: q = 0.5f + 0.5f * sg * std::pow(std::abs(t), 1.f + a * 3.f); break;
            case 5: q = 0.5f + 0.5f * sg * std::pow(std::abs(t), std::pow(2.f, bi)); break;
            case 6: { const float wd = 1.f - a * 0.95f; if (p < wd) q = p / wd; else { q = 0; gain = 0; } break; }
            case 7: q = std::pow(p, 1.f + a * 3.f); break;
            case 8: q = 1.f - std::pow(1.f - p, 1.f + a * 3.f); break;
            case 9: q = std::pow(p, std::pow(2.f, bi)); break;
            case 10: if (p < a) gain = -1.f; break;
            case 11: q = p + ((p < 0.5f ? 2.f * p : 2.f - 2.f * p) - p) * a; break;
            case 12: q = p + (p * p * (3.f - 2.f * p) - p) * a * 2.f; break;
            case 13: q = p + 0.25f * a * std::sin(4.f * pi * p); break;
            case 14: q = p + (std::floor(p * 4.f) / 4.f - p) * a; break;
            case 15: q = p + (std::abs(2.f * frac(p * 3.f) - 1.f) - p) * a; break;
            case 16: { const float steps = std::floor(std::pow(2.f, 8.f - a * 6.f)); q = std::floor(p * steps) / steps; break; }
            case 17: q = p + m * a * 2.f; break;
            case 18: gain = 1.f - a + a * (m * 0.5f + 0.5f); break;
            case 19: gain = 1.f - a + a * m; break;
            default: break;
        }
        q = frac(q);
        return q < 1.f ? q : 0.f;
    }

    float fs = 44100.f, pitch = 60.f, velocity = 0, lastAmp = 0, subPhase = 0;
    float phase[numOsc][maxUnison] {}, prevOut[numOsc] {};
    double samplePos[numOsc][maxUnison] {};
    Envelope env[numEnv];
    Lfo lfo[numLfo];
    Filter filter;
    juce::Random rng;
};
}