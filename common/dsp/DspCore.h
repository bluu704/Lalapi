// Mintleaf Audio - core DSP helpers (header only, no JUCE dependency)
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace mint
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float midiToHz (float note, float a4 = 440.0f) { return a4 * std::pow (2.0f, (note - 69.0f) / 12.0f); }
inline float hzToMidi (float hz, float a4 = 440.0f) { return 69.0f + 12.0f * std::log2 (std::max (hz, 1.0f) / a4); }
inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }

inline float fastTanh (float x)
{
    x = clampf (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float flushDenormal (float x) { return std::abs (x) < 1.0e-15f ? 0.0f : x; }

//==============================================================================
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    void seed (uint32_t v) { s = v ? v : 0x9E3779B9u; }
    inline uint32_t nextU()
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return s;
    }
    inline float uni() { return (float) (nextU() >> 8) * (1.0f / 16777216.0f); }      // 0..1
    inline float bi()  { return uni() * 2.0f - 1.0f; }                                // -1..1
};

//==============================================================================
// Exponential parameter smoother
struct Smooth
{
    float cur = 0.0f, target = 0.0f, coef = 0.0f;
    void setTime (float ms, float sr) { coef = ms <= 0.0f ? 0.0f : std::exp (-1.0f / (ms * 0.001f * sr)); }
    void reset (float v) { cur = target = v; }
    inline float next() { cur = target + (cur - target) * coef; return cur; }
};

//==============================================================================
struct OnePoleLP
{
    float a = 0.0f, y = 0.0f;
    void setFreq (float hz, float sr) { a = std::exp (-kTwoPi * clampf (hz, 1.0f, sr * 0.49f) / sr); }
    inline float process (float x) { y = x + a * (y - x); return y; }
    void reset() { y = 0.0f; }
};

struct DCBlock
{
    float x1 = 0, y1 = 0, r = 0.995f;
    void setFreq (float hz, float sr) { r = std::exp (-kTwoPi * hz / sr); }
    inline float process (float x) { float y = x - x1 + r * y1; x1 = x; y1 = flushDenormal (y); return y; }
    void reset() { x1 = y1 = 0; }
};

//==============================================================================
// RBJ biquad, transposed direct form II
struct Biquad
{
    enum Type { LowPass, HighPass, BandPass, Peak, LowShelf, HighShelf, Notch, AllPass };
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void set (Type t, float f, float q, float gainDb, float sr)
    {
        f = clampf (f, 5.0f, sr * 0.49f);
        q = std::max (q, 0.05f);
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * f / sr;
        const float cw = std::cos (w), sw = std::sin (w);
        const float alpha = sw / (2.0f * q);
        float nb0 = 1, nb1 = 0, nb2 = 0, na0 = 1, na1 = 0, na2 = 0;
        switch (t)
        {
            case LowPass:  nb0 = (1 - cw) * 0.5f; nb1 = 1 - cw; nb2 = nb0; na0 = 1 + alpha; na1 = -2 * cw; na2 = 1 - alpha; break;
            case HighPass: nb0 = (1 + cw) * 0.5f; nb1 = -(1 + cw); nb2 = nb0; na0 = 1 + alpha; na1 = -2 * cw; na2 = 1 - alpha; break;
            case BandPass: nb0 = alpha; nb1 = 0; nb2 = -alpha; na0 = 1 + alpha; na1 = -2 * cw; na2 = 1 - alpha; break;
            case Notch:    nb0 = 1; nb1 = -2 * cw; nb2 = 1; na0 = 1 + alpha; na1 = -2 * cw; na2 = 1 - alpha; break;
            case AllPass:  nb0 = 1 - alpha; nb1 = -2 * cw; nb2 = 1 + alpha; na0 = 1 + alpha; na1 = -2 * cw; na2 = 1 - alpha; break;
            case Peak:     nb0 = 1 + alpha * A; nb1 = -2 * cw; nb2 = 1 - alpha * A; na0 = 1 + alpha / A; na1 = -2 * cw; na2 = 1 - alpha / A; break;
            case LowShelf:
            {
                const float sq = 2.0f * std::sqrt (A) * alpha;
                nb0 = A * ((A + 1) - (A - 1) * cw + sq);
                nb1 = 2 * A * ((A - 1) - (A + 1) * cw);
                nb2 = A * ((A + 1) - (A - 1) * cw - sq);
                na0 = (A + 1) + (A - 1) * cw + sq;
                na1 = -2 * ((A - 1) + (A + 1) * cw);
                na2 = (A + 1) + (A - 1) * cw - sq;
                break;
            }
            case HighShelf:
            {
                const float sq = 2.0f * std::sqrt (A) * alpha;
                nb0 = A * ((A + 1) + (A - 1) * cw + sq);
                nb1 = -2 * A * ((A - 1) + (A + 1) * cw);
                nb2 = A * ((A + 1) + (A - 1) * cw - sq);
                na0 = (A + 1) - (A - 1) * cw + sq;
                na1 = 2 * ((A - 1) - (A + 1) * cw);
                na2 = (A + 1) - (A - 1) * cw - sq;
                break;
            }
        }
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }

    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        z1 = flushDenormal (z1); z2 = flushDenormal (z2);
        return y;
    }
    void reset() { z1 = z2 = 0; }
};

//==============================================================================
// Klatt-style 2-pole resonator with unity gain at DC (used for formants)
struct Resonator
{
    float a = 1, b = 0, c = 0, y1 = 0, y2 = 0;
    void set (float f, float bw, float sr)
    {
        f = clampf (f, 20.0f, sr * 0.45f);
        const float r = std::exp (-kPi * bw / sr);
        c = -r * r;
        b = 2.0f * r * std::cos (kTwoPi * f / sr);
        a = 1.0f - b - c;
    }
    inline float process (float x)
    {
        const float y = a * x + b * y1 + c * y2;
        y2 = y1; y1 = flushDenormal (y);
        return y;
    }
    void reset() { y1 = y2 = 0; }
};

// Anti-resonator (zero pair), unity DC gain
struct AntiResonator
{
    float a = 1, b = 0, c = 0, x1 = 0, x2 = 0;
    void set (float f, float bw, float sr)
    {
        f = clampf (f, 20.0f, sr * 0.45f);
        const float r = std::exp (-kPi * bw / sr);
        const float C = -r * r, B = 2.0f * r * std::cos (kTwoPi * f / sr), A = 1.0f - B - C;
        a = 1.0f / A; b = -B / A; c = -C / A;
    }
    inline float process (float x)
    {
        const float y = a * x + b * x1 + c * x2;
        x2 = x1; x1 = x;
        return y;
    }
    void reset() { x1 = x2 = 0; }
};

//==============================================================================
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;

    void setMaxSamples (int n)
    {
        int size = 1;
        while (size < n + 4) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1; w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // delay in samples (>= 1), linear interpolation
    inline float read (float d) const
    {
        const float pos = (float) w - d;
        int i = (int) std::floor (pos);
        const float fr = pos - (float) i;
        const float a = buf[(size_t) (i & mask)], b = buf[(size_t) ((i + 1) & mask)];
        return a + (b - a) * fr;
    }
    inline float readInt (int d) const { return buf[(size_t) ((w - d) & mask)]; }
};

struct Allpass
{
    DelayLine d; int len = 1; float g = 0.5f;
    void prepare (int maxLen) { d.setMaxSamples (maxLen); }
    inline float process (float x)
    {
        const float delayed = d.readInt (len);
        const float v = x + g * delayed;
        d.push (v);
        return delayed - g * v;
    }
};

//==============================================================================
struct Lfo
{
    float phase = 0, inc = 0;
    void setRate (float hz, float sr) { inc = hz / sr; }
    inline float sine() { const float v = std::sin (kTwoPi * phase); phase += inc; if (phase >= 1.0f) phase -= 1.0f; return v; }
    inline float sineAt (float offset) const { float p = phase + offset; p -= std::floor (p); return std::sin (kTwoPi * p); }
    inline void advance (int n) { phase += inc * (float) n; phase -= std::floor (phase); }
};

//==============================================================================
struct Adsr
{
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    bool shaped = true;
    float value = 0, attackInc = 0.01f, decayCoef = 0.999f, sustain = 1.0f, releaseCoef = 0.999f;

    void set (float aMs, float dMs, float s, float rMs, float sr)
    {
        attackInc = 1.0f / std::max (1.0f, aMs * 0.001f * sr);
        decayCoef = std::exp (-4.6f / std::max (1.0f, dMs * 0.001f * sr));
        releaseCoef = std::exp (-4.6f / std::max (1.0f, rMs * 0.001f * sr));
        sustain = s;
    }
    void noteOn() { shaped = value < 0.001f; stage = Attack; }
    void noteOff() { if (stage != Idle) stage = Release; }
    void kill() { stage = Idle; value = 0; }
    bool active() const { return stage != Idle; }
    inline float next()
    {
        switch (stage)
        {
            case Attack:  value += attackInc; if (value >= 1.0f) { value = 1.0f; stage = Decay; } break;
            case Decay:   value = sustain + (value - sustain) * decayCoef; if (std::abs (value - sustain) < 1.0e-4f) { value = sustain; stage = Sustain; } break;
            case Sustain: value = sustain + (value - sustain) * 0.9985f; break;   // a moved Sustain knob glides (no step)
            case Release: value *= releaseCoef; if (value < 1.0e-4f) { value = 0; stage = Idle; } break;
            case Idle:    value = 0; break;
        }
        return (stage == Attack && shaped) ? value * value * (3.0f - 2.0f * value) : value;
    }
};
} // namespace mint
