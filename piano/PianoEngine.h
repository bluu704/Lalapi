// Mintleaf Audio - modal piano engine (no JUCE dependency)
//
// Each key is a bank of exponentially decaying complex oscillators ("modes"):
//  * stiff-string partials f_n = n f0 sqrt(1 + B n^2) (inharmonicity grows with pitch)
//  * two detuned modes per low partial (unison strings / polarisations) -> beating + two-stage decay
//  * hammer spectrum from strike position (comb), felt hardness and velocity
//  * frequency dependent losses, dampers on key release, sustain pedal
//  * hammer knock / key thump noise, electric tine and celesta models
#pragma once
#include "../common/dsp/DspCore.h"
#include <atomic>
#include "SampledPiano.h"

namespace mint::piano
{
struct PianoModel
{
    const char* name;
    const char* description;
    int type;              // 0 strings, 1 electric tine, 2 metal bars
    float Bmid;            // inharmonicity at middle C
    float hammerPos;       // strike position (fraction of string length)
    float hardness;        // felt hardness
    float t60Low, t60High; // fundamental decay at A0 / C8 (s)
    float detuneCents;     // unison detune
    float bright;          // overall brightness
    float hfLoss;          // frequency dependent loss factor
    float noise;           // hammer knock level
    float thump;           // key thump level
    float damp;            // damper time (s)
    float stretch;         // octave stretch amount
    float level;           // output trim
    float bodyMix;         // default body amount
    float promptRatio;     // amplitude share of the fast-decaying mode
    int sampleSet = 0;     // sampled models: instrument index in the sample bank
};

inline const PianoModel* models()
{
    static const PianoModel m[] = {
        { "Concert Grand", "9-foot concert grand. Deep bass, long singing sustain.", 0, 0.00030f, 0.122f, 1.00f, 30.0f, 1.60f, 0.9f, 1.00f, 1.0f, 0.35f, 0.30f, 0.22f, 1.0f, 1.0f, 0.55f, 0.72f },
        { "Studio Grand", "Bright, punchy grand for pop and rock mixes.", 0, 0.00034f, 0.112f, 1.45f, 17.0f, 1.30f, 0.7f, 1.30f, 1.3f, 0.32f, 0.15f, 0.18f, 1.0f, 0.95f, 0.45f, 0.75f },
        { "Vintage Upright", "Old upright: short strings, woody box, more character.", 0, 0.00090f, 0.130f, 1.10f, 12.0f, 1.10f, 2.0f, 0.95f, 1.6f, 0.50f, 0.45f, 0.16f, 1.2f, 1.05f, 0.70f, 0.70f },
        { "Felt Piano", "Felt strip over the strings: soft, intimate, mechanical noise.", 0, 0.00060f, 0.130f, 0.38f, 9.0f, 0.80f, 1.2f, 0.60f, 2.4f, 1.00f, 0.60f, 0.30f, 1.0f, 1.35f, 0.65f, 0.65f },
        { "Honky-Tonk", "Bar-room upright with detuned unisons.", 0, 0.00090f, 0.120f, 1.20f, 10.0f, 1.10f, 13.0f, 1.10f, 1.5f, 0.50f, 0.40f, 0.15f, 1.0f, 0.95f, 0.65f, 0.52f },
        { "Dark Ballad Grand", "Mellow grand with soft hammers for ballads and film.", 0, 0.00028f, 0.125f, 0.65f, 24.0f, 1.80f, 0.8f, 0.75f, 1.0f, 0.30f, 0.25f, 0.25f, 1.0f, 1.10f, 0.60f, 0.70f },
        { "Electric Tine", "Classic tine electric piano: bell attack, warm bark.", 1, 0.0f, 0.0f, 1.00f, 7.0f, 1.20f, 0.6f, 1.00f, 1.0f, 0.10f, 0.20f, 0.09f, 0.0f, 1.80f, 0.00f, 0.50f },
        { "Celesta", "Metal bars in a wooden box: music-box sparkle.", 2, 0.0f, 0.0f, 1.00f, 4.0f, 0.90f, 0.5f, 1.00f, 1.0f, 0.25f, 0.10f, 0.12f, 0.0f, 1.60f, 0.35f, 0.50f },
        { "Grand (Sampled)", "Recorded Yamaha grand samples: the most natural sound.", 3, 0, 0, 1.0f, 0, 0, 0, 1.0f, 0, 0, 0, 0, 0, 1.0f, 0.1f, 0 },
        { "Bright Grand (Sampled)", "Sampled grand voiced brighter for pop / rock.", 3, 0, 0, 1.0f, 0, 0, 0, 1.9f, 0, 0, 0, 0, 0, 1.0f, 0.1f, 0 },
        { "Honky-Tonk (Sampled)", "Sampled grand doubled with a detuned string set.", 3, 0, 0, 1.0f, 0, 0, 14.0f, 1.2f, 0, 0, 0, 0, 0, 0.9f, 0.1f, 0 },
        { "Electric Grand (Sampled)", "Electro-acoustic stage grand: bright, focused, punchy.", 3, 0, 0, 1.0f, 0, 0, 0, 1.2f, 0, 0, 0, 0, 0, 1.0f, 0.0f, 0, 1 },
        { "Tine EP (Sampled)", "Recorded tine electric piano: bell and bark.", 3, 0, 0, 1.0f, 0, 0, 0, 1.3f, 0, 0, 0, 0, 0, 1.0f, 0.0f, 0, 2 },
        { "Suitcase EP (Sampled)", "Warm, round suitcase-style electric piano.", 3, 0, 0, 1.0f, 0, 0, 0, 1.0f, 0, 0, 0, 0, 0, 1.0f, 0.0f, 0, 3 },
        { "Harpsichord (Sampled)", "Plucked baroque harpsichord.", 3, 0, 0, 1.0f, 0, 0, 0, 2.0f, 0, 0, 0, 0, 0, 1.0f, 0.0f, 0, 4 },
        { "Clavinet (Sampled)", "Funky clavinet with a snappy pluck.", 3, 0, 0, 1.0f, 0, 0, 0, 2.0f, 0, 0, 0, 0, 0, 1.0f, 0.0f, 0, 5 },
        { "Celesta (Sampled)", "Recorded celesta bars: soft bell tone.", 3, 0, 0, 1.0f, 0, 0, 0, 1.6f, 0, 0, 0, 0, 0, 1.0f, 0.0f, 0, 6 },
        { "Music Box (Sampled)", "Wind-up music box comb.", 3, 0, 0, 1.0f, 0, 0, 0, 2.0f, 0, 0, 0, 0, 0, 1.0f, 0.0f, 0, 7 },
    };
    return m;
}
constexpr int NumModels = 18;

struct PianoParams
{
    int model = 0;
    float tone = 0.0f;          // -1..1
    float hardness = 0.0f;      // -1..1 offset
    float velCurve = 1.0f;      // gamma
    float dynamics = 36.0f;     // dB range
    float decay = 1.0f;         // decay scale
    float release = 1.0f;       // damper time scale
    float detune = 1.0f;        // unison detune scale
    float stretch = 1.0f;       // stretch tuning scale
    float hammerNoise = 1.0f;
    float mechNoise = 1.0f;
    float width = 0.7f;
    bool audience = false;
    float a4 = 440.0f;
    float transpose = 0.0f;
    bool softPedal = false;
};

//==============================================================================
class PianoVoice
{
public:
    static constexpr int MaxModes = 160;

    void prepare (float sampleRate) { sr = sampleRate; active = false; }
    bool isActive() const { return active; }

    void start (int note, float vel, const PianoParams& p, uint32_t seed);
    void releaseKey (const PianoParams& p);       // key up (dampers fall unless pedal)
    void fastFade();                              // retrigger / steal
    void render (float* L, float* R, int n);
    float energy() const { return lastEnergy; }

    int note = -1;
    bool keyDown = false, sustained = false, damped = false;
    uint64_t age = 0;

private:
    void applyDamping (float t60Scale);
    void cull();

    float sr = 48000;
    bool active = false;
    int nModes = 0;
    alignas (16) float re[MaxModes], im[MaxModes], cr[MaxModes], ci[MaxModes];
    float omega[MaxModes], freq[MaxModes];
    float panL = 0.7f, panR = 0.7f;
    float drive = 0.0f, driveNorm = 1.0f;
    float attack = 0, attackInc = 1;
    bool noDamper = false;
    float dampTime = 0.2f;
    // noise / thump
    float noiseEnv = 0, noiseDecay = 0.99f, thumpEnv = 0, thumpPhase = 0, thumpInc = 0.002f, thumpDecay = 0.999f, thumpRise = 0, thumpRiseCoef = 0.01f;
    Biquad noiseBp;
    float relNoiseEnv = 0, relDecay = 0.999f, mechLevel = 0;
    Biquad relBp;
    Rng rng;
    float fade = 1.0f, fadeCoef = 1.0f;
    int cullCounter = 0;
    float lastEnergy = 1.0f;
};


// Soundboard / case body as a bank of decaying resonators (synchronous, no IR loading delay)
class ModalBody
{
public:
    static constexpr int M = 56;
    void build (int model, float sr)
    {
        float lenS = 0.30f, lowBoost = 0.0f, dark = 0.0f;
        switch (model)
        {
            case 0: lenS = 0.34f; break;
            case 1: lenS = 0.26f; break;
            case 2: lenS = 0.22f; lowBoost = 0.6f; break;
            case 3: lenS = 0.24f; lowBoost = 0.4f; dark = 0.5f; break;
            case 4: lenS = 0.20f; lowBoost = 0.6f; break;
            case 5: lenS = 0.38f; dark = 0.3f; break;
            case 6: lenS = 0.03f; break;
            case 7: lenS = 0.14f; lowBoost = 0.8f; break;
            default: break;
        }
        for (int ch = 0; ch < 2; ++ch)
        {
            Rng rng; rng.seed ((uint32_t) (model * 7919 + ch * 104729 + 3));
            double energy = 0;
            for (int m = 0; m < M; ++m)
            {
                const float u = rng.uni();
                const float f = std::exp (lerp (std::log (75.0f), std::log (5200.0f), std::pow (u, 1.25f)));
                const float tau = (0.010f + 0.06f * (1.0f - u)) * (lenS / 0.3f);
                float amp = 0.55f * std::pow (1.0f - u, 1.3f + dark);
                if (f > 250.0f && f < 1200.0f) amp *= 1.0f + lowBoost;
                rng.uni(); // keep sequence compatible (phase)
                const float w = kTwoPi * std::min (f, 0.45f * sr) / sr;
                const float r = std::exp (-1.0f / (tau * sr));
                a1[ch][m] = 2.0f * r * std::cos (w); a2[ch][m] = -r * r;
                g[ch][m] = amp * std::sin (w);
                energy += 0.5 * (double) amp * amp / (1.0 - (double) r * r);
            }
            // limit both the overall energy and the peak frequency response (no single ringing resonance)
            double maxMag = 1.0e-9;
            for (int i = 0; i < 240; ++i)
            {
                const double f = 50.0 * std::pow (6000.0 / 50.0, i / 239.0);
                const double w = 2.0 * 3.14159265358979 * f / sr;
                double re = 0, im = 0;
                for (int m = 0; m < M; ++m)
                {
                    const double dr = 1.0 - a1[ch][m] * std::cos (w) - a2[ch][m] * std::cos (2 * w);
                    const double di = a1[ch][m] * std::sin (w) + a2[ch][m] * std::sin (2 * w);
                    const double den = dr * dr + di * di;
                    re += g[ch][m] * dr / den; im -= g[ch][m] * di / den;
                }
                maxMag = std::max (maxMag, std::sqrt (re * re + im * im));
            }
            const float norm = (float) std::min (0.75 / std::sqrt (std::max (1.0e-9, energy)), 1.1 / maxMag);
            for (int m = 0; m < M; ++m) g[ch][m] *= norm;
        }
        reset();
    }
    void reset() { for (auto& c : y1) for (auto& v : c) v = 0; for (auto& c : y2) for (auto& v : c) v = 0; }
    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        const float* in[2] = { inL, inR };
        float* out[2] = { outL, outR };
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
            {
                const float x = in[ch][i];
                float acc = 0.0f;
                for (int m = 0; m < M; ++m)
                {
                    const float y = g[ch][m] * x + a1[ch][m] * y1[ch][m] + a2[ch][m] * y2[ch][m];
                    y2[ch][m] = y1[ch][m]; y1[ch][m] = y;
                    acc += y;
                }
                out[ch][i] = acc;
            }
    }
private:
    float a1[2][M] {}, a2[2][M] {}, g[2][M] {}, y1[2][M] {}, y2[2][M] {};
};

class PianoEngine
{
public:
    static constexpr int MaxVoices = 64;
    void prepare (float sampleRate);
    void noteOn (int note, float vel, const PianoParams& p);
    void noteOff (int note, const PianoParams& p);
    void setSustain (bool down, const PianoParams& p);
    void setSampleBank (const SampleBank* b) { bank = b; }
    void allNotesOff (const PianoParams& p);
    void render (float* L, float* R, int n);
    bool sustainDown() const { return sustain; }
    std::atomic<int> activeVoices { 0 };

private:
    float sr = 48000;
    PianoVoice voices[MaxVoices];
    SampledVoice svoices[MaxVoices];
    const SampleBank* bank = nullptr;
    bool sustain = false;
    bool keyHeld[128] {};
    uint64_t ageCounter = 0;
    uint32_t seedCounter = 1;
};
} // namespace mint::piano
