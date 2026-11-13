// Mintleaf Audio - effect processors (header only, no JUCE dependency)
#pragma once
#include "DspCore.h"

namespace mint
{
//==============================================================================
// 8-line feedback delay network reverb with input diffusion and modulation
class FdnReverb
{
public:
    static constexpr int N = 8;

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        const int maxLine = (int) (0.200f * 2.2f * sr) + 16;
        for (auto& l : lines) l.setMaxSamples (maxLine);
        const float apMs[4] = { 4.71f, 3.59f, 12.73f, 9.31f };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i)
            {
                diff[c][i].prepare ((int) (0.03f * sr));
                diff[c][i].len = std::max (1, (int) (apMs[i] * (c == 0 ? 1.0f : 1.087f) * 0.001f * sr));
            }
        pre[0].setMaxSamples ((int) (0.25f * sr)); pre[1].setMaxSamples ((int) (0.25f * sr));
        for (int i = 0; i < N; ++i) { lfo[i].phase = (float) i / N; lfo[i].setRate (0.13f + 0.07f * (float) i, sr); }
        for (auto& h : hp) h.set (Biquad::HighPass, 80.0f, 0.707f, 0, sr);
        for (auto& s : lenSmooth) s.setTime (120.0f, sr);
        reset();
        setParams (0.5f, 2.0f, 6000.0f, 10.0f, 1.0f, 80.0f, 0.75f, 0.5f, 1.0f);
        for (int i = 0; i < N; ++i) lenSmooth[i].reset (lenSmooth[i].target);
    }

    void reset()
    {
        for (auto& l : lines) l.clear();
        for (auto& c : diff) for (auto& a : c) a.d.clear();
        pre[0].clear(); pre[1].clear();
        for (auto& d : damp) d.reset();
        for (auto& h : hp) h.reset();
    }

    // size01: 0..1, decay seconds, damping Hz, predelay ms, width 0..1, lowcut Hz,
    // diffusion 0..1, modulation 0..1, sizeScale multiplies base lengths (reverb type)
    void setParams (float size01, float decaySec, float dampHz, float predelayMs, float width01,
                    float lowCutHz, float diffusion, float modulation, float sizeScale)
    {
        static const float baseMs[N] = { 31.13f, 37.27f, 41.91f, 46.73f, 53.31f, 59.17f, 67.33f, 71.97f };
        const float scale = (0.30f + 1.25f * clampf (size01, 0, 1)) * sizeScale;
        for (int i = 0; i < N; ++i)
        {
            const float len = clampf (baseMs[i] * scale * 0.001f * sr, 16.0f, 0.2f * 2.2f * sr);
            lenSmooth[i].target = len;
            const float rt = std::max (0.1f, decaySec);
            gains[i] = std::pow (10.0f, -3.0f * len / (rt * sr));
            damp[i].setFreq (dampHz, sr);
        }
        predelay = clampf (predelayMs * 0.001f * sr, 1.0f, 0.24f * sr);
        width = clampf (width01, 0, 1);
        const float g = 0.35f + 0.4f * clampf (diffusion, 0, 1);
        for (auto& c : diff) for (auto& a : c) a.g = g;
        modDepth = modulation * 0.0012f * sr;
        if (std::abs (lowCutHz - lastLowCut) > 0.5f)
        {
            for (auto& h : hp) h.set (Biquad::HighPass, lowCutHz, 0.707f, 0, sr);
            lastLowCut = lowCutHz;
        }
    }

    // writes wet signal only
    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        for (int s = 0; s < n; ++s)
        {
            pre[0].push (inL[s]); pre[1].push (inR[s]);
            float l = pre[0].read (predelay), r = pre[1].read (predelay);
            for (int i = 0; i < 4; ++i) { l = diff[0][i].process (l); r = diff[1][i].process (r); }

            float x[N];
            for (int i = 0; i < N; ++i)
            {
                const float len = lenSmooth[i].next();
                const float mod = (i < 4) ? lfo[i].sine() * modDepth : 0.0f;
                x[i] = lines[i].read (len + mod);
            }
            float outLs = 0, outRs = 0;
            for (int i = 0; i < N; ++i)
            {
                outLs += x[i] * ((i & 1) ? -1.0f : 1.0f) * ((i & 2) ? 0.8f : 1.0f);
                outRs += x[i] * ((i & 2) ? -1.0f : 1.0f) * ((i & 4) ? 0.8f : 1.0f);
            }
            hadamard (x);
            for (int i = 0; i < N; ++i)
            {
                float v = damp[i].process (x[i] * gains[i]);
                v += (i & 1) ? r * 0.5f : l * 0.5f;
                lines[i].push (flushDenormal (v));
            }
            outLs *= 0.35f; outRs *= 0.35f;
            const float mid = 0.5f * (outLs + outRs), side = 0.5f * (outLs - outRs) * width;
            outL[s] = hp[0].process (mid + side);
            outR[s] = hp[1].process (mid - side);
        }
    }

private:
    static void hadamard (float* x)
    {
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = x[j], b = x[j + h];
                    x[j] = a + b; x[j + h] = a - b;
                }
        const float norm = 0.35355339f; // 1/sqrt(8)
        for (int i = 0; i < N; ++i) x[i] *= norm;
    }

    float sr = 48000.0f, predelay = 100.0f, width = 1.0f, modDepth = 0.0f, lastLowCut = -1.0f;
    DelayLine lines[N];
    Smooth lenSmooth[N];
    float gains[N] {};
    OnePoleLP damp[N];
    Allpass diff[2][4];
    DelayLine pre[2];
    Lfo lfo[N];
    Biquad hp[2];
};

//==============================================================================
class StereoDelay
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        dl[0].setMaxSamples ((int) (2.6f * sr)); dl[1].setMaxSamples ((int) (2.6f * sr));
        tL.setTime (180.0f, sr); tR.setTime (180.0f, sr);
        tL.reset (0.25f * sr); tR.reset (0.25f * sr);
        reset();
    }
    void reset() { dl[0].clear(); dl[1].clear(); lp[0].reset(); lp[1].reset(); hp[0].reset(); hp[1].reset(); }

    void setParams (float timeLms, float timeRms, float fb, float toneHz, bool pingPong)
    {
        tL.target = clampf (timeLms * 0.001f * sr, 4.0f, 2.5f * sr);
        tR.target = clampf (timeRms * 0.001f * sr, 4.0f, 2.5f * sr);
        feedback = clampf (fb, 0.0f, 0.95f);
        lp[0].setFreq (toneHz, sr); lp[1].setFreq (toneHz, sr);
        hp[0].setFreq (120.0f, sr); hp[1].setFreq (120.0f, sr);
        pp = pingPong;
    }

    void process (float* L, float* R, int n, float mix)
    {
        for (int s = 0; s < n; ++s)
        {
            const float dL = tL.next(), dR = tR.next();
            float yl = dl[0].read (dL), yr = dl[1].read (dR);
            yl = lp[0].process (yl); yr = lp[1].process (yr);
            yl = yl - hp[0].process (yl); yr = yr - hp[1].process (yr); // gentle low cut
            const float inL = L[s], inR = R[s];
            if (pp)
            {
                dl[0].push (fastTanh ((inL + inR) * 0.5f + yr * feedback));
                dl[1].push (fastTanh (yl * feedback));
            }
            else
            {
                dl[0].push (fastTanh (inL + yl * feedback));
                dl[1].push (fastTanh (inR + yr * feedback));
            }
            L[s] = inL + yl * mix;
            R[s] = inR + yr * mix;
        }
    }

private:
    float sr = 48000, feedback = 0.3f; bool pp = false;
    DelayLine dl[2]; Smooth tL, tR; OnePoleLP lp[2], hp[2];
};

//==============================================================================
class Chorus
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (auto& d : dl) d.setMaxSamples ((int) (0.06f * sr));
        reset();
    }
    void reset() { for (auto& d : dl) d.clear(); }
    void setParams (float rateHz, float depth01, float baseMs = 11.0f)
    {
        lfo.setRate (rateHz, sr);
        depth = clampf (depth01, 0, 1) * 0.0045f * sr;
        base = baseMs * 0.001f * sr;
    }
    void process (float* L, float* R, int n, float mix)
    {
        for (int s = 0; s < n; ++s)
        {
            const float m0 = lfo.sineAt (0.0f), m1 = lfo.sineAt (0.33f), m2 = lfo.sineAt (0.66f);
            lfo.advance (1);
            const float inL = L[s], inR = R[s];
            dl[0].push (inL); dl[1].push (inR);
            const float wl = 0.6f * dl[0].read (base + depth * (0.5f + 0.5f * m0)) + 0.4f * dl[1].read (base * 1.31f + depth * (0.5f + 0.5f * m2));
            const float wr = 0.6f * dl[1].read (base + depth * (0.5f + 0.5f * m1)) + 0.4f * dl[0].read (base * 1.17f + depth * (0.5f - 0.5f * m2));
            L[s] = inL * (1.0f - 0.5f * mix) + wl * mix;
            R[s] = inR * (1.0f - 0.5f * mix) + wr * mix;
        }
    }

private:
    float sr = 48000, depth = 100, base = 500;
    DelayLine dl[2]; Lfo lfo;
};

//==============================================================================
class Phaser
{
public:
    void prepare (float sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& c : z) for (auto& v : c) v = 0; fbState[0] = fbState[1] = 0; }
    void setParams (float rateHz, float depth01, float fb) { lfo.setRate (rateHz, sr); depth = clampf (depth01, 0, 1); feedback = clampf (fb, -0.9f, 0.9f); }
    void process (float* L, float* R, int n, float mix)
    {
        float* ch[2] = { L, R };
        for (int s = 0; s < n; ++s)
        {
            const float m[2] = { lfo.sineAt (0.0f), lfo.sineAt (0.25f) };
            lfo.advance (1);
            for (int c = 0; c < 2; ++c)
            {
                const float f = 250.0f * std::pow (2.0f, (0.5f + 0.5f * m[c]) * depth * 4.0f);
                const float t = std::tan (kPi * clampf (f, 20.0f, sr * 0.45f) / sr);
                const float a = (t - 1.0f) / (t + 1.0f);
                float x = ch[c][s] + fbState[c] * feedback;
                for (int k = 0; k < 6; ++k)
                {
                    const float y = a * x + z[c][k];
                    z[c][k] = flushDenormal (x - a * y);
                    x = y;
                }
                fbState[c] = x;
                ch[c][s] = ch[c][s] * (1.0f - 0.5f * mix) + x * 0.5f * mix * 1.4f;
            }
        }
    }

private:
    float sr = 48000, depth = 0.7f, feedback = 0.3f;
    float z[2][6] {}, fbState[2] {};
    Lfo lfo;
};

//==============================================================================
class Tremolo
{
public:
    void prepare (float sampleRate) { sr = sampleRate; }
    void setParams (float rateHz, float depth01, bool autopan) { lfo.setRate (rateHz, sr); depth = clampf (depth01, 0, 1); pan = autopan; }
    void process (float* L, float* R, int n)
    {
        for (int s = 0; s < n; ++s)
        {
            const float m = lfo.sine();
            if (pan)
            {
                const float p = m * depth;
                L[s] *= std::sqrt (clampf (0.5f - 0.5f * p, 0, 1)) * 1.4142f;
                R[s] *= std::sqrt (clampf (0.5f + 0.5f * p, 0, 1)) * 1.4142f;
            }
            else
            {
                const float g = 1.0f - depth * (0.5f + 0.5f * m);
                L[s] *= g; R[s] *= g;
            }
        }
    }

private:
    float sr = 48000, depth = 0.5f; bool pan = false; Lfo lfo;
};

//==============================================================================
class Compressor
{
public:
    void prepare (float sampleRate) { sr = sampleRate; env = 0; }
    void setParams (float threshDb, float ratio, float attackMs, float releaseMs, float makeupDb, float kneeDb = 6.0f)
    {
        thr = threshDb; rat = std::max (1.0f, ratio); knee = kneeDb;
        att = std::exp (-1.0f / (std::max (0.1f, attackMs) * 0.001f * sr));
        rel = std::exp (-1.0f / (std::max (1.0f, releaseMs) * 0.001f * sr));
        makeup = dbToGain (makeupDb);
    }
    void process (float* L, float* R, int n)
    {
        float maxGr = 0;
        for (int s = 0; s < n; ++s)
        {
            const float lvl = gainToDb (std::max (std::abs (L[s]), std::abs (R[s])));
            const float over = lvl - thr;
            float gr = 0;
            if (2 * over < -knee) gr = 0;
            else if (2 * std::abs (over) <= knee) gr = (1.0f / rat - 1.0f) * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
            else gr = (1.0f / rat - 1.0f) * over;
            const float target = -gr; // positive dB reduction
            env = target > env ? target + (env - target) * att : target + (env - target) * rel;
            const float g = dbToGain (-env) * makeup;
            L[s] *= g; R[s] *= g;
            maxGr = std::max (maxGr, env);
        }
        gainReductionDb = maxGr;
    }
    float gainReductionDb = 0;

private:
    float sr = 48000, thr = -18, rat = 3, knee = 6, att = 0.9f, rel = 0.999f, makeup = 1, env = 0;
};

//==============================================================================
class Eq3
{
public:
    void prepare (float sampleRate) { sr = sampleRate; for (auto& c : f) for (auto& b : c) b.reset(); }
    void setParams (float lowDb, float midDb, float midHz, float highDb, float lowCutHz = 20.0f)
    {
        for (int c = 0; c < 2; ++c)
        {
            f[c][0].set (Biquad::LowShelf, 140.0f, 0.7f, lowDb, sr);
            f[c][1].set (Biquad::Peak, midHz, 0.8f, midDb, sr);
            f[c][2].set (Biquad::HighShelf, 7000.0f, 0.7f, highDb, sr);
            f[c][3].set (Biquad::HighPass, std::max (10.0f, lowCutHz), 0.707f, 0, sr);
        }
        useLowCut = lowCutHz > 21.0f;
    }
    void process (float* L, float* R, int n)
    {
        float* ch[2] = { L, R };
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < n; ++s)
            {
                float x = ch[c][s];
                x = f[c][0].process (x); x = f[c][1].process (x); x = f[c][2].process (x);
                if (useLowCut) x = f[c][3].process (x);
                ch[c][s] = x;
            }
    }

private:
    float sr = 48000; bool useLowCut = false;
    Biquad f[2][4];
};

//==============================================================================
class Saturator
{
public:
    void prepare (float sampleRate) { sr = sampleRate; lp[0].reset(); lp[1].reset(); dc[0].setFreq (10.0f, sr); dc[1].setFreq (10.0f, sr); }
    void setParams (float driveDb, float toneHz) { drive = dbToGain (driveDb); lp[0].setFreq (toneHz, sr); lp[1].setFreq (toneHz, sr); }
    void process (float* L, float* R, int n, float mix)
    {
        const float comp = 1.0f / std::pow (drive, 0.75f);
        float* ch[2] = { L, R };
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < n; ++s)
            {
                const float x = ch[c][s];
                const float v = drive * x;
                float y = fastTanh (v + 0.15f * v * v / (1.0f + v * v)); // mild even harmonics
                y = dc[c].process (lp[c].process (y)) * comp;
                ch[c][s] = x + (y - x) * mix;
            }
    }

private:
    float sr = 48000, drive = 1; OnePoleLP lp[2]; DCBlock dc[2];
};

inline void stereoWidth (float* L, float* R, int n, float width)
{
    for (int s = 0; s < n; ++s)
    {
        const float m = 0.5f * (L[s] + R[s]), sd = 0.5f * (L[s] - R[s]) * width;
        L[s] = m + sd; R[s] = m - sd;
    }
}
} // namespace mint
