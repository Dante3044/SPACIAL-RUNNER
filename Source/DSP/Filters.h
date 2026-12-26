#pragma once
#include "../Common.h"

namespace sr
{
enum class Fam { ladder, low, high, band, peak, notch, morph2, dual, morph3, comb, flange, phaser, fphaser,
                 lowEq, bandEq, highEq, ring, sampHold, combs, allpasses, reverb, french, german, addBass,
                 formant, reject, distComb, scream };
struct FilterDef { const char* name; int cat; Fam fam; int a; int b; };

// Shapes: 0 L6, 1 L12, 2 H6, 3 H12, 4 B12, 5 P12, 6 N12
inline const std::vector<FilterDef>& filterDefs()
{
    static const std::vector<FilterDef> d = []
    {
        std::vector<FilterDef> v;
        static const char* normal[] { "MG Low 6","MG Low 12","MG Low 18","MG Low 24","Low 6","Low 12","Low 18","Low 24",
            "High 6","High 12","High 18","High 24","Band 12","Band 24","Peak 12","Peak 24","Notch 12","Notch 24" };
        const Fam nf[] { Fam::ladder, Fam::low, Fam::high };
        for (int i = 0; i < 12; ++i) v.push_back({ normal[i], 0, nf[i / 4], (i % 4) + 1, 0 });
        v.push_back({ normal[12], 0, Fam::band, 1, 0 });  v.push_back({ normal[13], 0, Fam::band, 2, 0 });
        v.push_back({ normal[14], 0, Fam::peak, 1, 0 });  v.push_back({ normal[15], 0, Fam::peak, 2, 0 });
        v.push_back({ normal[16], 0, Fam::notch, 1, 0 }); v.push_back({ normal[17], 0, Fam::notch, 2, 0 });

        v.insert(v.end(), {
            { "LH 6", 1, Fam::morph2, 0, 2 }, { "LH 12", 1, Fam::morph2, 1, 3 }, { "LB 12", 1, Fam::morph2, 1, 4 },
            { "LP 12", 1, Fam::morph2, 1, 5 }, { "LN 12", 1, Fam::morph2, 1, 6 }, { "HB 12", 1, Fam::morph2, 3, 4 },
            { "HP 12", 1, Fam::morph2, 3, 5 }, { "HN 12", 1, Fam::morph2, 3, 6 }, { "BP 12", 1, Fam::morph2, 4, 5 },
            { "BN 12", 1, Fam::morph2, 4, 6 }, { "PP 12", 1, Fam::dual, 5, 5 }, { "PN 12", 1, Fam::dual, 5, 6 },
            { "NN 12", 1, Fam::dual, 6, 6 },
            { "L/B/H 12", 1, Fam::morph3, 4, 1 }, { "L/B/H 24", 1, Fam::morph3, 4, 2 },
            { "L/P/H 12", 1, Fam::morph3, 5, 1 }, { "L/P/H 24", 1, Fam::morph3, 5, 2 },
            { "L/N/H 12", 1, Fam::morph3, 6, 1 }, { "L/N/H 24", 1, Fam::morph3, 6, 2 },
            { "B/P/N 12", 1, Fam::morph3, 0, 1 }, { "B/P/N 24", 1, Fam::morph3, 0, 2 } });

        // a = filtro en lazo (0 none, 1 L6, 2 H6, 3 HL6), b = signo
        static const char* cmb[] { "Cmb +","Cmb -","Cmb L6+","Cmb L6-","Cmb H6+","Cmb H6-","Cmb HL6+","Cmb HL6-" };
        static const char* flg[] { "Flg +","Flg -","Flg L6+","Flg L6-","Flg H6+","Flg H6-","Flg HL6+","Flg HL6-" };
        for (int i = 0; i < 8; ++i) v.push_back({ cmb[i], 2, Fam::comb, i / 2, (i % 2) ? -1 : 1 });
        for (int i = 0; i < 8; ++i) v.push_back({ flg[i], 2, Fam::flange, i / 2, (i % 2) ? -1 : 1 });
        // phaser: a = etapas, b = signo * (1 + lazo)
        v.insert(v.end(), {
            { "Phs 12+", 2, Fam::phaser, 2, 1 }, { "Phs 12-", 2, Fam::phaser, 2, -1 },
            { "Phs 24+", 2, Fam::phaser, 4, 1 }, { "Phs 24-", 2, Fam::phaser, 4, -1 },
            { "Phs 36+", 2, Fam::phaser, 6, 1 }, { "Phs 36-", 2, Fam::phaser, 6, -1 },
            { "Phs 48+", 2, Fam::phaser, 8, 1 }, { "Phs 48-", 2, Fam::phaser, 8, -1 },
            { "Phs 48L6+", 2, Fam::phaser, 8, 2 }, { "Phs 48L6-", 2, Fam::phaser, 8, -2 },
            { "Phs 48H6+", 2, Fam::phaser, 8, 3 }, { "Phs 48H6-", 2, Fam::phaser, 8, -3 },
            { "Phs 48HL6+", 2, Fam::phaser, 8, 4 }, { "Phs 48HL6-", 2, Fam::phaser, 8, -4 },
            { "FPhs 12HL6+", 2, Fam::fphaser, 4, 4 }, { "FPhs 12HL6-", 2, Fam::fphaser, 4, -4 },

            { "Low EQ 6", 3, Fam::lowEq, 1, 0 }, { "Low EQ 12", 3, Fam::lowEq, 2, 0 }, { "Band EQ 12", 3, Fam::bandEq, 0, 0 },
            { "High EQ 6", 3, Fam::highEq, 1, 0 }, { "High EQ 12", 3, Fam::highEq, 2, 0 },
            { "Ring Mod", 3, Fam::ring, 1, 0 }, { "Ring Modx2", 3, Fam::ring, 2, 0 },
            { "SampHold", 3, Fam::sampHold, 0, 0 }, { "SampHold-", 3, Fam::sampHold, 1, 0 },
            { "Combs", 3, Fam::combs, 0, 0 }, { "Allpasses", 3, Fam::allpasses, 0, 0 }, { "Reverb", 3, Fam::reverb, 0, 0 },
            { "French LP", 3, Fam::french, 0, 0 }, { "German LP", 3, Fam::german, 0, 0 }, { "Add Bass", 3, Fam::addBass, 0, 0 },
            { "Formant-I", 3, Fam::formant, 0, 0 }, { "Formant-II", 3, Fam::formant, 1, 0 }, { "Formant-III", 3, Fam::formant, 2, 0 },
            { "Bandreject", 3, Fam::reject, 0, 0 },
            { "Dist.Comb 1 LP", 3, Fam::distComb, 1, 0 }, { "Dist.Comb 1 BP", 3, Fam::distComb, 1, 1 },
            { "Dist.Comb 2 LP", 3, Fam::distComb, 2, 0 }, { "Dist.Comb 2 BP", 3, Fam::distComb, 2, 1 },
            { "Scream LP", 3, Fam::scream, 0, 0 }, { "Scream BP", 3, Fam::scream, 1, 0 } });
        return v;
    }();
    return d;
}
inline juce::StringArray filterNames()
{
    juce::StringArray a;
    for (auto& d : filterDefs()) a.add(d.name);
    return a;
}

struct SVF
{
    float ic1 = 0, ic2 = 0, lp = 0, bp = 0, hp = 0;
    void tick(float v0, float g, float k) noexcept
    {
        const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        lp = v2; bp = k * v1; hp = v0 - k * v1 - v2;
    }
};
struct OnePole
{
    float z = 0;
    float lp(float x, float G) noexcept { const float v = (x - z) * G, y = v + z; z = y + v; return y; }
};

class Filter
{
public:
    static constexpr int bufSize = 8192, mask = bufSize - 1;

    void prepare(double sampleRate)
    {
        fs = (float) sampleRate;
        for (auto& c : ch) c.buf.assign(bufSize, 0.f);
        reset();
    }
    void reset() noexcept
    {
        for (auto& c : ch)
        {
            std::fill(c.buf.begin(), c.buf.end(), 0.f);
            for (auto& s : c.svf) s = SVF();
            for (auto& p : c.pole) p = OnePole();
            c.loopL = c.loopH = OnePole();
            c.stage.fill(0.f);
            c.fb = c.hold = c.phase = c.phase2 = 0.f;
            c.write = 0;
        }
    }
    void set(int newType, float cut01, float res01, float drive01, float fat01) noexcept
    {
        newType = juce::jlimit(0, (int) filterDefs().size() - 1, newType);
        if (newType != type) { type = newType; reset(); }
        freq = juce::jlimit(16.f, fs * 0.45f, 20.f * std::pow(2.f, cut01 * 10.f));
        res = res01; drive = drive01; fat = fat01;
        g = gFor(freq);
        k = 2.f - 1.96f * res;
    }
    void process(float* left, float* right, int n) noexcept
    {
        float* io[2] { left, right };
        const auto& def = filterDefs()[(size_t) type];
        const float inGain = 1.f + drive * 7.f, outGain = 1.f / (1.f + drive * 2.f);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                float x = io[c][i];
                if (drive > 0.001f) x = std::tanh(x * inGain) * outGain;
                float y = tick(ch[c], def, x);
                if (! std::isfinite(y)) { reset(); y = 0.f; }
                io[c][i] = juce::jlimit(-8.f, 8.f, y);
            }
    }

private:
    struct Channel
    {
        SVF svf[4];
        OnePole pole[8], loopL, loopH;
        std::array<float, 4> stage {};
        float fb = 0, hold = 0, phase = 0, phase2 = 0;
        std::vector<float> buf;
        int write = 0;
    };
    std::array<Channel, 2> ch;
    float fs = 44100.f, freq = 1000.f, res = 0, drive = 0, fat = 0.5f, g = 0.1f, k = 2.f;
    int type = 0;

    float gFor(float f) const noexcept { return std::tan(pi * juce::jlimit(10.f, fs * 0.45f, f) / fs); }
    float poleG(float f) const noexcept { const float t = gFor(f); return t / (1.f + t); }

    static float readDelay(const Channel& c, float delay) noexcept
    {
        delay = juce::jlimit(1.f, (float) (bufSize - 2), delay);
        const float pos = (float) c.write - delay + (float) bufSize;
        const int i = (int) pos;
        const float a = c.buf[(size_t) (i & mask)];
        return a + (c.buf[(size_t) ((i + 1) & mask)] - a) * (pos - (float) i);
    }
    static void push(Channel& c, float v) noexcept { c.buf[(size_t) c.write] = v; c.write = (c.write + 1) & mask; }

    float loopFilter(Channel& c, float v, int mode) noexcept
    {
        if (mode == 1 || mode == 3) v = c.loopL.lp(v, poleG(freq * (2.f + fat * 10.f)));
        if (mode == 2 || mode == 3) v -= c.loopH.lp(v, poleG(40.f + fat * fat * 1500.f));
        return v;
    }
    float shape(Channel& c, int stageIdx, int s, float x, float gg, float kk) noexcept
    {
        if (s == 0) return c.pole[stageIdx].lp(x, gg / (1.f + gg));
        if (s == 2) return x - c.pole[stageIdx].lp(x, gg / (1.f + gg));
        auto& f = c.svf[stageIdx];
        f.tick(x, gg, kk);
        switch (s)
        {
            case 1: return f.lp;
            case 3: return f.hp;
            case 4: return f.bp;
            case 5: return x + f.bp * 3.f;
            default: return f.lp + f.hp;
        }
    }
    float ladder(Channel& c, float x, int poles, float hard) noexcept
    {
        const float G = g / (1.f + g), fbk = res * 3.9f;
        const float S = (G * G * G * c.stage[0] + G * G * c.stage[1] + G * c.stage[2] + c.stage[3]) / (1.f + g);
        float u = (x * (1.f + res) - fbk * S) / (1.f + fbk * G * G * G * G);
        u = std::tanh(u * hard) / hard;
        float out = u;
        for (int i = 0; i < 4; ++i)
        {
            const float v = (u - c.stage[(size_t) i]) * G, y = v + c.stage[(size_t) i];
            c.stage[(size_t) i] = y + v;
            u = y;
            if (i == poles - 1) out = y;
        }
        return out;
    }

    float tick(Channel& c, const FilterDef& d, float x) noexcept
    {
        switch (d.fam)
        {
            case Fam::ladder: return ladder(c, x, d.a, 1.f + fat);
            case Fam::low:
            case Fam::high:
            {
                const bool hi = d.fam == Fam::high;
                const int s6 = hi ? 2 : 0, s12 = hi ? 3 : 1;
                if (d.a == 1) return shape(c, 0, s6, x, g, k);
                float y = shape(c, 0, s12, x, g, k);
                if (d.a == 3) y = shape(c, 1, s6, y, g, k);
                if (d.a == 4) y = shape(c, 1, s12, y, g, 1.414f);
                return y;
            }
            case Fam::band:
            case Fam::peak:
            case Fam::notch:
            {
                const int s = d.fam == Fam::band ? 4 : d.fam == Fam::peak ? 5 : 6;
                float y = shape(c, 0, s, x, g, k);
                return d.a == 2 ? shape(c, 1, s, y, g, k) : y;
            }
            case Fam::morph2:
            {
                const float a = shape(c, 0, d.a, x, g, k), b = shape(c, 1, d.b, x, g, k);
                return a + (b - a) * fat;
            }
            case Fam::dual:
            {
                const float y = shape(c, 0, d.a, x, g, k);
                return shape(c, 1, d.b, y, gFor(freq * std::pow(2.f, fat * 4.f)), k);
            }
            case Fam::morph3:
            {
                const float m = fat * 2.f;
                const int sa = d.a == 0 ? 4 : 1, sb = d.a == 0 ? 5 : d.a, sc = d.a == 0 ? 6 : 3;
                float a = shape(c, 0, sa, x, g, k), b = shape(c, 1, sb, x, g, k), e = shape(c, 2, sc, x, g, k);
                float y = m < 1.f ? a + (b - a) * m : b + (e - b) * (m - 1.f);
                if (d.b == 2) y = shape(c, 3, m < 0.5f ? sa : m < 1.5f ? sb : sc, y, g, 1.414f);
                return y;
            }
            case Fam::comb:
            {
                const float dl = loopFilter(c, readDelay(c, fs / freq), d.a);
                const float y = x + (float) d.b * (0.3f + res * 0.68f) * dl;
                push(c, std::tanh(y * 0.5f) * 2.f);
                return y * 0.6f;
            }
            case Fam::flange:
            {
                const float dl = loopFilter(c, readDelay(c, fs / freq), d.a);
                push(c, x + (float) d.b * res * 0.92f * dl);
                return (x + (float) d.b * dl) * 0.6f;
            }
            case Fam::phaser:
            case Fam::fphaser:
            {
                const float sign = d.b < 0 ? -1.f : 1.f;
                float v = x + sign * res * 0.9f * c.fb;
                for (int i = 0; i < d.a; ++i)
                {
                    const float spread = d.fam == Fam::fphaser ? std::pow(1.3f + fat, (float) i) : 1.f + fat * 0.3f * (float) i;
                    v = 2.f * c.pole[i].lp(v, poleG(freq * spread)) - v;
                }
                c.fb = std::tanh(loopFilter(c, v, std::abs(d.b) - 1));
                return (x + sign * v) * 0.6f;
            }
            case Fam::lowEq:
            case Fam::highEq:
            {
                const bool hi = d.fam == Fam::highEq;
                const float part = shape(c, 0, d.a == 1 ? (hi ? 2 : 0) : (hi ? 3 : 1), x, g, 1.414f);
                return x + (juce::Decibels::decibelsToGain((res - 0.5f) * 36.f) - 1.f) * part;
            }
            case Fam::bandEq:
            {
                c.svf[0].tick(x, g, 2.f - fat * 1.8f);
                return x + (juce::Decibels::decibelsToGain((res - 0.5f) * 36.f) - 1.f) * c.svf[0].bp;
            }
            case Fam::ring:
            {
                c.phase = std::fmod(c.phase + freq / fs, 1.f);
                c.phase2 = std::fmod(c.phase2 + freq * (1.5f + fat) / fs, 1.f);
                float y = x * std::sin(2.f * pi * c.phase);
                if (d.a == 2) y *= std::sin(2.f * pi * c.phase2) * 1.4f;
                return x + (y - x) * (0.5f + res * 0.5f);
            }
            case Fam::sampHold:
            {
                c.phase += juce::jmin(1.f, freq * 2.f / fs);
                if (c.phase >= 1.f) { c.phase -= 1.f; c.hold = x + c.hold * res * 0.5f; }
                return d.a == 1 ? x - c.hold : c.hold;
            }
            case Fam::combs:
            {
                const float base = fs / freq;
                const float a = readDelay(c, base), b = readDelay(c, base * (1.2f + fat));
                push(c, std::tanh(x + (a + b) * 0.5f * res * 0.95f));
                return (a + b + x) * 0.45f;
            }
            case Fam::allpasses:
            {
                const float dl = readDelay(c, fs / freq), gain = 0.3f + res * 0.6f;
                const float v = x + gain * dl;
                push(c, std::tanh(v * 0.5f) * 2.f);
                float y = dl - gain * v;
                for (int i = 0; i < 4; ++i) y = 2.f * c.pole[i].lp(y, poleG(freq * (float) (i + 1))) - y;
                return y;
            }
            case Fam::reverb:
            {
                const float base = juce::jmin(fs / freq * 4.f, (float) bufSize * 0.45f);
                const float sum = readDelay(c, base) - readDelay(c, base * 1.37f)
                                + readDelay(c, base * 1.71f) + readDelay(c, base * 2.13f);
                const float damp = c.loopL.lp(sum * 0.25f, poleG(1000.f + fat * 12000.f));
                push(c, x + damp * (0.4f + res * 0.57f));
                return x * 0.5f + sum * 0.35f;
            }
            case Fam::french:
            {
                const float y = shape(c, 0, 1, x + 0.1f * fat * x * x, g, 2.f - 1.9f * res);
                return std::tanh(shape(c, 1, 1, y, g, 1.1f));
            }
            case Fam::german: return ladder(c, x, 4, 2.f + fat * 3.f) * 1.2f;
            case Fam::addBass:
            {
                c.svf[0].tick(x, g, 2.f - res * 1.7f);
                return x + c.svf[0].lp * (0.5f + fat * 2.f);
            }
            case Fam::formant:
            {
                static const float vw[3][5][3] {
                    { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } },
                    { { 400, 1700, 2600 }, { 660, 1720, 2410 }, { 490, 1350, 1690 }, { 640, 1190, 2390 }, { 440, 1020, 2240 } },
                    { { 850, 1610, 2850 }, { 360, 2020, 2960 }, { 235, 2100, 2900 }, { 360, 640, 2400 }, { 250, 595, 2400 } } };
                const float pos = juce::jlimit(0.f, 3.999f, std::log2(freq / 20.f) * 0.4f);
                const int v0 = (int) pos;
                const float fr = pos - (float) v0, shift = 0.6f + fat * 0.8f;
                float y = 0;
                for (int j = 0; j < 3; ++j)
                {
                    const float f = vw[d.a][v0][j] + (vw[d.a][v0 + 1][j] - vw[d.a][v0][j]) * fr;
                    c.svf[j].tick(x, gFor(f * shift), 0.25f - res * 0.2f);
                    y += c.svf[j].bp * (j == 0 ? 2.5f : j == 1 ? 1.8f : 1.f);
                }
                return y;
            }
            case Fam::reject:
            {
                const float y = shape(c, 0, 6, x, gFor(freq * (1.f - fat * 0.4f)), 2.f - res * 1.5f);
                return shape(c, 1, 6, y, gFor(freq * (1.f + fat)), 2.f - res * 1.5f);
            }
            case Fam::distComb:
            {
                float dl = readDelay(c, fs / freq);
                if (d.a == 2) dl = std::sin(dl * (1.5f + fat * 3.f));
                const float y = std::tanh((x + dl * res * 0.97f) * (d.a == 1 ? 1.5f + fat * 4.f : 1.f));
                push(c, y);
                return shape(c, 0, d.b == 0 ? 1 : 4, y, gFor(freq * 4.f), 1.f);
            }
            case Fam::scream:
            {
                const float in = std::tanh((x + c.fb * res * 3.5f) * (1.f + fat * 5.f));
                c.svf[0].tick(in, g, 0.5f);
                c.fb = std::tanh(c.svf[0].bp * 2.f);
                return d.a == 0 ? c.svf[0].lp : c.svf[0].bp;
            }
        }
        return x;
    }
};
}