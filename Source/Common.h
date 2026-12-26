#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include <algorithm>
#include <cmath>

namespace sr
{
constexpr int numOsc = 3, numEnv = 3, numLfo = 3, numSlots = 50, numFxKnobs = 6;
constexpr int numRoutes = 32, maxVoices = 32, maxUnison = 16, ctrlBlock = 32;
constexpr int drawSize = 512, curveSize = 512;
constexpr float pi = juce::MathConstants<float>::pi;

enum OscKnob { oLevel, oPan, oWtPos, oWarp, oFine, oDetune, oBlend, oRand, numOscKnobs };
enum FltKnob { fCut, fRes, fDrive, fFat, fPan, fMix, numFltKnobs };
constexpr int destFilter = numOsc * numOscKnobs;          // 24
constexpr int destPitch  = destFilter + numFltKnobs;      // 30
constexpr int destFx     = destPitch + 1;                 // 31
constexpr int numDests   = destFx + numSlots * numFxKnobs;

enum Source { sNone, sEnv1, sEnv2, sEnv3, sLfo1, sLfo2, sLfo3, sVelocity, sWheel, numSources };
enum FxType { fxEmpty, fxHyper, fxDist, fxFlanger, fxPhaser, fxChorus, fxDelay, fxComp,
              fxDisperser, fxReverb, fxEq, fxFilter, numFxTypes };
enum Wave { wBasic, wNebula, wPwm, wVocal, wDigital, wDraw, wSampleWt, wSample };

inline juce::StringArray sourceNames() { return { "-", "ENV 1", "ENV 2", "ENV 3", "LFO 1", "LFO 2", "LFO 3", "Velocity", "Mod Wheel" }; }
inline juce::StringArray waveNames() { return { "Basic Shapes", "Nebula Harmonics", "Pulse Width", "Vocal", "Digital", "Draw", "Sample to WT", "Sample" }; }
inline juce::StringArray warpNames()
{
    return { "Off", "Sync (Window)", "Sync (No Window)", "Bend +", "Bend -", "Bend +/-", "PWM", "Asym +", "Asym -", "Asym +/-",
             "Flip", "Mirror", "Remap 1", "Remap 2", "Remap 3", "Remap 4", "Quantize", "FM", "AM", "RM" };
}
inline juce::StringArray divNames() { return { "4/1", "2/1", "1/1", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/32" }; }
inline float divBeats(int i)
{
    static const float b[] { 16.f, 8.f, 4.f, 2.f, 1.f, 2.f / 3.f, 0.5f, 1.f / 3.f, 0.25f, 0.125f };
    return b[juce::jlimit(0, 9, i)];
}
inline juce::StringArray fxNames()
{
    return { "Empty", "Hyper/Dimension", "Distortion", "Flanger", "Phaser", "Chorus", "Delay",
             "Compressor", "Disperser", "Reverb", "Equalizer", "Filter" };
}
inline juce::StringArray distNames()
{
    return { "Tube", "Soft Clip", "Overdrive", "Tape / Saturation", "Hard Clip", "Linear Fold", "Sin Fold", "Zero Square",
             "Diode 1", "Diode 2", "Asym", "Downsample", "Quantize", "S&H", "X-Shaper A", "X-Shaper B" };
}
inline juce::StringArray fxKnobNames(int type)
{
    switch (type)
    {
        case fxHyper:     return { "Rate", "Detune", "Voices", "Dim Size", "Dim Amt", "Mix" };
        case fxDist:      return { "Drive", "Tilt", "Pre/Post", "Output", "OvrSmpl", "Mix" };
        case fxFlanger:   return { "Rate", "Depth", "Feedbk", "Delay", "Stereo", "Mix" };
        case fxPhaser:    return { "Rate", "Depth", "Feedbk", "Freq", "Stereo", "Mix" };
        case fxChorus:    return { "Rate", "Depth", "Delay", "Feedbk", "Tone", "Mix" };
        case fxDelay:     return { "Time", "Feedbk", "Tone", "Offset", "Width", "Mix" };
        case fxComp:      return { "Depth", "Attack", "Release", "Thresh", "Output", "Mix" };
        case fxDisperser: return { "Amount", "Freq", "Pinch", "Spread", "Feedbk", "Mix" };
        case fxReverb:    return { "Size", "Damp", "Width", "PreDly", "LowCut", "Mix" };
        case fxEq:        return { "Low", "Mid Freq", "Mid", "Mid Q", "High", "Mix" };
        case fxFilter:    return { "Cutoff", "Res", "Drive", "Fat/Var", "Pan", "Mix" };
        default:          return { "-", "-", "-", "-", "-", "-" };
    }
}
inline std::array<float, 6> fxDefaults(int type)
{
    switch (type)
    {
        case fxHyper:     return { .3f, .3f, .5f, .4f, .3f, .5f };
        case fxDist:      return { .3f, .5f, .5f, .667f, .5f, 1.f };
        case fxFlanger:   return { .2f, .6f, .7f, .2f, .5f, .5f };
        case fxPhaser:    return { .2f, .6f, .6f, .5f, .5f, .5f };
        case fxChorus:    return { .25f, .4f, .4f, .2f, .7f, .4f };
        case fxDelay:     return { .45f, .35f, .5f, .5f, 1.f, .25f };
        case fxComp:      return { .4f, .3f, .4f, .5f, .5f, 1.f };
        case fxDisperser: return { .35f, .4f, .3f, .2f, 0.f, 1.f };
        case fxReverb:    return { .6f, .4f, 1.f, .1f, .2f, .25f };
        case fxEq:        return { .5f, .5f, .5f, .3f, .5f, 1.f };
        case fxFilter:    return { .85f, .15f, 0.f, .5f, .5f, 1.f };
        default:          return { 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
    }
}

// ---------- Parameter IDs ----------
inline juce::String oscId(int i, const juce::String& n) { return "osc" + juce::String(i + 1) + "_" + n; }
inline juce::String envId(int i, const juce::String& n) { return "env" + juce::String(i + 1) + "_" + n; }
inline juce::String lfoId(int i, const juce::String& n) { return "lfo" + juce::String(i + 1) + "_" + n; }
inline juce::String fxId(int i, const juce::String& n)  { return "fx" + juce::String(i + 1) + "_" + n; }
inline juce::String modId(int i, const juce::String& n) { return "mod" + juce::String(i + 1) + "_" + n; }
inline const char* oscKnobId(int k)
{
    static const char* n[] { "level", "pan", "wtpos", "warpamt", "fine", "detune", "blend", "rand" };
    return n[k];
}
inline const char* fltKnobId(int k)
{
    static const char* n[] { "flt_cut", "flt_res", "flt_drive", "flt_fat", "flt_pan", "flt_mix" };
    return n[k];
}
inline juce::String destName(int d)
{
    if (d < destFilter) return "OSC " + juce::String(d / numOscKnobs + 1) + " " + oscKnobId(d % numOscKnobs);
    if (d < destPitch)  return juce::String(fltKnobId(d - destFilter)).replace("flt_", "Filter ");
    if (d == destPitch) return "Master Pitch";
    const int rel = d - destFx;
    return "FX " + juce::String(rel / numFxKnobs + 1) + " Knob " + juce::String(rel % numFxKnobs + 1);
}

// Intercambio sin locks: publica el hilo de mensajes, consume el de audio.
template <typename T>
class RealtimeSwap
{
public:
    ~RealtimeSwap() { delete pending.load(); delete retired.load(); delete current; }
    void publish(std::unique_ptr<T> next) { collect(); delete pending.exchange(next.release()); }
    void collect() { delete retired.exchange(nullptr); }
    T* acquire() noexcept
    {
        if (retired.load() == nullptr)
            if (auto* p = pending.exchange(nullptr)) { retired.store(current); current = p; }
        return current;
    }
private:
    std::atomic<T*> pending { nullptr }, retired { nullptr };
    T* current = nullptr;
};
}