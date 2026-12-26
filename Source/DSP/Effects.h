#pragma once
#include "Filters.h"
#include "Wavetable.h"

namespace sr
{
struct FxParams { float v[numFxKnobs]; int mode; double bpm; const SynthData* data; };

struct DelayLine
{
    std::vector<float> b;
    int mask = 0, w = 0;
    void init(int minSize)
    {
        const int n = juce::nextPowerOfTwo(minSize + 4);
        b.assign((size_t) n, 0.f); mask = n - 1; w = 0;
    }
    void push(float x) noexcept { b[(size_t) w] = x; w = (w + 1) & mask; }
    float read(float d) const noexcept
    {
        d = juce::jlimit(1.f, (float) (mask - 1), d);
        const float pos = (float) (w + mask + 1) - d;
        const int i = (int) pos;
        const float a = b[(size_t) (i & mask)];
        return a + (b[(size_t) ((i + 1) & mask)] - a) * (pos - (float) i);
    }
};
inline float mixDry(float dry, float wet, float m) noexcept { return dry + (wet - dry) * m; }

struct FxUnit
{
    int type = fxEmpty;
    float fs = 44100.f;
    virtual ~FxUnit() = default;
    virtual void prepare(double sampleRate) { fs = (float) sampleRate; }
    virtual void process(float* l, float* r, int n, const FxParams&) noexcept = 0; // n <= ctrlBlock
};

struct HyperFx : FxUnit
{
    DelayLine d[2];
    float ph = 0;
    void prepare(double s) override { FxUnit::prepare(s); for (auto& x : d) x.init((int) (s * 0.1)); }
    void process(float* l, float* r, int n, const FxParams& p) noexcept override
    {
        const int voices = 1 + (int) (p.v[2] * 6.f);
        const float rate = (0.05f + p.v[0] * p.v[0] * 6.f) / fs, depth = p.v[1] * 0.006f * fs;
        const float dim = (0.004f + p.v[3] * 0.02f) * fs, norm = 1.f / std::sqrt((float) voices);
        float* io[2] { l, r };
        for (int i = 0; i < n; ++i)
        {
            ph = std::fmod(ph + rate, 1.f);
            d[0].push(l[i]); d[1].push(r[i]);
            float wet[2] { 0.f, 0.f };
            for (int c = 0; c < 2; ++c)
                for (int v = 0; v < voices; ++v)
                {
                    const float phase = ph + (float) v / (float) voices + (float) c * 0.25f;
                    wet[c] += d[c].read(0.008f * fs + depth * (1.f + std::sin(2.f * pi * phase))) * norm;
                }
            const float dl = d[0].read(dim), dr = d[1].read(dim * 1.31f);
            wet[0] += (dl - dr) * p.v[4]; wet[1] += (dr - dl) * p.v[4];
            for (int c = 0; c < 2; ++c) io[c][i] = mixDry(io[c][i], wet[c], p.v[5]);
        }
    }
};

struct DistortionFx : FxUnit
{
    std::unique_ptr<juce::dsp::Oversampling<float>> os[2];
    DelayLine dry[2];
    OnePole pre[2], post[2];
    float dcX[2] {}, dcY[2] {}, hold[2] {}, ph[2] {}, smooth[2] {};
    int count[2] {};

    void prepare(double s) override
    {
        FxUnit::prepare(s);
        for (int i = 0; i < 2; ++i)
        {
            os[i] = std::make_unique<juce::dsp::Oversampling<float>>(2, (size_t) (i + 1),
                juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
            os[i]->initProcessing((size_t) ctrlBlock);
            dry[i].init(256);
        }
    }
    float shape(float x, int mode, float g, float drive, const SynthData* data) const noexcept
    {
        const float u = x * g;
        switch (mode)
        {
            case 0: return std::tanh(u + 0.35f) - 0.336376f;
            case 1: { const float c = juce::jlimit(-1.f, 1.f, u * 0.667f); return 1.5f * c - 0.5f * c * c * c; }
            case 2: return 0.6366f * std::atan(u * 1.8f) * 1.1f;
            case 3: return u / std::sqrt(1.f + u * u);
            case 4: return juce::jlimit(-1.f, 1.f, u);
            case 5: { float m = std::fmod(u - 1.f, 4.f); if (m < 0) m += 4.f; return std::abs(m - 2.f) - 1.f; }
            case 6: return std::sin(u * pi * 0.5f);
            case 7:
            {
                const float sq = std::abs(x) < 0.002f ? 0.f : (x > 0 ? 0.8f : -0.8f);
                return mixDry(juce::jlimit(-1.f, 1.f, u), sq, drive);
            }
            case 8: return u > 0 ? std::tanh(u) : 0.f;
            case 9: return std::tanh(std::abs(u));
            case 10: return u >= 0 ? std::tanh(u) : std::tanh(u * 0.4f) * 1.3f;
            case 14:
            case 15:
            {
                const float pos = (juce::jlimit(-1.f, 1.f, u) + 1.f) * 0.5f * (float) curveSize;
                const int i = juce::jmin((int) pos, curveSize - 1);
                const auto& t = data->shaper[(size_t) (mode - 14)];
                return (t[(size_t) i] + (t[(size_t) i + 1] - t[(size_t) i]) * (pos - (float) i)) * 2.f - 1.f;
            }
            default: return u;
        }
    }
    void process(float* l, float* r, int n, const FxParams& p) noexcept override
    {
        const float drive = p.v[0];
        const float g = p.mode >= 14 ? 1.f + drive * 7.f : 1.f + drive * drive * 30.f;
        const float tilt = (p.v[1] - 0.5f) * 24.f;
        const float preG = juce::Decibels::decibelsToGain(tilt * (1.f - p.v[2]));
        const float postG = juce::Decibels::decibelsToGain(tilt * p.v[2]);
        const float outG = juce::Decibels::decibelsToGain((p.v[3] - 0.667f) * 36.f);
        const int osMode = juce::jlimit(0, 2, (int) (p.v[4] * 2.99f));
        const float tg = std::tan(pi * 800.f / fs), G = tg / (1.f + tg);
        float* io[2] { l, r };
        float dryBuf[2][ctrlBlock];
        const float latency = osMode > 0 ? os[osMode - 1]->getLatencyInSamples() : 0.f;

        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                dry[c].push(io[c][i]);
                dryBuf[c][i] = dry[c].read(latency + 1.f);
                const float lo = pre[c].lp(io[c][i], G);
                io[c][i] = lo / preG + (io[c][i] - lo) * preG;
            }

        auto apply = [&](float* s, int len, int c, int factor)
        {
            for (int i = 0; i < len; ++i)
            {
                const float x = s[i];
                if (p.mode == 11)        // Downsample entero
                {
                    if (--count[c] <= 0) { count[c] = (1 + (int) (drive * drive * 60.f)) * factor; hold[c] = x; }
                    s[i] = hold[c];
                }
                else if (p.mode == 12)   // Bitcrush
                {
                    const float steps = std::pow(2.f, 11.f - drive * 10.f);
                    s[i] = std::round(x * steps) / steps;
                }
                else if (p.mode == 13)   // S&H fraccional suavizado
                {
                    ph[c] += std::pow(2.f, -drive * 7.f) / (float) factor;
                    if (ph[c] >= 1.f) { ph[c] -= 1.f; hold[c] = x; }
                    smooth[c] += (hold[c] - smooth[c]) * 0.6f;
                    s[i] = smooth[c];
                }
                else s[i] = shape(x, p.mode, g, drive, p.data);
            }
        };

        if (osMode > 0)
        {
            juce::dsp::AudioBlock<float> block(io, 2, (size_t) n);
            auto up = os[osMode - 1]->processSamplesUp(block);
            for (int c = 0; c < 2; ++c)
                apply(up.getChannelPointer((size_t) c), (int) up.getNumSamples(), c, 1 << osMode);
            os[osMode - 1]->processSamplesDown(block);
        }
        else
            for (int c = 0; c < 2; ++c) apply(io[c], n, c, 1);

        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float x = io[c][i];
                dcY[c] = x - dcX[c] + 0.9995f * dcY[c];
                dcX[c] = x;
                const float lo = post[c].lp(dcY[c], G);
                const float y = (lo / postG + (dcY[c] - lo) * postG) * outG;
                io[c][i] = mixDry(dryBuf[c][i], y, p.v[5]);
            }
    }
};

// Flanger y Chorus
struct ModDelayFx : FxUnit
{
    DelayLine d[2];
    OnePole tone[2];
    float ph = 0, last[2] {};
    bool chorus = false;
    explicit ModDelayFx(bool isChorus) : chorus(isChorus) {}
    void prepare(double s) override { FxUnit::prepare(s); for (auto& x : d) x.init((int) (s * 0.1)); }
    void process(float* l, float* r, int n, const FxParams& p) noexcept override
    {
        const float rate = (0.02f + p.v[0] * p.v[0] * 8.f) / fs;
        const float base = (chorus ? 0.005f + p.v[2] * 0.025f : 0.0002f + p.v[3] * 0.008f) * fs;
        const float depth = p.v[1] * (chorus ? 0.008f : 0.004f) * fs;
        const float fb = chorus ? p.v[3] * 0.7f : (p.v[2] - 0.5f) * 1.9f;
        const float stereo = chorus ? 0.25f : p.v[4] * 0.5f;
        const float G = chorus ? juce::jmin(0.99f, (1000.f + p.v[4] * 17000.f) * pi / fs) : 0.99f;
        float* io[2] { l, r };
        for (int i = 0; i < n; ++i)
        {
            ph = std::fmod(ph + rate, 1.f);
            for (int c = 0; c < 2; ++c)
            {
                const float m = 1.f + std::sin(2.f * pi * (ph + stereo * (float) c));
                float wet = d[c].read(base + depth * m + 1.f);
                if (chorus) wet = tone[c].lp((wet + d[c].read(base * 1.4f + depth * (2.f - m))) * 0.6f, G);
                d[c].push(std::tanh(io[c][i] + last[c] * fb));
                last[c] = wet;
                io[c][i] = mixDry(io[c][i], chorus ? wet : (io[c][i] + wet) * 0.7f, p.v[5]);
            }
        }
    }
};

struct PhaserFx : FxUnit
{
    OnePole ap[2][8];
    float ph = 0, last[2] {};
    void process(float* l, float* r, int n, const FxParams& p) noexcept override
    {
        ph = std::fmod(ph + (0.02f + p.v[0] * p.v[0] * 8.f) * (float) n / fs, 1.f);
        float* io[2] { l, r };
        for (int c = 0; c < 2; ++c)
        {
            const float lfo = std::sin(2.f * pi * (ph + p.v[4] * 0.5f * (float) c));
            const float f = juce::jlimit(30.f, fs * 0.4f, 80.f * std::pow(2.f, p.v[3] * 6.f + lfo * p.v[1] * 2.5f));
            const float tg = std::tan(pi * f / fs), G = tg / (1.f + tg);
            const float fb = (p.v[2] - 0.5f) * 1.85f;
            for (int i = 0; i < n; ++i)
            {
                float v = io[c][i] + last[c] * fb;
                for (auto& a : ap[c]) v = 2.f * a.lp(v, G) - v;
                last[c] = std::tanh(v);
                io[c][i] = mixDry(io[c][i], (io[c][i] + v) * 0.6f, p.v[5]);
            }
        }
    }
};

struct DelayFx : FxUnit // modos: Stereo, PingPong, Sync, Sync PingPong
{
    DelayLine d[2];
    OnePole tone[2];
    float cur[2] {};
    void prepare(double s) override { FxUnit::prepare(s); for (auto& x : d) x.init((int) (s * 2.5)); }
    void process(float* l, float* r, int n, const FxParams& p) noexcept override
    {
        float sec = 0.005f + p.v[0] * p.v[0] * 2.f;
        if (p.mode >= 2) sec = divBeats((int) ((1.f - p.v[0]) * 9.f + 0.5f)) * (float) (60.0 / p.bpm);
        sec = juce::jmin(sec, 2.4f);
        const bool ping = (p.mode % 2) == 1;
        const float target[2] { sec * fs, sec * fs * (0.75f + p.v[3] * 0.5f) };
        const float fb = p.v[1] * 0.97f;
        const float G = juce::jmin(0.99f, (600.f * std::pow(2.f, p.v[2] * 5.f)) * pi / fs);
        for (int i = 0; i < n; ++i)
        {
            float wet[2];
            for (int c = 0; c < 2; ++c)
            {
                cur[c] += (target[c] - cur[c]) * 0.0008f;
                wet[c] = tone[c].lp(d[c].read(cur[c]), G);
            }
            if (ping) { d[0].push((l[i] + r[i]) * 0.5f + wet[1] * fb); d[1].push(wet[0] * fb); }
            else      { d[0].push(l[i] + wet[0] * fb);                 d[1].push(r[i] + wet[1] * fb); }
            const float mid = (wet[0] + wet[1]) * 0.5f, side = (wet[0] - wet[1]) * 0.5f * p.v[4] * 2.f;
            l[i] = mixDry(l[i], l[i] + mid + side, p.v[5]);
            r[i] = mixDry(r[i], r[i] + mid - side, p.v[5]);
        }
    }
};

struct CompressorFx : FxUnit // modos: OTT, OTT Up, OTT Down, Single
{
    juce::dsp::LinkwitzRileyFilter<float> lowSplit, highSplit, lowAlign;
    float env[3] {};
    void prepare(double s) override
    {
        FxUnit::prepare(s);
        const juce::dsp::ProcessSpec spec { s, (juce::uint32) ctrlBlock, 2 };
        for (auto* f : { &lowSplit, &highSplit, &lowAlign }) f->prepare(spec);
        lowSplit.setCutoffFrequency(140.f);
        highSplit.setCutoffFrequency(2500.f);
        lowAlign.setCutoffFrequency(2500.f);
        lowAlign.setType(juce::dsp::LinkwitzRileyFilterType::allpass);
    }
    void process(float* l, float* r, int n, const FxParams& p) noexcept override
    {
        const float att = std::exp(-1.f / (fs * (0.0005f + p.v[1] * p.v[1] * 0.1f)));
        const float rel = std::exp(-1.f / (fs * (0.01f + p.v[2] * p.v[2] * 0.8f)));
        const float thresh = -40.f + p.v[3] * 36.f, out = juce::Decibels::decibelsToGain((p.v[4] - 0.5f) * 36.f);
        const bool single = p.mode == 3;
        const int bands = single ? 1 : 3;
        for (int i = 0; i < n; ++i)
        {
            const float in[2] { l[i], r[i] };
            float band[3][2] {};
            for (int c = 0; c < 2; ++c)
            {
                if (single) { band[0][c] = in[c]; continue; }
                float lo, rest;
                lowSplit.processSample(c, in[c], lo, rest);
                highSplit.processSample(c, rest, band[1][c], band[2][c]);
                band[0][c] = lowAlign.processSample(c, lo);
            }
            float sum[2] { 0.f, 0.f };
            for (int b = 0; b < bands; ++b)
            {
                const float peak = juce::jmax(std::abs(band[b][0]), std::abs(band[b][1]));
                const float co = peak > env[b] ? att : rel;
                env[b] = peak + (env[b] - peak) * co;
                const float db = juce::Decibels::gainToDecibels(env[b], -100.f);
                float gain = 0.f;
                if (db > thresh && p.mode != 1) gain = (thresh - db) * (single ? 0.75f : 0.85f);
                const float upT = thresh - 14.f;
                if (! single && p.mode != 2 && db < upT && db > -80.f)
                    gain = juce::jmin(24.f, (upT - db) * 0.6f) * juce::jlimit(0.f, 1.f, (db + 80.f) / 20.f);
                const float makeup = single ? 6.f : (b == 1 ? 3.f : 5.f);
                const float lin = juce::Decibels::decibelsToGain((gain + makeup) * p.v[0]);
                for (int c = 0; c < 2; ++c) sum[c] += band[b][c] * lin;
            }
            l[i] = mixDry(in[0], sum[0] * out, p.v[5]);
            r[i] = mixDry(in[1], sum[1] * out, p.v[5]);
        }
    }
};

struct DisperserFx : FxUnit
{
    static constexpr int maxStages = 64;
    SVF s[2][maxStages];
    float last[2] {};
    void process(float* l, float* r, int n, const FxParams& p) noexcept override
    {
        const int stages = 1 + (int) (p.v[0] * (maxStages - 1));
        const float base = 20.f * std::pow(2.f, p.v[1] * 10.f);
        const float k = 1.f / (0.3f + p.v[2] * p.v[2] * 10.f), fb = p.v[4] * 0.85f;
        float g[maxStages];
        for (int j = 0; j < stages; ++j)
        {
            const float off = ((float) j / (float) stages - 0.5f) * p.v[3] * 4.f;
            g[j] = std::tan(pi * juce::jlimit(20.f, fs * 0.45f, base * std::pow(2.f, off)) / fs);
        }
        float* io[2] { l, r };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                float v = io[c][i] + last[c] * fb;
                for (int j = 0; j < stages; ++j) { s[c][j].tick(v, g[j], k); v -= 2.f * s[c][j].bp; }
                last[c] = std::tanh(v);
                io[c][i] = mixDry(io[c][i], v * (1.f - fb * 0.4f), p.v[5]);
            }
    }
};

struct ReverbFx : FxUnit
{
    juce::Reverb verb;
    DelayLine pre[2];
    OnePole low[2];
    void prepare(double s) override
    {
        FxUnit::prepare(s);
        verb.setSampleRate(s);
        for (auto& x : pre) x.init((int) (s * 0.3));
    }
    void process(float* l, float* r, int n, const FxParams& p) noexcept override
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = p.v[0]; rp.damping = p.v[1]; rp.width = p.v[2];
        rp.wetLevel = 0.33f; rp.dryLevel = 0.f;
        verb.setParameters(rp);
        const float pd = 1.f + p.v[3] * 0.25f * fs;
        const float G = juce::jmin(0.5f, (20.f + p.v[4] * p.v[4] * 800.f) * pi / fs);
        float wl[ctrlBlock], wr[ctrlBlock];
        for (int i = 0; i < n; ++i)
        {
            pre[0].push(l[i]); pre[1].push(r[i]);
            const float a = pre[0].read(pd), b = pre[1].read(pd);
            wl[i] = a - low[0].lp(a, G); wr[i] = b - low[1].lp(b, G);
        }
        verb.processStereo(wl, wr, n);
        for (int i = 0; i < n; ++i) { l[i] = mixDry(l[i], wl[i], p.v[5]); r[i] = mixDry(r[i], wr[i], p.v[5]); }
    }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {};
    // kind: 0 low shelf, 1 bell, 2 high shelf (RBJ)
    void set(int kind, float fs, float f, float q, float db) noexcept
    {
        const float A = std::pow(10.f, db / 40.f), w0 = 2.f * pi * juce::jmin(f, fs * 0.45f) / fs;
        const float cs = std::cos(w0), al = std::sin(w0) / (2.f * q), sq = 2.f * std::sqrt(A) * al;
        float n0, n1, n2, d0, d1, d2;
        if (kind == 1)
        {
            n0 = 1 + al * A; n1 = -2 * cs; n2 = 1 - al * A; d0 = 1 + al / A; d1 = -2 * cs; d2 = 1 - al / A;
        }
        else
        {
            const float s = kind == 0 ? 1.f : -1.f;
            n0 = A * ((A + 1) - s * (A - 1) * cs + sq); n1 = s * 2 * A * ((A - 1) - s * (A + 1) * cs);
            n2 = A * ((A + 1) - s * (A - 1) * cs - sq); d0 = (A + 1) + s * (A - 1) * cs + sq;
            d1 = s * -2 * ((A - 1) + s * (A + 1) * cs);  d2 = (A + 1) + s * (A - 1) * cs - sq;
        }
        b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
    }
    float tick(int c, float x) noexcept
    {
        const float y = b0 * x + z1[c];
        z1[c] = b1 * x - a1 * y + z2[c];
        z2[c] = b2 * x - a2 * y;
        return y;
    }
};

struct EqFx : FxUnit
{
    Biquad band[3];
    void process(float* l, float* r, int n, const FxParams& p) noexcept override
    {
        band[0].set(0, fs, 150.f, 0.707f, (p.v[0] - 0.5f) * 36.f);
        band[1].set(1, fs, 100.f * std::pow(2.f, p.v[1] * 7.f), 0.3f + p.v[3] * 7.f, (p.v[2] - 0.5f) * 36.f);
        band[2].set(2, fs, 5000.f, 0.707f, (p.v[4] - 0.5f) * 36.f);
        float* io[2] { l, r };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                float y = io[c][i];
                for (auto& b : band) y = b.tick(c, y);
                io[c][i] = mixDry(io[c][i], y, p.v[5]);
            }
    }
};

struct FilterFx : FxUnit
{
    Filter filter;
    void prepare(double s) override { FxUnit::prepare(s); filter.prepare(s); }
    void process(float* l, float* r, int n, const FxParams& p) noexcept override
    {
        float wl[ctrlBlock], wr[ctrlBlock];
        std::copy(l, l + n, wl); std::copy(r, r + n, wr);
        filter.set(p.mode, p.v[0], p.v[1], p.v[2], p.v[3]);
        filter.process(wl, wr, n);
        const float gl = juce::jmin(1.f, 2.f - 2.f * p.v[4]), gr = juce::jmin(1.f, 2.f * p.v[4]);
        for (int i = 0; i < n; ++i) { l[i] = mixDry(l[i], wl[i] * gl, p.v[5]); r[i] = mixDry(r[i], wr[i] * gr, p.v[5]); }
    }
};

inline std::shared_ptr<FxUnit> createFx(int type, double sampleRate)
{
    std::shared_ptr<FxUnit> u;
    switch (type)
    {
        case fxHyper:     u = std::make_shared<HyperFx>(); break;
        case fxDist:      u = std::make_shared<DistortionFx>(); break;
        case fxFlanger:   u = std::make_shared<ModDelayFx>(false); break;
        case fxPhaser:    u = std::make_shared<PhaserFx>(); break;
        case fxChorus:    u = std::make_shared<ModDelayFx>(true); break;
        case fxDelay:     u = std::make_shared<DelayFx>(); break;
        case fxComp:      u = std::make_shared<CompressorFx>(); break;
        case fxDisperser: u = std::make_shared<DisperserFx>(); break;
        case fxReverb:    u = std::make_shared<ReverbFx>(); break;
        case fxEq:        u = std::make_shared<EqFx>(); break;
        case fxFilter:    u = std::make_shared<FilterFx>(); break;
        default:          return {};
    }
    u->type = type;
    u->prepare(sampleRate);
    return u;
}

struct FxChain
{
    struct Item { int slot; std::shared_ptr<FxUnit> unit; };
    std::vector<Item> items; // solo slots activos; construido fuera del hilo de audio
};
}