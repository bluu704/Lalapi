// Mintleaf Audio - sample-based grand piano voice (FluidR3 GM Yamaha Grand samples, MIT license)
#pragma once
#include "../common/dsp/DspCore.h"
#include <cstring>
#include <string>

namespace mint::piano
{
struct SampleZone
{
    int lo = 0, hi = 127, root = 60, corr = 0;
    float sr = 32000.0f, decay = 30.0f, sus = 100.0f, fc = 12000.0f;
    uint32_t n = 0, ls = 0, le = 0, offL = 0, offR = 0;
};

struct SampleInstrument
{
    std::string name;
    float gain = 1.0f;
    std::vector<SampleZone> zones;
};

struct SampleBank
{
    std::vector<SampleInstrument> instruments;
    const int16_t* pcm = nullptr;
    size_t pcmCount = 0;

    bool parse (const void* data, size_t size)
    {
        auto* p = static_cast<const uint8_t*> (data);
        if (size < 12 || std::memcmp (p, "MPSB", 4) != 0) return false;
        uint32_t ver, count;
        std::memcpy (&ver, p + 4, 4); std::memcpy (&count, p + 8, 4);
        if (ver != 2) return false;
        size_t off = 12;
        instruments.clear();
        for (uint32_t k = 0; k < count; ++k)
        {
            if (off + 40 > size) return false;
            SampleInstrument ins;
            ins.name = std::string (reinterpret_cast<const char*> (p + off), strnlen (reinterpret_cast<const char*> (p + off), 32));
            uint32_t nz; std::memcpy (&nz, p + off + 32, 4); std::memcpy (&ins.gain, p + off + 36, 4);
            off += 40;
            for (uint32_t i = 0; i < nz; ++i)
            {
                if (off + 40 > size) return false;
                SampleZone z;
                z.lo = p[off]; z.hi = p[off + 1]; z.root = (int8_t) p[off + 2]; z.corr = (int8_t) p[off + 3];
                std::memcpy (&z.sr, p + off + 4, 4); std::memcpy (&z.decay, p + off + 8, 4); std::memcpy (&z.sus, p + off + 12, 4); std::memcpy (&z.fc, p + off + 16, 4);
                std::memcpy (&z.n, p + off + 20, 4); std::memcpy (&z.ls, p + off + 24, 4); std::memcpy (&z.le, p + off + 28, 4);
                std::memcpy (&z.offL, p + off + 32, 4); std::memcpy (&z.offR, p + off + 36, 4);
                ins.zones.push_back (z);
                off += 40;
            }
            instruments.push_back (std::move (ins));
        }
        pcm = reinterpret_cast<const int16_t*> (p + off);
        pcmCount = (size - off) / 2;
        for (auto& ins : instruments)
            for (auto& z : ins.zones)
                if ((size_t) std::max (z.offL, z.offR) + z.n > pcmCount || z.le > z.n || (z.le > 0 && z.ls >= z.le)) return false;
        return ! instruments.empty();
    }

    const SampleZone* find (int inst, int note) const
    {
        if (instruments.empty()) return nullptr;
        const auto& zs = instruments[(size_t) std::max (0, std::min ((int) instruments.size() - 1, inst))].zones;
        for (auto& z : zs) if (note >= z.lo && note <= z.hi) return &z;
        if (zs.empty()) return nullptr;
        return note < zs.front().lo ? &zs.front() : &zs.back();
    }
    float gainOf (int inst) const { return instruments.empty() ? 1.0f : instruments[(size_t) std::max (0, std::min ((int) instruments.size() - 1, inst))].gain; }
};

class SampledVoice
{
public:
    void prepare (float sampleRate) { sr = sampleRate; active = false; }
    bool isActive() const { return active; }
    int note = -1;
    bool keyDown = false, sustained = false, damped = false;
    uint64_t age = 0;
    float energy() const { return amp * fade; }

    // detuneCents: extra layer detune (honky-tonk), brightness: multiplies the velocity filter cutoff
    void start (const SampleBank& bank, int inst, int n, float vel, float velCurve, float dynamicsDb, float tone, float hardness,
                float decayScale, float releaseScale, float width, float a4, float transpose, float detuneCents,
                float brightness, float levelDb, bool softPedal)
    {
        z = bank.find (inst, n);
        if (z == nullptr || bank.pcm == nullptr) { active = false; return; }
        L = bank.pcm + z->offL; R = bank.pcm + z->offR;
        note = n; active = true; keyDown = true; sustained = false; damped = false;
        const float velC = std::pow (clampf (vel, 0.001f, 1.0f), velCurve);
        const float cents = ((float) n + transpose - (float) z->root) * 100.0f - (float) z->corr + detuneCents
                            + 1200.0f * std::log2 (a4 / 440.0f);
        step = std::pow (2.0, (double) cents / 1200.0) * (double) z->sr / (double) sr;
        pos = 0.0;
        // loudness: velocity dynamics; softer notes are also darker (single sample layer)
        amp = bank.gainOf (inst) * dbToGain (levelDb - dynamicsDb * (1.0f - velC)) * (softPedal ? 0.7f : 1.0f);
        envDb = 0.0f;
        // SF2 style: falls 100 dB per 'decay' seconds until the sustain level; un-decayed instruments get a gentle natural decay
        susDb = z->sus > 0.5f ? z->sus : 60.0f;
        dbPerSample = (z->sus > 0.5f ? 100.0f / std::max (0.5f, 1.6f * z->decay) : 4.0f) / (clampf (decayScale, 0.2f, 4.0f) * sr);
        float fc = 700.0f * std::pow (2.0f, 4.9f * velC) * std::pow (2.0f, tone * 1.4f + hardness * 0.8f) * brightness;
        if (softPedal) fc *= 0.6f;
        fc = clampf (fc, 250.0f, std::min (19000.0f, 0.45f * sr));
        for (int c = 0; c < 2; ++c) { lp[c][0].set (Biquad::LowPass, fc, 0.6f, 0, sr); lp[c][1].set (Biquad::LowPass, std::min (fc * 1.6f, 0.45f * sr), 0.6f, 0, sr); lp[c][0].reset(); lp[c][1].reset(); }
        filterOn = fc < 0.44f * sr;
        relSeconds = (0.18f + 0.35f * velC) * clampf (releaseScale, 0.2f, 5.0f);
        relCoef = 1.0f; relLevel = 1.0f;
        noDamper = n >= 89;
        const float sep = clampf (0.15f + 0.6f * width, 0.0f, 0.95f);   // stereo spread of the L/R sample pair
        gLL = std::cos ((1.0f - sep) * kPi * 0.25f); gLR = std::sin ((1.0f - sep) * kPi * 0.25f);
        fade = 1.0f; fadeCoef = 1.0f;
        startRamp = 0.0f;
    }

    void releaseKey()
    {
        keyDown = false;
        if (damped || noDamper) return;
        damped = true;
        relCoef = std::exp (-6.9078f / (relSeconds * sr));
    }

    void fastFade() { fadeCoef = std::exp (-1.0f / (0.03f * sr)); keyDown = false; }

    void render (float* outL, float* outR, int n)
    {
        if (! active) return;
        const float loopLen = (float) (z->le - z->ls);
        const double le = (double) z->le, len = (double) z->n;
        for (int i = 0; i < n; ++i)
        {
            if (z->le > z->ls && pos >= le) pos -= loopLen;
            if (pos >= len - 3) { active = false; break; }
            const int ip = (int) pos;
            const float fr = (float) (pos - (double) ip);
            const float l = cubic (L, ip, fr), r = cubic (R, ip, fr);
            pos += step;

            if (envDb < susDb) envDb += dbPerSample;
            float g = amp * dbToGainFast (-envDb) * fade;
            if (damped) { relLevel *= relCoef; g *= relLevel; }
            if (fadeCoef < 1.0f) fade *= fadeCoef;
            if (startRamp < 1.0f) { startRamp = std::min (1.0f, startRamp + 1.0f / (0.0006f * sr)); g *= startRamp; }

            float a = l, b = r;
            if (filterOn) { a = lp[0][1].process (lp[0][0].process (a)); b = lp[1][1].process (lp[1][0].process (b)); }
            outL[i] += (a * gLL + b * gLR) * g;
            outR[i] += (a * gLR + b * gLL) * g;
            if (g < 1.0e-5f && (damped || envDb > 95.0f || fade < 1.0e-3f)) { active = false; note = -1; break; }
            if (z->le <= z->ls && pos >= len - 4) { active = false; note = -1; break; }
        }
        ++age;
    }

private:
    static float s16 (const int16_t* p, int i) { return (float) p[i] * (1.0f / 32768.0f); }
    float cubic (const int16_t* p, int i, float t) const
    {
        const float y0 = s16 (p, std::max (0, i - 1)), y1 = s16 (p, i), y2 = s16 (p, i + 1), y3 = s16 (p, i + 2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }
    static float dbToGainFast (float db) { return std::exp (db * 0.11512925f); }

    float sr = 48000;
    bool active = false, filterOn = false, noDamper = false;
    const SampleZone* z = nullptr;
    const int16_t* L = nullptr; const int16_t* R = nullptr;
    double pos = 0, step = 1;
    float amp = 1, envDb = 0, susDb = 100.0f, dbPerSample = 0, relSeconds = 0.4f, relCoef = 1.0f, relLevel = 1.0f;
    float fade = 1, fadeCoef = 1, startRamp = 1;
    float gLL = 0.9f, gLR = 0.4f;
    Biquad lp[2][2];
};
} // namespace mint::piano
