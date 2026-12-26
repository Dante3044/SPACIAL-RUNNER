#pragma once
#include "../Common.h"

namespace sr
{
struct Wavetable
{
    static constexpr int order = 11, size = 1 << order, levels = 11;
    int frames = 0;
    std::vector<float> data;

    const float* get(int frame, int level) const { return data.data() + (size_t) (frame * levels + level) * (size + 1); }

    float read(float position, int level, float phase) const noexcept
    {
        const float fp = juce::jlimit(0.f, 1.f, position) * (float) (frames - 1);
        const int f0 = (int) fp, f1 = juce::jmin(f0 + 1, frames - 1);
        const float x = phase * (float) size;
        const int i = juce::jlimit(0, size - 1, (int) x);
        const float frac = x - (float) i, mixF = fp - (float) f0;
        const float* a = get(f0, level);
        const float* b = get(f1, level);
        const float va = a[i] + (a[i + 1] - a[i]) * frac;
        const float vb = b[i] + (b[i + 1] - b[i]) * frac;
        return va + (vb - va) * mixF;
    }

    static int levelFor(float increment) noexcept
    {
        const float maxHarm = 0.45f / juce::jmax(increment, 1.0e-6f);
        int level = 0;
        while (level < levels - 1 && (float) (1024 >> level) > maxHarm) ++level;
        return level;
    }

    // Mipmaps limitados en banda (solo hilo de mensajes)
    static std::shared_ptr<const Wavetable> build(const std::vector<std::vector<float>>& source)
    {
        auto wt = std::make_shared<Wavetable>();
        wt->frames = (int) source.size();
        wt->data.assign((size_t) wt->frames * levels * (size + 1), 0.f);
        juce::dsp::FFT fft(order);
        std::vector<float> spec((size_t) size * 2), work((size_t) size * 2);

        for (int f = 0; f < wt->frames; ++f)
        {
            std::fill(spec.begin(), spec.end(), 0.f);
            std::copy(source[(size_t) f].begin(), source[(size_t) f].begin() + size, spec.begin());
            fft.performRealOnlyForwardTransform(spec.data());
            float norm = 1.f;

            for (int l = 0; l < levels; ++l)
            {
                const int maxH = juce::jmin(1023, 1024 >> l);
                work = spec;
                work[0] = work[1] = 0.f;
                for (int k = maxH + 1; k < size - maxH; ++k)
                    work[(size_t) k * 2] = work[(size_t) k * 2 + 1] = 0.f;
                fft.performRealOnlyInverseTransform(work.data());

                if (l == 0)
                {
                    float peak = 0.f;
                    for (int i = 0; i < size; ++i) peak = juce::jmax(peak, std::abs(work[(size_t) i]));
                    norm = peak > 1.0e-5f ? 1.f / peak : 0.f;
                }
                float* dst = wt->data.data() + (size_t) (f * levels + l) * (size + 1);
                for (int i = 0; i < size; ++i) dst[i] = work[(size_t) i] * norm;
                dst[size] = dst[0];
            }
        }
        return wt;
    }
};

struct FactoryTables
{
    std::array<std::shared_ptr<const Wavetable>, 5> t;

    FactoryTables()
    {
        using Frames = std::vector<std::vector<float>>;
        const int n = Wavetable::size;
        auto make = [n](int count, auto fn)
        {
            Frames fr((size_t) count, std::vector<float>((size_t) n, 0.f));
            for (int f = 0; f < count; ++f)
                for (int i = 0; i < n; ++i)
                    fr[(size_t) f][(size_t) i] = fn(f, (float) i / (float) n);
            return Wavetable::build(fr);
        };

        t[wBasic] = make(4, [](int f, float p)
        {
            if (f == 0) return std::sin(2.f * pi * p);
            if (f == 1) return 1.f - 4.f * std::abs(std::fmod(p + 0.25f, 1.f) - 0.5f);
            if (f == 2) return 1.f - 2.f * std::fmod(p + 0.5f, 1.f);
            return p < 0.5f ? 1.f : -1.f;
        });
        t[wNebula] = make(16, [](int f, float p)
        {
            float s = 0.f;
            const float centre = 2.f + (float) f * 1.5f;
            for (int k = 1; k <= 40; ++k)
            {
                const float d = ((float) k - centre) / 3.f;
                s += (1.f / (float) k + std::exp(-d * d) * 0.6f) * std::sin(2.f * pi * p * (float) k + (float) k * 0.4f);
            }
            return s;
        });
        t[wPwm] = make(16, [](int f, float p) { return p < 0.5f - (float) f * 0.03f ? 1.f : -1.f; });
        t[wVocal] = make(5, [](int f, float p)
        {
            static const float fm[5][3] { { 7, 11, 24 }, { 4, 18, 25 }, { 3, 22, 30 }, { 5, 8, 24 }, { 3, 7, 22 } };
            float s = 0.f;
            for (int k = 1; k <= 48; ++k)
            {
                float amp = 0.05f / (float) k;
                for (int j = 0; j < 3; ++j)
                {
                    const float d = ((float) k - fm[f][j]) / 1.8f;
                    amp += std::exp(-d * d) / (float) (j + 1);
                }
                s += amp * std::sin(2.f * pi * p * (float) k);
            }
            return s;
        });
        t[wDigital] = make(16, [](int f, float p)
        {
            const int step = (int) (p * 32.f);
            const float r = std::sin((float) (step * 127 + f * 17) * 12.9898f) * 43758.5453f;
            return (r - std::floor(r)) * 1.2f - 0.6f + std::sin(2.f * pi * p);
        });
    }
};

struct Sample
{
    juce::AudioBuffer<float> audio; // 2 canales, +1 muestra de guarda
    double rate = 44100.0;
    int length = 0;
};

inline std::shared_ptr<const Wavetable> tableFromSample(const Sample& s)
{
    constexpr int count = 32, n = Wavetable::size;
    std::vector<std::vector<float>> frames(count, std::vector<float>((size_t) n, 0.f));
    for (int f = 0; f < count; ++f)
    {
        const int start = (int) ((double) juce::jmax(0, s.length - n) * f / (count - 1));
        auto& fr = frames[(size_t) f];
        for (int i = 0; i < n && start + i < s.length; ++i)
            fr[(size_t) i] = 0.5f * (s.audio.getSample(0, start + i) + s.audio.getSample(1, start + i));
        const float diff = fr[n - 1] - fr[0];          // cierra el ciclo
        for (int i = 0; i < n; ++i) fr[(size_t) i] -= diff * (float) i / (float) (n - 1);
    }
    return Wavetable::build(frames);
}

struct SynthData
{
    std::shared_ptr<const FactoryTables> factory;
    std::array<std::shared_ptr<const Wavetable>, numOsc> draw, sampleWt;
    std::array<std::shared_ptr<const Sample>, numOsc> sample;
    std::array<std::array<float, curveSize + 1>, numLfo> lfo {};
    std::array<std::array<float, curveSize + 1>, 2> shaper {};

    const Wavetable* table(int osc, int wave) const noexcept
    {
        if (wave == wDraw && draw[(size_t) osc]) return draw[(size_t) osc].get();
        if (wave == wSampleWt && sampleWt[(size_t) osc]) return sampleWt[(size_t) osc].get();
        return factory->t[(size_t) (wave < 5 ? juce::jmax(0, wave) : 0)].get();
    }
};
}