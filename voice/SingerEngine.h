// Mintleaf Audio - formant singing voice engine (no JUCE dependency)
//
// Source-filter model: band-limited glottal pulse wavetables (Rosenberg flow derivative,
// three phonation shapes, half-octave mip levels) + aspiration noise -> Klatt-style cascade
// of five formant resonators. Consonants are produced with a per-syllable timeline
// (closure, burst, frication, aspiration, nasal/liquid murmur, formant transitions).
#pragma once
#include "../common/dsp/DspCore.h"
#include "Lyrics.h"
#include "Phrase.h"
#include <atomic>
#include <memory>

namespace mint::voice
{
//==============================================================================
struct GlottalTables
{
    static constexpr int Size = 2048;
    static constexpr int Levels = 18;   // half-octave steps from 512 harmonics down
    static constexpr int Shapes = 3;    // lax, modal, pressed
    std::vector<float> data;            // [shape][level][Size + 1]
    float maxHarm[Levels] {};
    float harmMag[Shapes][513] {};      // normalised harmonic magnitudes (for loudness normalisation)

    const float* table (int shape, int level) const { return data.data() + ((size_t) shape * Levels + (size_t) level) * (Size + 1); }

    static const GlottalTables& get()
    {
        static GlottalTables t;
        return t;
    }

private:
    GlottalTables()
    {
        data.assign ((size_t) Shapes * Levels * (Size + 1), 0.0f);
        const float oq[Shapes] = { 0.78f, 0.62f, 0.44f };
        const float am[Shapes] = { 0.60f, 0.70f, 0.80f };
        constexpr int H = 512;
        std::vector<double> cosT (Size), sinT (Size);
        for (int i = 0; i < Size; ++i) { cosT[(size_t) i] = std::cos (2.0 * 3.14159265358979323846 * i / Size); sinT[(size_t) i] = std::sin (2.0 * 3.14159265358979323846 * i / Size); }
        for (int l = 0; l < Levels; ++l) maxHarm[l] = (float) H / std::pow (2.0f, (float) l * 0.5f);

        for (int s = 0; s < Shapes; ++s)
        {
            // flow derivative of Rosenberg-C pulse
            std::vector<double> wave (Size);
            const double Te = oq[s], Tp = oq[s] * am[s];
            for (int i = 0; i < Size; ++i)
            {
                const double t = (double) i / Size;
                double d = 0;
                if (t < Tp) d = 0.5 * 3.14159265358979323846 / Tp * std::sin (3.14159265358979323846 * t / Tp);
                else if (t < Te) d = -3.14159265358979323846 / (2.0 * (Te - Tp)) * std::sin (3.14159265358979323846 * 0.5 * (t - Tp) / (Te - Tp));
                wave[(size_t) i] = d;
            }
            // DFT -> harmonic coefficients
            std::vector<double> a (H + 1), b (H + 1);
            for (int k = 1; k <= H; ++k)
            {
                double sa = 0, sb = 0;
                for (int i = 0; i < Size; ++i)
                {
                    const int idx = (int) (((long long) k * i) % Size);
                    sa += wave[(size_t) i] * cosT[(size_t) idx];
                    sb += wave[(size_t) i] * sinT[(size_t) idx];
                }
                a[(size_t) k] = 2.0 * sa / Size; b[(size_t) k] = 2.0 * sb / Size;
            }
            double norm = 0;
            for (int l = 0; l < Levels; ++l)
            {
                float* tb = data.data() + ((size_t) s * Levels + (size_t) l) * (Size + 1);
                const int kmax = std::max (1, (int) std::floor (maxHarm[l]));
                for (int i = 0; i < Size; ++i)
                {
                    double v = 0;
                    for (int k = 1; k <= kmax; ++k)
                    {
                        // gentle taper on the top harmonics of each level reduces Gibbs ringing
                        const double taper = k > kmax * 0.75 ? 0.5 + 0.5 * std::cos (3.14159265358979323846 * (k - kmax * 0.75) / (kmax * 0.25 + 1)) : 1.0;
                        const int idx = (int) (((long long) k * i) % Size);
                        v += taper * (a[(size_t) k] * cosT[(size_t) idx] + b[(size_t) k] * sinT[(size_t) idx]);
                    }
                    tb[i] = (float) v;
                }
                if (l == 0) { for (int i = 0; i < Size; ++i) norm = std::max (norm, (double) std::abs (tb[i])); }
                for (int i = 0; i < Size; ++i) tb[i] = (float) (tb[i] / norm);
                tb[Size] = tb[0];
            }
            for (int k = 1; k <= H; ++k) harmMag[s][k] = (float) (std::sqrt (a[(size_t) k] * a[(size_t) k] + b[(size_t) k] * b[(size_t) k]) / norm);
        }
    }
};

//==============================================================================
struct VoiceParams
{
    float size = 1.10f, tension = 0.5f, breath = 0.2f, bright = 0.0f, consLevel = 1.0f, consLen = 0.85f, humanize = 0.35f;
    float glideMs = 45.0f, scoop = 0.6f, fall = 0.0f, vibRate = 5.6f, vibDepth = 28.0f, vibDelay = 280.0f;
    float attack = 4.0f, decay = 400.0f, sustain = 1.0f, release = 160.0f, velSens = 0.5f;
    float punch = 0.45f;          // onset transient boost
    float bounce = 0.6f;          // springy pitch onset / glide overshoot
    float body = 0.6f;            // low-mid body (0..1)
    float husk = 0.0f;            // extra breath / rasp (Husky tone)
    float tilt = 0.0f;            // source spectral tilt (Falsetto / Dark)
    float gapHold = 0.04f;        // seconds a released note keeps sounding waiting for the next one (phrase stays connected)
    float power = 0.0f;           // Power tone: chesty mids, singer's formant, gentle saturation (0..1)
    float vowelBlend = 0.35f;     // pull vowels toward a common timbre
    float melodyFocus = 0.5f;     // poly: keep the top note forward, tuck the chord tones under it
    int chordBass = 0;            // 0 off, 1 "du" bass (-1 oct), 2 deep bass (-2 oct)
    float chordBassLevel = 0.8f;
    int mode = 1;                 // 0 poly, 1 mono, 2 legato
    bool legatoArticulate = true;
    float bendRange = 2.0f, a4 = 440.0f, transpose = 0.0f;
    float spread = 0.3f;
    int lyricMode = 0;            // 0 sequence, 1 first syllable only, 2 random
    int phraseMode = 0;           // PM_Talk / PM_Pad / PM_Lyrics
    int talkStyle = 0;            // TalkStyle
    int lang = 0;                 // PhraseLang
    int pad = 0;                  // 0..11
    float autoResetSec = 2.0f;
    float gain = 1.0f;
};

//==============================================================================
struct ConsSpec
{
    float closure, burst, fric, asp, murmur, trans;     // ms
    float burstF, burstBW, burstGain;
    float fricF, fricBW, fricGain;
    float lF1, lF2, lF3;                               // locus formants (<0: relative to vowel F2 factor)
    float startAmp;
    float voicedClosure;                               // voice-bar amplitude during closure/frication
    float nasal;
    float aspGain;
};

// lips close on b / p / m: their cue is the muffled dip itself, so they keep a deeper (but smooth) dip in legato
inline bool isLabial (int c) { return c == C_B || c == C_P || c == C_M; }

inline const ConsSpec& consSpec (int c)
{
    //                 clo  bur  fri  asp  mur  tra   bF    bBW   bG    fF    fBW   fG    F1   F2     F3    sA    vC    nas  aG
    static const ConsSpec t[C_Count] = {
        /* None */   {  0,   0,   0,   0,   0,  0,    0,    1,    0,    0,    1,    0,    0,   0,     0,    0.0f, 0,    0,   0 },
        /* K    */   { 28, 10, 0, 26, 0, 45, 2300, 1500, 0.35f, 0, 1, 0, 300, -1.15f, -1, 0.40f, 0, 0, 0.28f },
        /* G    */   { 22,   6,   0,   4,   0, 45, 2300, 1500, 0.25f,  0,    1,    0,  280, -1.15f,   -1,  0.50f, 0.12f,0,   0.2f },
        /* S    */   { 0, 0, 75, 0, 0, 40, 0, 1, 0, 6800, 3600, 0.19f, 300, 1950, 2900, 0.40f, 0, 0, 0 },
        /* SH   */   { 0, 0, 75, 0, 0, 55, 0, 1, 0, 3400, 2600, 0.20f, 290, 2350, 3000, 0.40f, 0, 0, 0 },
        /* Z    */   { 10, 0, 60, 0, 0, 40, 0, 1, 0, 6400, 3600, 0.17f, 280, 1900, 2900, 0.50f, 0.25f, 0, 0 },
        /* J    */   { 15, 5, 45, 0, 0, 50, 3200, 2500, 0.30f, 3700, 2500, 0.22f, 280, 2350, 3000, 0.50f, 0.20f, 0, 0 },
        /* T    */   { 26, 8, 0, 16, 0, 40, 4300, 3000, 0.35f, 0, 1, 0, 300, 1900, 2850, 0.40f, 0, 0, 0.25f },
        /* CH   */   { 24, 5, 45, 0, 0, 50, 3800, 2500, 0.30f, 3900, 2600, 0.20f, 290, 2350, 3000, 0.40f, 0, 0, 0 },
        /* TS   */   { 22, 5, 50, 0, 0, 40, 6000, 3000, 0.28f, 6600, 3600, 0.18f, 300, 1900, 2900, 0.40f, 0, 0, 0 },
        /* D    */   { 20,   5,   0,   3,   0, 40, 4000, 3000, 0.30f,  0,    1,    0,  290, 1900,  2850,  0.50f, 0.12f,0,   0.2f },
        /* N    */   { 0, 0, 0, 0, 55, 50, 0, 1, 0, 0, 1, 0, 260, 1550, 2600, 0.72f, 0, 1.0f, 0 },
        /* H    */   { 0, 0, 0, 50, 0, 22, 0, 1, 0, 0, 1, 0, -1, -1.0f, -1, 0.30f, 0, 0, 0.42f },
        /* F    */   { 0, 0, 55, 18, 0, 40, 0, 1, 0, 1900, 3000, 0.15f, 300, 950, 2600, 0.35f, 0, 0, 0.45f },
        /* B    */   { 16,   4,   0,   2,   0, 45, 1100, 1500, 0.25f,  0,    1,    0,  250,  900,  2500,  0.50f, 0.13f,0,   0.2f },
        /* P    */   { 22, 6, 0, 18, 0, 45, 950, 1500, 0.40f, 0, 1, 0, 250, 950, 2500, 0.35f, 0, 0, 0.28f },
        /* M    */   { 0, 0, 0, 0, 60, 50, 0, 1, 0, 0, 1, 0, 250, 1100, 2450, 0.60f, 0, 1.0f, 0 },
        /* Y    */   { 0, 0, 0, 0, 12, 70, 0, 1, 0, 0, 1, 0, 280, 2450, 3150, 0.75f, 0, 0, 0 },
        /* R    */   { 0, 0, 0, 0, 14, 48, 0, 1, 0, 0, 1, 0, 330, 1650, 2450, 0.70f, 0, 0.06f, 0 },
        /* L    */   {  0,   0,   0,   0,  24, 80,    0,    1,    0,    0,    1,    0,  540, 1350,  2850,  0.86f, 0,    0.0f, 0 },
        /* W    */   { 0, 0, 0, 0, 12, 70, 0, 1, 0, 0, 1, 0, 300, 750, 2500, 0.72f, 0, 0, 0 },
        /* TH   */   { 0, 0, 60, 0, 0, 40, 0, 1, 0, 6000, 5000, 0.085f, 300, 1700, 2700, 0.40f, 0, 0, 0 },
        /* DH   */   { 0, 0, 35, 0, 0, 35, 0, 1, 0, 5000, 5000, 0.07f, 300, 1650, 2650, 0.55f, 0.35f, 0, 0 },
        /* V    */   { 0, 0, 55, 0, 0, 40, 0, 1, 0, 2500, 3500, 0.10f, 300, 950, 2550, 0.50f, 0.35f, 0, 0 },
        /* ZH   */   { 0, 0, 60, 0, 0, 50, 0, 1, 0, 3600, 2500, 0.16f, 290, 2300, 2950, 0.50f, 0.25f, 0, 0 },
        /* NG   */   { 0, 0, 0, 0, 55, 50, 0, 1, 0, 0, 1, 0, 270, 1950, 2600, 0.72f, 0, 1.0f, 0 },
        /* RR   */   { 0, 0, 0, 0, 35, 70, 0, 1, 0, 0, 1, 0, 350, 1100, 1700, 0.55f, 0, 0, 0 },
    };
    return t[c < 0 || c >= C_Count ? 0 : c];
}

struct VowelSpec { float F[5]; float BW[5]; };
inline const VowelSpec& vowelSpec (int v)
{
    static const VowelSpec t[V_Count] = {
        /* a */ { { 850, 1300, 2650, 3700, 4800 }, { 120, 140, 200, 280, 360 } },
        /* i */ { { 320, 2400, 2950, 3900, 4850 }, {  85, 240, 330, 400, 420 } },
        /* u */ { { 360, 1400, 2550, 3700, 4800 }, {  95, 150, 200, 280, 360 } },
        /* e */ { { 500, 2100, 2750, 3750, 4800 }, {  95, 200, 280, 340, 400 } },
        /* o */ { { 520,  880, 2600, 3700, 4800 }, { 105, 120, 190, 280, 360 } },
        /* N */ { { 260, 1500, 2600, 3800, 4900 }, { 90, 200, 250, 300, 300 } },
        /* EO (ㅓ) */ { { 640, 1120, 2700, 3700, 4800 }, { 110, 120, 200, 280, 360 } },
        /* EU (ㅡ) */ { { 380, 1550, 2650, 3700, 4800 }, {  90, 150, 210, 280, 360 } },
        /* AE */ { { 750, 2100, 2950, 3900, 4850 }, { 120, 170, 230, 300, 380 } },
        /* IH */ { { 450, 2150, 2950, 3900, 4850 }, {  95, 180, 260, 320, 380 } },
        /* UH */ { { 500, 1200, 2650, 3700, 4800 }, { 100, 140, 200, 280, 360 } },
        /* ER */ { { 520, 1500, 1850, 3500, 4700 }, { 100, 140, 160, 280, 360 } },
    };
    return t[v < 0 || v >= V_Count ? 0 : v];
}

//==============================================================================
class SingerVoice
{
public:
    void prepare (float sampleRate, uint32_t seed)
    {
        sr = sampleRate;
        rng.seed (seed * 7919u + 17u);
        rng2.seed (seed * 104729u + 3u);
        noiseHp.set (Biquad::HighPass, 400.0f, 0.707f, 0, sr);
        nasalLp.setFreq (550.0f, sr);
        airHp.set (Biquad::HighPass, 5500.0f, 0.6f, 0, sr);
        smoothVa = 1.0f - std::exp (-(float) kTick / (0.0045f * sr));
        smoothNa = 1.0f - std::exp (-(float) kTick / (0.006f * sr));
        smoothAa = 1.0f - std::exp (-(float) kTick / (0.0012f * sr));
        bypassHp.set (Biquad::HighPass, 3500.0f, 0.6f, 0, sr);
        for (auto& r : res) r.reset();
        driftLp.setFreq (3.0f, sr / (float) kTick);
        active = false;
    }

    bool isActive() const { return active; }
    bool isReleasing() const { return releasing; }
    int key = -1;
    uint64_t age = 0;
    float lastSegVa = 1.0f;
    float codaAt = -1.0f;     // samples into the note where the finals start (-1 = on release only)
    float codaStart = -1.0f;  // (internal) when the finals started
    float segBudget = 0.0f;  // seconds the consonants of a legato syllable may take (0 = free)
    float segScale = 1.0f;
    float carryStretch = 1.0f;
    bool linkedOnset = false;
    int lastSegId = -1; float segStartF[3] = { 500, 1500, 2500 };
    float vowelMix = 1.0f, f1Floor = 0.5f, f2Floor = 0.8f;   // consonant time scale: fast passages get shorter consonants so the vowel lands on the beat
    float pan = 0.0f;

    void start (const Syllable& syl, float pitch, float vel, const VoiceParams& p)
    {
        const bool wasActive = active && env.value > 0.01f;
        const bool wasHeld = wasActive && ! releasing;
        active = true; releasing = false; fastRel = false;
        velocity = vel;
        if (! wasActive)
        {
            velS = vel; velGainCur = -1.0f; punchS = 0.0f;
            curPitch = pitch; pitchVel = 0.0f;
            for (auto& r : res) r.reset();
            fric.reset(); noiseHp.reset();
            env.value = 0.0f;
            phase = 0.0f;
            const auto& vs = vowelSpec (syl.vowel);
            for (int i = 0; i < 5; ++i) { curF[i] = vs.F[i] * p.size; curBW[i] = vs.BW[i]; }
            vibTime = 0.0f;
            firstNorm = true;
            vEqLow.reset(); vEqHigh.reset(); setLowDb = setHighDb = 99;
            { static const float lowDb[V_Count] = { 0.0f, -1.5f, -3.0f, -0.5f, -2.0f, 0.0f, -1.0f, -2.5f, -0.5f, -1.2f, -2.0f, -1.0f }; static const float highDb[V_Count] = { 0.0f, -4.0f, 2.5f, -2.5f, 2.0f, 0.0f, 1.0f, 1.5f, -1.5f, -2.5f, 2.0f, 0.5f };
              static const float trimDb0[V_Count] = { 0.0f, -1.5f, -1.0f, -1.0f, 0.0f, 0.0f, 0.0f, -0.5f, 0.0f, -1.0f, 0.0f, 0.0f };
              prevTrimDb = curTrimDb = trimDb0[syl.vowel]; vowelTrim = dbToGain (curTrimDb);
              prevLowDb = lowDb[syl.vowel]; prevHighDb = highDb[syl.vowel]; curLowDb = prevLowDb * vowelEqAmt; curHighDb = prevHighDb * vowelEqAmt; }
            vAmp = aAmp = fAmp = nas = 0.0f; vaS = naS = aaS = faS = 0.0f;
            tickPos = 0;
        }
        targetPitch = pitch;
        env.noteOn();
        articulate (syl, ! wasActive, p, wasHeld);   // retrigger while ringing: glide formants/amplitude, no jump
        scoopTime = 0.0f;
        scoopAmt = p.scoop;
        onsetOff = -scoopAmt; onsetVel = 0.0f;
        punchEnv = 1.0f; punchRise = 0.0f;
        fallAmt = 0.0f; relTime = 0.0f;
        if (! wasActive) vibTime = 0.0f;
    }

    // re-articulate a new syllable while sounding (legato)
    void articulate (const Syllable& syl, bool fromStart, const VoiceParams& vp, bool carryPrev = true)
    {
        // keep the consonants of fast notes inside a time budget so the vowel arrives on time
        if (! fromStart && segBudget > 0.0f)
        {
            float tot = 0.0f;
            if (carryPrev && codaStart < 0.0f) { if (syll.vowel2 >= 0) tot += 0.04f; for (int c : syll.codas) tot += segDur (c, true); }
            for (int c : syl.pre) tot += segDur (c, false);
            const auto& cs = consSpec (syl.cons);
            tot += (cs.closure + cs.burst + cs.fric + cs.asp + cs.murmur) * 0.001f * clampf (vp.consLen, 0.2f, 2.0f);
            tot *= segScale;
            if (tot > segBudget) segScale *= std::max (0.4f, segBudget / tot);
        }
        // natural linking: the previous syllable's off-glide and final consonants are sung first
        carrySyll = syll;
        {
            const int nextFirst = syl.pre.empty() ? syl.cons : syl.pre.front();
            auto samePlace = [] (int a, int b)
            {
                auto cls = [] (int c) { return (c == C_S || c == C_Z) ? 1 : (c == C_SH || c == C_ZH) ? 2 : (c == C_F || c == C_V) ? 3 : (c == C_TH || c == C_DH) ? 4 : 0; };
                return a == b || (cls (a) != 0 && cls (a) == cls (b));
            };
            if (! carrySyll.codas.empty() && samePlace (carrySyll.codas.back(), nextFirst)) carrySyll.codas.pop_back();   // "us so", "clouds so" -> one s
        }
        // linking: a final consonant before a vowel-initial syllable becomes its onset ("it all" -> "i-tall",
        // "night and" -> "nigh-tand", Korean words across a space). Avoids stopping the voice and restarting it.
        int linkCons = -1;
        if (! fromStart && carryPrev && codaStart < 0.0f && ! carrySyll.codas.empty() && syl.cons == C_None && syl.pre.empty()
            && syl.vowel != V_N && carrySyll.codas.back() != C_NG)
        {
            int c = carrySyll.codas.back();
            if (carrySyll.codaReleased) { if (c == C_T) c = C_D; else if (c == C_K) c = C_G; else if (c == C_P) c = C_B; }   // English: soft linked stop
            else { if (c == C_K) c = C_G; else if (c == C_T) c = C_D; else if (c == C_P) c = C_B; else if (c == C_L) c = C_R; }
            linkCons = c;
            carrySyll.codas.pop_back();
        }
        // a long held syllable ("ra-a-ang") sings its nasal / l final for longer before the next one,
        // so the final is heard instead of being swallowed by the next note
        {
            const float heldSec = tSamples / sr;
            carryStretch = fromStart ? 1.0f : clampf ((heldSec - 0.3f) * 0.4f / 0.0455f, 1.0f, 2.8f);
        }
        prefixSec = 0.0f;
        if (! fromStart && carryPrev && codaStart < 0.0f && (carrySyll.vowel2 >= 0 || ! carrySyll.codas.empty()))
        {
            if (carrySyll.vowel2 >= 0) prefixSec += 0.04f * segScale;
            for (int c : carrySyll.codas) prefixSec += carryDur (c);
        }
        preSec = 0.0f;
        for (int c : syl.pre) preSec += sd (c, false);
        offsetSamples = (prefixSec + preSec) * sr;
        codaStart = -1.0f;
        lastSegVa = curVoiceAmp;
        prevTrimDb = curTrimDb;
        prevLowDb = curLowDb / std::max (0.01f, vowelEqAmt); prevHighDb = curHighDb / std::max (0.01f, vowelEqAmt);
        syll = syl;
        if (linkCons >= 0) syll.cons = linkCons;
        linkedOnset = linkCons >= 0;
        tSamples = 0;
        burstSet = fricSet = false; prefixHandoff = false; lastSegId = -1;
        for (int i = 0; i < 5; ++i) { prevF[i] = curF[i]; prevBW[i] = curBW[i]; normFrom[i] = lastVowelF[i]; normFromBW[i] = lastVowelBW[i]; }
        prevAmp = fromStart ? 0.0f : curVoiceAmp;
        legatoArt = ! fromStart;
    }

    void glideTo (float pitch) { targetPitch = pitch; }

    // fast passages: start the finals near the predicted end of this note (the tempo of the
    // previous notes), so "ha-neul" ends its own note with "l" instead of pushing it into the next one
    void planCoda (float ioi)
    {
        codaAt = -1.0f;
        if (ioi <= 0.06f || ioi > 0.26f) return;   // slower notes keep the vowel and sing the final into the next note (held "ra-a-ang", not "ra-nnng")
        if (syll.vowel2 < 0 && syll.codas.empty()) return;
        for (int c : syll.codas)   // only finals that can be held (a held stop would be silence)
            if (! (c == C_N || c == C_M || c == C_NG || c == C_L || c == C_R || c == C_RR || c == C_W || c == C_Y)) return;
        float dur = syll.vowel2 >= 0 ? 0.07f : 0.0f;
        for (int c : syll.codas) dur += segDur (c, false);
        codaAt = std::max (0.55f * ioi, ioi - dur - 0.015f) * sr;
    }

    void legatoNote (const Syllable& syl, float pitch, float vel, bool rearticulate, const VoiceParams& p)
    {
        targetPitch = pitch;
        velocity = std::max (velocity * 0.6f, vel);
        releasing = false; fastRel = false;
        if (env.stage == Adsr::Release || env.stage == Adsr::Idle) env.noteOn();
        if (rearticulate) articulate (syl, false, p, true);
        scoopTime = 0.0f; scoopAmt = p.scoop * 0.35f;
        onsetOff = std::min (onsetOff, -scoopAmt); onsetVel = 0.0f;
        if (rearticulate) punchEnv = std::max (punchEnv, 0.6f);
    }

    void release() { if (active && ! releasing) { releasing = true; env.noteOff(); relTime = 0.0f; } }
    void kill() { active = false; releasing = false; env.kill(); key = -1; }
    void fastRelease() { if (active) { release(); fastRel = true; } }

    float currentPitch() const { return curPitch; }
    float currentF1() const { return curF[0]; }
    float currentF2() const { return curF[1]; }

    // externalPitch: if >= 0 overrides the glide target directly (audio tracking)
    void render (float* L, float* R, int n, const VoiceParams& p, float bendSemis, float modWheel, float externalPitch = -1.0f)
    {
        if (! active) return;
        const auto& gt = GlottalTables::get();
        env.set (p.attack, p.decay, p.sustain, p.release, sr);
        punchAmt = p.punch * 0.9f;
        punchDecay = std::exp (-1.0f / (0.06f * sr));
        punchRiseCoef = 1.0f - std::exp (-1.0f / (0.012f * sr));
        punchSmooth = 1.0f - std::exp (-1.0f / (0.004f * sr));
        if (fastRel) env.releaseCoef = std::exp (-4.6f / (0.02f * sr));
        else if (releasing && (syll.vowel2 >= 0 || ! syll.codas.empty()))
        {
            float hold = syll.vowel2 >= 0 ? 0.07f : 0.0f;
            for (int c : syll.codas) hold += segDur (c, false);
            const float sung = codaStart >= 0.0f ? (tSamples - codaStart) / sr : relTime;
            if (sung < hold * 0.85f) env.releaseCoef = 1.0f;
        }
        // spectral tilt of the source (falsetto / dark voices)
        tiltFc = std::exp (lerp (std::log (16000.0f), std::log (650.0f), clampf (p.tilt, 0.0f, 1.0f)));
        tiltA = std::exp (-kTwoPi * std::min (tiltFc, 0.45f * sr) / sr);

        const float panL = std::sqrt (0.5f * (1.0f - pan)), panR = std::sqrt (0.5f * (1.0f + pan));
        // velocity glides (a new note's velocity applied in one sample was a click on every legato note)
        velS += (velocity - velS) * (1.0f - std::exp (-(float) n / (0.008f * sr)));
        const float velGainT = lerp (1.0f, 0.16f + 0.92f * std::pow (velS, 1.6f), p.velSens);
        if (velGainCur < 0.0f) velGainCur = velGainT;
        const float velGainInc = (velGainT - velGainCur) / (float) std::max (1, n);
        const float tensionV = clampf (p.tension + (velS - 0.6f) * 0.35f * p.velSens, 0.0f, 1.0f);
        const float shapeF = tensionV * (GlottalTables::Shapes - 1);
        const int sh0 = std::min ((int) shapeF, GlottalTables::Shapes - 2);
        const float shFrac = shapeF - (float) sh0;
        curShape = sh0; shapeFracCur = shFrac;
        const float nyq = std::min (0.45f * sr, 19000.0f);
        const float glideCoef = p.glideMs <= 0.5f ? 0.0f : std::exp (-1.0f / (p.glideMs * 0.001f * sr / (float) kTick));
        const float dt = (float) kTick / sr; // seconds per control tick
        const auto& cs = consSpec (syll.cons);
        const float msToS = 0.001f * sr * clampf (p.consLen, 0.2f, 2.0f) * segScale;

        // consonant timeline (samples)
        const float c0 = cs.closure * msToS * (legatoArt ? (isLabial (syll.cons) ? 0.8f : 0.7f) : 1.0f);   // sung legato: shorter stop closures
        const float c1 = c0 + cs.burst * msToS;
        const float c2 = c1 + cs.fric * msToS;
        const float c3 = c2 + cs.asp * msToS * (legatoArt ? 0.55f : 1.0f);   // legato: lighter aspiration
        const float tv = c3 + cs.murmur * msToS * (legatoArt ? (linkedOnset ? 0.55f : (syll.cons == C_M ? 0.85f : 0.75f)) : 1.0f);   // linked ("ra-mi") nasals are short
        const float te = tv + std::max (1.0f, cs.trans * 0.001f * sr * clampf (0.7f + 0.3f * p.consLen, 0.4f, 1.6f) * (0.5f + 0.5f * segScale));
        const bool unvoicedStart = syll.cons != C_None && (cs.closure > 0 || cs.fric > 0 || cs.asp > 0) && cs.murmur <= 0;

        // vowel targets
        const auto& vs = vowelSpec (syll.vowel);
        float Fv[5], BWv[5];
        static const float neutralF[5] = { 620.0f, 1550.0f, 2700.0f, 3750.0f, 4800.0f };
        const float vb = syll.vowel == V_N ? 0.0f : clampf (p.vowelBlend, 0.0f, 1.0f) * 0.6f;
        for (int i = 0; i < 5; ++i)
        {
            const float f = std::exp (lerp (std::log (vs.F[i]), std::log (neutralF[i]), i < 2 ? vb : vb * 0.5f));
            Fv[i] = f * p.size; BWv[i] = vs.BW[i] * (1.0f - 0.25f * p.bright);
        }

        int done = 0;
        while (done < n)
        {
            const int len = std::min (kTick - tickPos, n - done);
            if (tickPos == 0) controlTick (p, cs, Fv, BWv, c0, c1, c2, c3, tv, te, unvoicedStart, bendSemis, modWheel, externalPitch, glideCoef, dt, nyq);

            const float* tA0 = gt.table (sh0, lvl0);
            const float* tA1 = gt.table (sh0, lvl1);
            const float* tB0 = gt.table (sh0 + 1, lvl0);
            const float* tB1 = gt.table (sh0 + 1, lvl1);

            for (int s = 0; s < len; ++s)
            {
                punchRise += (1.0f - punchRise) * punchRiseCoef;
                punchS += (punchEnv * punchRise - punchS) * punchSmooth;   // a re-triggered punch eases in, no gain step
                const float e = env.next() * (1.0f + punchAmt * punchS);
                punchEnv *= punchDecay;
                velGainCur += velGainInc;
                // glottal source
                const float pos = phase * GlottalTables::Size;
                const int i0 = (int) pos;
                const float fr = pos - (float) i0;
                auto rd = [i0, fr] (const float* t) { return t[i0] + (t[i0 + 1] - t[i0]) * fr; };
                const float gA = lerp (rd (tA0), rd (tA1), lvlFrac);
                const float gB = lerp (rd (tB0), rd (tB1), lvlFrac);
                float glot = lerp (gA, gB, shFrac) * shimmer;
                if (p.tilt > 0.001f) { tiltState = glot + tiltA * (tiltState - glot); glot = tiltState * (1.0f + 0.15f * p.tilt); }

                phase += inc * jitter;
                if (phase >= 1.0f || ! (phase >= 0.0f))
                {
                    phase = phase >= 1.0f && phase < 2.0f ? phase - 1.0f : 0.0f;
                    jitter = 1.0f + p.humanize * 0.0035f * rng.bi();
                    shimmer = 1.0f + p.humanize * 0.06f * rng.bi();
                }

                vAmp += vAmpInc; aAmp += aAmpInc; fAmp += fAmpInc; nas += nasInc;
                const float noise = noiseHp.process (rng.bi());
                const float openW = phase < 0.62f ? std::sin (kPi * phase / 0.62f) : 0.0f;
                const float breathN = noise * p.breath * 0.55f * (0.3f + 0.7f * openW) * vAmp * (1.0f + 0.7f * p.husk);
                float x = glot * vAmp + breathN + noise * aAmp;
                x *= 0.12f;
                for (auto& r : res) x = r.process (x);
                x += bypassHp.process (glot * vAmp) * 0.12f * (0.5f + 0.25f * p.bright) * bypassAmt;
                const float lp = nasalLp.process (x);
                x = x + (lp * 1.1f - x) * nas;
                x = vEqHigh.process (vEqLow.process (x));

                const float fn = fric.process (rng2.bi()) * fAmp * 0.28f;
                const float air = airHp.process (noise) * vAmp * (0.004f + 0.02f * p.breath + 0.01f * p.husk) * (0.5f + 0.5f * openW);
                compCur += compInc;
                mixCur += (mixTarget - mixCur) * mixCoef;
                const float out = ((x * compCur + air) * e + fn * p.consLevel * (releasing ? e : 1.0f)) * velGainCur * p.gain * mixCur;
                L[done + s] += out * panL;
                R[done + s] += out * panR;
            }
            tSamples += (float) len;
            tickPos = (tickPos + len) % kTick;
            done += len;
        }
        age++;
        if (! env.active() && tSamples > te) { active = false; key = -1; }
    }


private:
    static constexpr int kTick = 16;

    static float smoothstep (float x) { x = clampf (x, 0, 1); return x * x * (3.0f - 2.0f * x); }

    float sd (int c, bool fast) const { return segDur (c, fast) * segScale; }
    // consonant chains ("rt w", "st", "-ight"): each segment starts from where the previous one left the formants,
    // not from the vowel path (that jump back and forth was a broadband click)
    void chainSeg (int id, float* F)
    {
        if (id != lastSegId) { lastSegId = id; for (int i = 0; i < 3; ++i) segStartF[i] = curF[i]; }
        for (int i = 0; i < 3; ++i) F[i] = segStartF[i];
    }
    float carryDur (int c) const
    {
        const bool holdable = c == C_N || c == C_M || c == C_NG || c == C_L;
        const auto& cs = consSpec (c);
        const bool stop = cs.closure > 0 && cs.fric <= 0;   // "light my" -> "ligh' my": an unreleased final stop is brief
        return sd (c, true) * (holdable ? carryStretch : (stop ? 0.6f : 1.0f));
    }

    static float segDur (int c, bool fast)
    {
        float d = 0.05f;
        switch (c)
        {
            case C_S: case C_SH: case C_F: case C_TH: case C_Z: case C_V: case C_ZH: case C_H: case C_TS: case C_DH: d = 0.075f; break;
            case C_K: case C_T: case C_P: case C_G: case C_D: case C_B: case C_CH: case C_J: d = 0.045f; break;
            case C_N: case C_M: case C_NG: d = 0.07f; break;
            default: d = 0.05f; break;
        }
        return fast ? d * 0.65f : d;
    }

    void glideVowel (float* F, int v, float x, const VoiceParams& p) const
    {
        const auto& vs = vowelSpec (v);
        for (int i = 0; i < 3; ++i) F[i] = lerp (F[i], vs.F[i] * p.size, x);
    }

    void setNoiseFilter (int key, float f, float bw)
    {
        if (key == noiseKey) return;
        noiseKey = key;
        fric.set (Biquad::BandPass, f, f / std::max (100.0f, bw), 0, sr);
        burstSet = fricSet = false;
    }

    // one consonant sung as a short segment (onset clusters and final consonants)
    void consSegment (int c, float x, bool released, const VoiceParams& p, float* F, float base, bool legato = false)
    {
        const auto& cs = consSpec (c);
        const float k = smoothstep (x * 3.0f);
        const float loc[3] = { cs.lF1 > 0 ? cs.lF1 * p.size : F[0], cs.lF2 > 0 ? cs.lF2 * p.size : F[1], cs.lF3 > 0 ? cs.lF3 * p.size : F[2] };
        const bool obstruent = cs.closure > 0 || cs.fric > 0;
        for (int i = 0; i < 3; ++i) F[i] = lerp (F[i], loc[i], k * (legato && i == 0 && obstruent && ! isLabial (c) ? 0.5f : 1.0f));
        segActive = true; segVa = base; segNa = 0; segFa = 0; segAa = 0;
        const bool sonorant = cs.murmur > 0 || c == C_Y || c == C_W;
        const bool stop = cs.closure > 0 && cs.fric <= 0;
        const bool fricLike = cs.fric > 0 || c == C_H;
        if (sonorant)
        {
            segVa = std::max (0.25f, base) * (c == C_M ? 0.68f : (cs.nasal > 0.5f ? 0.82f : 0.88f));
            segNa = cs.nasal * (c == C_M || c == C_NG ? 0.82f : 0.75f);
        }
        else if (stop)
        {
            // inside a phrase the voice never fully stops on a stop: sung, not spoken
            const float fl = legato ? base * (c == C_B ? 0.36f : c == C_P ? 0.26f : (cs.voicedClosure > 0 ? 0.62f : 0.42f)) : 0.0f;
            segVa = lerp (base, std::max (cs.voicedClosure, fl), smoothstep (x * 4.0f));
            segNa = legato && ! isLabial (c) ? 0.2f : (cs.voicedClosure > 0 || legato ? 0.9f : 0.0f);
            if (released && x > 0.7f)
            {
                // final released stop ("that", "back"): a soft, breathy release - a sharp burst after the silent
                // closure was heard as a click
                const float y = (x - 0.7f) / 0.3f;
                setNoiseFilter (c * 2 + 1, cs.burstF * p.size, cs.burstBW);
                segFa = cs.burstGain * 0.24f * smoothstep (y / 0.45f) * (1.0f - 0.6f * y);
                segAa = 0.08f * smoothstep (y / 0.5f);
            }
        }
        else if (fricLike)
        {
            const float env = smoothstep (x * 3.0f) * (1.0f - smoothstep ((x - 0.7f) / 0.3f));
            const float fl = legato ? base * (c == C_H ? 0.7f : (cs.voicedClosure > 0 ? 0.6f : 0.32f)) : 0.0f;
            segVa = lerp (base, std::max (cs.voicedClosure, fl), smoothstep (x * 4.0f));
            if (c == C_H) segAa = 0.6f * env;
            else { setNoiseFilter (c * 2, cs.fricF * std::sqrt (p.size), cs.fricBW); segFa = cs.fricGain * env; }
        }
    }

    void controlTick (const VoiceParams& p, const ConsSpec& cs, const float* Fv, const float* BWv,
                      float c0, float c1, float c2, float c3, float tv, float te, bool unvoicedStart,
                      float bendSemis, float modWheel, float externalPitch, float glideCoef, float dt, float nyq)
    {
        const float tAll = tSamples;
        const float t = std::max (0.0f, tAll - offsetSamples);

        // ---- pitch
        if (externalPitch >= 0.0f) targetPitch = externalPitch;
        // glide: 2nd-order spring, "Bounce" lowers damping -> springy overshoot between notes
        if (p.glideMs <= 0.5f) { curPitch = targetPitch; pitchVel = 0.0f; }
        else
        {
            const float w = std::min (4.0f / (p.glideMs * 0.001f), 1.4f / dt);
            const float zeta = lerp (1.0f, 0.5f, clampf (p.bounce, 0, 1));
            pitchVel += (w * w * (targetPitch - curPitch) - 2.0f * zeta * w * pitchVel) * dt;
            curPitch += pitchVel * dt;
        }
        // note onset: scoop from below that springs past the target and settles ("boing")
        scoopTime += dt;
        {
            const float w = std::min (kTwoPi * (10.0f + 7.0f * p.bounce), 1.4f / dt);
            const float zeta = lerp (1.0f, 0.55f, clampf (p.bounce, 0, 1));
            onsetVel += (-w * w * onsetOff - 2.0f * zeta * w * onsetVel) * dt;
            onsetOff += onsetVel * dt;
        }
        const float scoop = onsetOff;
        vibTime += dt;
        const float vibFade = smoothstep ((vibTime * 1000.0f - p.vibDelay) / 350.0f);
        const float depth = (p.vibDepth + modWheel * 70.0f) * 0.01f; // semitones
        vibPhase += dt * p.vibRate * (1.0f + 0.04f * vibWobble);
        if (vibPhase > 1.0f) { vibPhase -= 1.0f; vibWobble = rng.bi(); }
        const float vib = std::sin (kTwoPi * vibPhase) * depth * vibFade;
        const float drift = driftLp.process (rng.bi()) * p.humanize * 0.25f;
        if (releasing) { relTime += dt; fallAmt = p.fall * smoothstep (relTime / clampf (p.release * 0.001f, 0.03f, 0.09f)); }
        const float pitch = curPitch + scoop + vib + drift + bendSemis - fallAmt + p.transpose;
        // keep the oscillator safe at any key / octave / bend / sample rate (f0 >= sr overran the wavetable)
        float f0 = midiToHz (std::isfinite (pitch) ? clampf (pitch, -20.0f, 140.0f) : 60.0f, p.a4);
        if (! std::isfinite (f0)) f0 = 261.6f;
        f0 = clampf (f0, 20.0f, 0.42f * sr);
        if (! std::isfinite (curPitch) || ! std::isfinite (pitchVel)) { curPitch = targetPitch; pitchVel = 0.0f; }
        if (! std::isfinite (onsetOff) || ! std::isfinite (onsetVel)) { onsetOff = 0.0f; onsetVel = 0.0f; }
        inc = f0 / sr;

        // mip level selection (never exceed Nyquist)
        const float allowed = nyq / std::max (f0, 20.0f);
        const float lv = clampf (2.0f * std::log2 (512.0f / std::max (allowed, 1.0f)), 0.0f, (float) GlottalTables::Levels - 1.001f);
        lvl0 = std::min ((int) std::ceil (lv), GlottalTables::Levels - 1);
        lvl1 = std::min (lvl0 + 1, GlottalTables::Levels - 1);
        lvlFrac = 1.0f - ((float) lvl0 - lv);

        // ---- formants
        float F[5], BW[5];
        float locus[5];
        const float relF = cs.lF2 < 0 ? -cs.lF2 : 0.0f;
        locus[0] = cs.lF1 > 0 ? cs.lF1 * p.size : Fv[0];
        locus[1] = cs.lF2 > 0 ? cs.lF2 * p.size : Fv[1] * (relF > 0 ? relF : 1.0f);
        locus[2] = cs.lF3 > 0 ? cs.lF3 * p.size : Fv[2];
        locus[3] = Fv[3]; locus[4] = Fv[4];
        if (syll.palatal && syll.cons != C_Y) { locus[0] = 280 * p.size; locus[1] = 2350 * p.size; }
        if (syll.wglide && syll.cons != C_W) { locus[0] = 300 * p.size; locus[1] = 800 * p.size; }

        // carried finals / cluster consonants were sung first: continue from where they left the formants
        // (jumping back to the previous vowel's formants for one tick was an audible click)
        if (offsetSamples > 0.0f && tAll >= offsetSamples && ! prefixHandoff)
        {
            for (int i = 0; i < 5; ++i) { prevF[i] = curF[i]; prevBW[i] = curBW[i]; }
            prefixHandoff = true;
        }
        if (syll.cons == C_None)
        {
            const float x = smoothstep (t / (0.06f * sr));
            for (int i = 0; i < 5; ++i) { F[i] = lerp (prevF[i], Fv[i], x); BW[i] = lerp (prevBW[i], BWv[i], x); }
        }
        else
        {
            // move from the previous vowel to the consonant locus during the consonant, then into the vowel
            // glides (y / w) move the tongue more slowly: a 9 ms sweep of F2 up to 2450 Hz is heard as a bright flick on high notes
            const float locusT = (syll.cons == C_Y || syll.cons == C_W) ? 0.028f * sr : std::min (tv, 0.03f * sr);
            const float toLocus = smoothstep (t / std::max (1.0f, locusT));
            const float palExtra = (syll.palatal || syll.wglide) ? 1.5f : 1.0f;
            const float x = t < tv ? 0.0f : smoothstep ((t - tv) / ((te - tv) * palExtra));
            for (int i = 0; i < 5; ++i)
            {
                // sung legato: F1 only partly closes on obstruents, so the voice under the consonant stays full
                const float f1Cap = (legatoArt && i == 0 && (cs.closure > 0 || cs.fric > 0) && ! isLabial (syll.cons)) ? 0.5f : 1.0f;
                const float startF = lerp (prevF[i], locus[i], legatoArt ? toLocus * f1Cap : 1.0f);
                F[i] = lerp (startF, Fv[i], x);
                BW[i] = lerp (BWv[i] * (cs.nasal > 0 && t < tv ? 1.4f : 1.0f), BWv[i], x);
            }
        }
        // consonant segments: carried finals, onset clusters, finals / off-glide on release
        segActive = false;
        {
            const float tSec = tAll / sr;
            if (tSec < prefixSec)
            {
                float tt = tSec;
                if (carrySyll.vowel2 >= 0)
                {
                    const float g = 0.04f * segScale;
                    if (tt < g) { glideVowel (F, carrySyll.vowel2, smoothstep (tt / g), p); segActive = true; segVa = prevAmp; segNa = 0; segFa = 0; segAa = 0; }
                    tt -= g;
                }
                if (! segActive)
                    for (int k = 0; k < (int) carrySyll.codas.size(); ++k)
                    {
                        const int c = carrySyll.codas[(size_t) k];
                        const float d = carryDur (c);
                        if (tt < d) { chainSeg (100 + k, F); consSegment (c, clampf (tt / d, 0, 1), false, p, F, std::max (0.3f, prevAmp), true); break; }
                        tt -= d;
                    }
            }
            else if (tSec < prefixSec + preSec)
            {
                float tt = tSec - prefixSec;
                for (int k = 0; k < (int) syll.pre.size(); ++k)
                {
                    const int c = syll.pre[(size_t) k];
                    const float d = sd (c, false);
                    if (tt < d) { chainSeg (200 + k, F); consSegment (c, clampf (tt / d, 0, 1), true, p, F, legatoArt ? prevAmp : 0.0f, legatoArt); break; }
                    tt -= d;
                }
            }
            const bool hasTail = syll.vowel2 >= 0 || ! syll.codas.empty();
            if (hasTail && codaStart < 0.0f && ((codaAt > 0.0f && tAll >= codaAt && ! releasing) || releasing))
                codaStart = releasing ? tAll - relTime * sr : tAll;
            if (hasTail && codaStart >= 0.0f)
            {
                // finals are sung at the end of their own note (predicted from the tempo) or on release,
                // and the last one is held until the next note / the end of the release
                float tt = (tAll - codaStart) / sr;
                if (syll.vowel2 >= 0) { glideVowel (F, syll.vowel2, smoothstep (tt / 0.07f), p); tt -= 0.07f; }
                if (tt >= 0.0f && ! syll.codas.empty())
                {
                    bool done = false;
                    for (int k = 0; k < (int) syll.codas.size(); ++k)
                    {
                        const int c = syll.codas[(size_t) k];
                        const float d = segDur (c, false);
                        if (tt < d) { chainSeg (300 + k, F); consSegment (c, clampf (tt / d, 0, 1), syll.codaReleased && releasing, p, F, 1.0f); done = true; break; }
                        tt -= d;
                    }
                    if (! done)
                    {
                        chainSeg (300 + (int) syll.codas.size() - 1, F);
                        consSegment (syll.codas.back(), 1.0f, false, p, F, 1.0f);
                        // after a released final stop: a short breath tail instead of an abrupt end of the burst
                        const auto& lc = consSpec (syll.codas.back());
                        if (syll.codaReleased && releasing && lc.closure > 0 && lc.fric <= 0)
                        {
                            float rest = tt;
                            for (int c : syll.codas) rest -= segDur (c, false);
                            segAa = 0.08f * std::exp (-std::max (0.0f, rest) / 0.03f);
                            segFa = 0.0f;
                        }
                    }
                }
            }
        }

        // high notes: only a light floor on F1 / F2 (tuning every vowel's F1 / F2 up to the pitch merged them all into one vowel)
        // on the steady vowel only a light floor (tuning every vowel's F1 / F2 up to the pitch merged them all into
        // one vowel); through consonants the full soprano floor, so a low locus under a high pitch does not empty the sound
        {
            float vt = 1.0f;
            if (segActive) vt = 0.0f;
            else if (syll.cons != C_None) vt = t < tv ? 0.0f : smoothstep ((t - tv) / std::max (1.0f, te - tv));
            vowelMix += (vt - vowelMix) * (1.0f - std::exp (-(float) kTick / (0.012f * sr)));
            f1Floor = lerp (1.12f, 0.5f, vowelMix); f2Floor = lerp (2.0f, 0.8f, vowelMix);
            F[0] = std::max (F[0], f0 * f1Floor); if (F[1] < f0 * f2Floor) F[1] = f0 * f2Floor;
        }
        for (int i = 0; i < 5; ++i)
        {
            F[i] = std::min (F[i], nyq * (0.82f + 0.03f * (float) i));
            BW[i] = std::max ({ BW[i], f0 * (i == 0 ? 0.38f : 0.26f), F[i] * 0.06f });
            curF[i] = F[i]; curBW[i] = BW[i];
            res[i].set (F[i], BW[i], sr);
        }

        // ---- amplitudes
        float va = 1.0f, aa = 0.0f, fa = 0.0f, na = 0.0f;
        if (syll.cons != C_None)
        {
            // legato: voiceless consonants between vowels keep a little voicing (sung, not spoken),
            // h stays breathy-voiced, so the line flows instead of chopping
            // when carried finals / cluster consonants came first, start from where they left the voice
            // (not from the previous vowel) - otherwise the voice jumps back up for a moment ("pop")
            const float fromAmp = offsetSamples > 0.0f ? std::min (prevAmp, lastSegVa) : prevAmp;
            float closureAmp = cs.voicedClosure;
            if (legatoArt)
            {
                const bool voiced = cs.voicedClosure > 0.0f;
                // fast notes keep even more of the voice under the consonant (a consonant on every 16th must not chop)
                const float fast = clampf ((1.0f - segScale) / 0.45f, 0.0f, 1.0f) * 0.12f;
                float f = syll.cons == C_H ? 0.7f : (cs.closure > 0 && cs.fric <= 0 ? (voiced ? 0.62f : 0.42f)
                                                                                     : (cs.fric > 0 ? (voiced ? 0.6f : 0.32f) : 0.0f));
                if (syll.cons == C_B) f = 0.36f; else if (syll.cons == C_P) f = 0.26f;
                closureAmp = std::max (cs.voicedClosure, fromAmp * (f > 0.0f ? f + fast : 0.0f));
            }
            // after s / sh / f the voice fades in under the end of the hiss (no gap, no "pop")
            float rampStart = std::max (0.0f, c3 - (cs.fric > 0 ? 0.010f * sr : 0.0f));
            if (legatoArt && cs.asp > 0 && cs.fric <= 0) rampStart = std::min (rampStart, c2);   // voice returns under the aspiration
            if (t < rampStart)
                va = legatoArt ? lerp (closureAmp, fromAmp, 1.0f - smoothstep (t / (0.012f * sr))) : cs.voicedClosure;
            else
            {
                if (t < tv) va = linkedOnset ? std::min (1.0f, cs.startAmp + 0.12f) : cs.startAmp;
                else va = lerp (cs.startAmp, 1.0f, smoothstep ((t - tv) / std::max (1.0f, (te - tv) * 0.7f)));
                if (unvoicedStart) va = lerp (closureAmp, va, smoothstep ((t - rampStart) / (0.016f * sr)));
                else if (legatoArt && offsetSamples > 0.0f) va = lerp (fromAmp, va, smoothstep (t / (0.015f * sr)));   // "heart will": voice comes back smoothly after a carried stop
            }

            if (t >= c0 && t < c1)
            {
                const float x = (t - c0) / std::max (1.0f, c1 - c0);
                // soft burst: short rise, smaller for voiced (lenis) stops, so it does not click
                fa = cs.burstGain * (cs.voicedClosure > 0 ? 0.4f : 0.6f) * smoothstep (x * 2.0f + 0.1f) * (1.0f - x) * (1.0f - x) * 1.4f;
                if (! burstSet) { fric.set (Biquad::BandPass, cs.burstF * p.size, cs.burstF / cs.burstBW, 0, sr); burstSet = true; fricSet = false; noiseKey = -1; }
            }
            else if (t >= c1 && t < c2)
            {
                const float x = (t - c1) / std::max (1.0f, c2 - c1);
                fa = cs.fricGain * smoothstep (x * 3.0f) * (1.0f - smoothstep ((x - 0.65f) / 0.35f));
                if (! fricSet) { fric.set (Biquad::BandPass, cs.fricF * std::sqrt (p.size), cs.fricF / cs.fricBW, 0, sr); fricSet = true; burstSet = false; noiseKey = -1; }
            }
            if (t >= c2 && t < c3 + 0.01f * sr)
            {
                const float x = (t - c2) / std::max (1.0f, c3 - c2);
                aa = cs.aspGain * (1.0f - 0.6f * clampf (x, 0, 1)) * (t < c3 ? 1.0f : 0.3f);
            }
            if (cs.nasal > 0)
                { const float nk = syll.cons == C_M ? 0.8f : 0.72f; na = t < tv ? cs.nasal * nk : cs.nasal * nk * (1.0f - smoothstep ((t - tv) / (0.03f * sr))); }
            if ((cs.voicedClosure > 0 || (legatoArt && cs.closure > 0 && cs.fric <= 0)) && t < c3 + 0.012f * sr)   // voice bar (b, d, g) opens up gradually, no "pop"
                na = std::max (na, (legatoArt && ! isLabial (syll.cons) ? 0.2f : 0.8f) * (t < c3 ? 1.0f : 1.0f - smoothstep ((t - c3) / (0.012f * sr))));
        }
        if (syll.vowel == V_N) na = std::max (na, 0.75f);
        if (segActive) { va = segVa; na = segNa; fa = segFa; aa = segAa; lastSegVa = segVa; }
        curVoiceAmp = va;

        // vowel tone equaliser: closed vowels (i, u, o, e) have a dominant first harmonic and a weak
        // upper spectrum; trim the low end and lift their F2/F3 region so syllables sound alike
        {
            static const float lowDb[V_Count]  = { 0.0f, -1.5f, -3.0f, -0.5f, -2.0f, 0.0f, -1.0f, -2.5f, -0.5f, -1.2f, -2.0f, -1.0f };
            static const float highDb[V_Count] = { 0.0f, -4.0f,  2.5f, -2.5f,  2.0f, 0.0f, 1.0f, 1.5f, -1.5f, -2.5f, 2.0f, 0.5f };
            const float x = syll.cons == C_None ? smoothstep (t / (0.06f * sr)) : (t < tv ? 0.3f : smoothstep ((t - tv) / std::max (1.0f, te - tv)));
            const float amt = clampf (vowelEqAmt, 0.0f, 1.0f);
            const float tl = lerp (prevLowDb, lowDb[syll.vowel], x) * amt;
            const float th = lerp (prevHighDb, highDb[syll.vowel], x) * amt;
            curLowDb = tl; curHighDb = th;
            static const float trimDb[V_Count] = { 0.0f, -1.5f, -1.0f, -1.0f, 0.0f, 0.0f, 0.0f, -0.5f, 0.0f, -1.0f, 0.0f, 0.0f };
            vowelTrim = dbToGain (lerp (prevTrimDb, trimDb[syll.vowel], x));
            curTrimDb = lerp (prevTrimDb, trimDb[syll.vowel], x);
            if (std::abs (tl - setLowDb) > 0.05f || std::abs (th - setHighDb) > 0.05f)
            {
                vEqLow.set (Biquad::LowShelf, 520.0f, 0.7f, tl, sr);
                vEqHigh.set (Biquad::Peak, 2700.0f * p.size / 1.1f, 0.7f, th, sr);
                setLowDb = tl; setHighDb = th;
            }
        }

        const float k = 1.0f / (float) kTick;
        vaS += (va - vaS) * smoothVa; naS += (na - naS) * smoothNa; aaS += (aa - aaS) * smoothAa; faS += (fa - faS) * smoothAa;
        vAmpInc = (vaS - vAmp) * k; aAmpInc = (aaS - aAmp) * k; fAmpInc = (faS - fAmp) * k; nasInc = (naS - nas) * k;

        if (++normCounter >= 4 || firstNorm)
        {
            normCounter = 0;
            // normalise on the vowel being sung (not the passing consonant formants): otherwise the make-up
            // gain rises during l / n / y and overshoots when the vowel opens ("jumping" syllables)
            // (follows the vowel-to-vowel path: previous vowel -> this vowel, skipping consonant loci)
            const float xn = syll.cons == C_None ? smoothstep (t / (0.06f * sr))
                                                 : (t < tv ? 0.0f : smoothstep ((t - tv) / std::max (1.0f, te - tv)));
            float Ft[5], Bt[5];
            for (int i = 0; i < 5; ++i)
            {
                const float fv = legatoArt ? std::exp (lerp (std::log (std::max (50.0f, normFrom[i])), std::log (Fv[i]), xn)) : Fv[i];
                const float bv = legatoArt ? lerp (normFromBW[i], BWv[i], xn) : BWv[i];
                Ft[i] = std::min (fv, nyq * (0.82f + 0.03f * (float) i));
                Bt[i] = std::max ({ bv, f0 * (i == 0 ? 0.38f : 0.26f), Ft[i] * 0.06f });
            }
            Ft[0] = std::max (Ft[0], f0 * f1Floor); Ft[1] = std::max (Ft[1], f0 * f2Floor);
            float target = normGain (f0, curShape, shapeFracCur, Ft, Bt);
            // legato obstruents: the formants pass through the consonant locus, which can be far quieter than
            // either vowel - make up part of that loss so the line does not dip ("chopped" syllables)
            // vowel-initial syllable after a sung final (e.g. "-n" + "eu"): the formants start from the final's
            // locus, not from the previous vowel - normalise on where they really are, otherwise the vowel swells in late
            if (legatoArt && syll.cons == C_None && ! segActive && t < 0.06f * sr)
            {
                float Fa[5], Ba[5];
                for (int i = 0; i < 5; ++i) { Fa[i] = curF[i]; Ba[i] = curBW[i]; }
                target = normGain (f0, curShape, shapeFracCur, Fa, Ba);
            }
            else if (legatoArt && (syll.cons == C_Y || syll.cons == C_W || syll.cons == C_R || syll.cons == C_L) && t < te && ! segActive)
            {
                // glides / liquids pass through high, close F2-F3 (y: 2450 / 3150): that region rings louder than the
                // vowel path; never boost here, only pull the gain down (no bright flick at "yo" / "wa" on high notes)
                float Fa[5], Ba[5];
                for (int i = 0; i < 5; ++i) { Fa[i] = curF[i]; Ba[i] = curBW[i]; }
                target = std::min (target, normGain (f0, curShape, shapeFracCur, Fa, Ba));
            }
            else if (legatoArt && (cs.closure > 0 || cs.fric > 0) && ! isLabial (syll.cons) && t < te && ! segActive)
            {
                float Fa[5], Ba[5];
                for (int i = 0; i < 5; ++i) { Fa[i] = curF[i]; Ba[i] = curBW[i]; }
                const float actual = normGain (f0, curShape, shapeFracCur, Fa, Ba);
                target = clampf (actual, target, target * 1.6f);
            }
            for (int i = 0; i < 5; ++i) { lastVowelF[i] = Ft[i]; lastVowelBW[i] = Bt[i]; }
            vowelComp = firstNorm ? target * vowelTrim : vowelComp + (target * vowelTrim - vowelComp) * 0.22f;
            if (firstNorm) compCur = vowelComp;
            firstNorm = false;
        }
        compInc = (vowelComp - compCur) / (float) kTick;
        // direct high band of the glottal pulse: closed vowels (i, u, e) get loudness make-up gain,
        // which would turn the raw pulse edges into audible ticks, so they take much less of it
        {
            static const float byV[V_Count] = { 1.0f, 0.25f, 0.45f, 0.55f, 0.7f, 0.45f, 0.8f, 0.5f, 0.8f, 0.4f, 0.55f, 0.65f };
            bypassAmt += (byV[syll.vowel] - bypassAmt) * 0.08f;
        }
    }

    // Analytic loudness: energy of glottal harmonics through the formant cascade
    float normGain (float f0, int sh, float shFrac, const float* Ft, const float* Bt) const
    {
        Resonator rt[5];
        for (int i = 0; i < 5; ++i) rt[i].set (Ft[i], Bt[i], sr);
        const auto& gt = GlottalTables::get();
        const float nyq = std::min (0.45f * sr, 12000.0f);
        const int kmax = std::min (512, std::max (1, (int) (nyq / std::max (f0, 20.0f))));
        double energy = 0.0;
        for (int k = 1; k <= kmax; ++k)
        {
            const float w = kTwoPi * f0 * (float) k / sr;
            const float c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
            float mag = 0.12f * lerp (gt.harmMag[sh][k], gt.harmMag[sh + 1][k], shFrac) / std::sqrt (1.0f + (f0 * (float) k / tiltFc) * (f0 * (float) k / tiltFc));
            for (const auto& r : rt)
            {
                const float re = 1.0f - r.b * c1 - r.c * c2;
                const float im = r.b * s1 + r.c * s2;
                mag *= std::abs (r.a) / std::sqrt (re * re + im * im + 1.0e-12f);
            }
            const float fk = f0 * (float) k;
            const float wA = (fk * fk) / (fk * fk + 420.0f * 420.0f) * (1.0f + 0.6f * fk * fk / (fk * fk + 2500.0f * 2500.0f)) / (1.0f + std::pow (fk / 9000.0f, 4.0f));
            energy += 0.5 * (double) mag * mag * wA * wA;
        }
        const float rms = (float) std::sqrt (energy) + 1.0e-6f;
        // partial normalisation keeps a little natural vowel colour
        return clampf (std::pow (0.10f / rms, 0.97f), 0.02f, 80.0f);
    }

    float sr = 48000.0f;
    bool active = false, releasing = false, fastRel = false, legatoArt = false, burstSet = false, fricSet = false, prefixHandoff = false;
    Syllable syll;
    float tSamples = 0;
    int tickPos = 0;
    Adsr env;
    float velocity = 1.0f, velS = 1.0f, velGainCur = -1.0f;
    float curPitch = 60, targetPitch = 60, scoopTime = 1, scoopAmt = 0, fallAmt = 0, relTime = 0;
    float pitchVel = 0, onsetOff = 0, onsetVel = 0;
    float vibTime = 0, vibPhase = 0, vibWobble = 0;
    float phase = 0, inc = 0.01f, jitter = 1.0f, shimmer = 1.0f;
    int lvl0 = 0, lvl1 = 1; float lvlFrac = 0;
    float curF[5] { 860, 1320, 2850, 3950, 4950 }, curBW[5] { 90, 100, 140, 200, 260 };
    float prevF[5] {}, prevBW[5] {};
    float normFrom[5] { 800, 1300, 2800, 3800, 4800 }, normFromBW[5] { 90, 100, 140, 200, 260 };
    float lastVowelF[5] { 800, 1300, 2800, 3800, 4800 }, lastVowelBW[5] { 90, 100, 140, 200, 260 };
    float prevAmp = 0, curVoiceAmp = 0;
    float vAmp = 0, aAmp = 0, fAmp = 0, nas = 0, vAmpInc = 0, aAmpInc = 0, fAmpInc = 0, nasInc = 0;
    float vowelComp = 1.0f, compCur = 1.0f, compInc = 0.0f;
    Syllable carrySyll;
    float prefixSec = 0, preSec = 0, offsetSamples = 0;
    bool segActive = false; float segVa = 0, segNa = 0, segFa = 0, segAa = 0;
    int noiseKey = -1;
    float tiltState = 0, tiltA = 0, tiltFc = 20000.0f;
public:
    float mixTarget = 1.0f, mixCur = 1.0f, mixCoef = 0.002f;
private:
    float bypassAmt = 1.0f; float vaS = 0, naS = 0, aaS = 0, faS = 0, smoothVa = 0.1f, smoothNa = 0.1f, smoothAa = 0.3f;
    Biquad vEqLow, vEqHigh;
    float prevLowDb = 0, prevHighDb = 0, curLowDb = 0, curHighDb = 0, setLowDb = 99, setHighDb = 99;
    float vowelTrim = 1.0f, prevTrimDb = 0.0f, curTrimDb = 0.0f;
public:
    float vowelEqAmt = 1.0f;
private:
    float punchEnv = 0.0f, punchDecay = 0.999f, punchAmt = 0.0f, punchRise = 0.0f, punchRiseCoef = 0.01f, punchS = 0.0f, punchSmooth = 0.01f;
    int normCounter = 0, curShape = 0; float shapeFracCur = 0; bool firstNorm = true;
    Resonator res[5];
    Biquad fric, noiseHp, airHp, bypassHp;
    OnePoleLP nasalLp, driftLp;
    Rng rng, rng2;
};


//==============================================================================
class SingerEngine
{
public:
    static constexpr int MaxVoices = 8;

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < MaxVoices; ++i) voices[i].prepare (sr, (uint32_t) i + 1);
        bassVoice.prepare (sr, 77);
        post[0].prepare (sr); post[1].prepare (sr);
        held.clear(); held.reserve (128); sustained.clear(); sustained.reserve (128);
        idleSamples = 1 << 30;
    }

    void setLyrics (std::shared_ptr<const std::vector<Syllable>> l) { lyrics = std::move (l); }

    void resetLyrics() { lyricPos = 0; lyricIndex.store (0); babbler.reset(); phraseStartFlag = true; prevTalkKey = -1; }

    void noteOn (int key, float vel, const VoiceParams& p)
    {
        key = std::clamp (key, 0, 127);
        phraseStartFlag = held.empty() && (clock - lastAllOffClock) > (int64_t) (0.3f * sr);
        ++keyCount[key];   // overlapping same-pitch notes: the earlier note's late note-off must not end the new one
        held.erase (std::remove_if (held.begin(), held.end(), [key] (const Held& h) { return h.key == key; }), held.end());
        held.push_back ({ key, vel });
        sustained.erase (std::remove (sustained.begin(), sustained.end(), key), sustained.end());
        if (idleSamples > (int64_t) (p.autoResetSec * sr) && p.autoResetSec > 0.0f) lyricPos = 0;
        idleSamples = 0;
        const float pitch = (float) key;

        const float ioi = (float) (clock - lastNoteOnClock) / sr;
        const bool sameChord = (clock - lastNoteOnClock) < (int64_t) (0.04f * sr) && haveLastSyl;
        lastNoteOnClock = clock;
        // fast passages: consonants shrink (down to 55 %) so vowels stay on the beat and the line flows
        const float segScale = clampf (0.55f + 0.45f * (ioi - 0.12f) / 0.28f, 0.55f, 1.0f);
        if (p.chordBass > 0) updateBass (true, sameChord, vel, p);
        if (p.mode == 0) // poly
        {
            auto& v = allocVoice (p);
            const auto syl = sameChord ? lastSyl : nextSyllable (p, key);
            lastSyl = syl; haveLastSyl = true;
            v.key = key;
            v.segScale = sameChord ? 1.0f : segScale;
            v.pan = clampf (((float) (key - 60) / 24.0f) * p.spread, -1.0f, 1.0f);
            v.start (syl, pitch, vel, p);
            v.age = ++ageCounter;
            return;
        }
        auto& v = voices[0];
        v.segScale = segScale;
        v.segBudget = ioi < 0.6f ? std::max (0.035f, 0.33f * ioi) : 0.0f;
        for (int i = 1; i < MaxVoices; ++i) voices[i].fastRelease();
        v.pan = 0;
        pendingRelease = 0;   // a new note inside the gap window continues the phrase (no release/retrigger pop)
        const bool sounding = v.isActive() && ! v.isReleasing();
        if (sounding && p.mode == 2)
        {
            const bool art = p.legatoArticulate;
            v.legatoNote (art ? nextSyllable (p, key) : currentSyllable(), pitch, vel, art, p);
            v.planCoda (ioi);
            v.key = key;
        }
        else
        {
            const auto syl = nextSyllable (p, key);
            if (v.isActive() && p.glideMs > 0.5f && sounding) v.glideTo (pitch);
            v.start (syl, pitch, vel, p);
            v.planCoda (ioi);
            v.key = key;
        }
    }

    void noteOff (int key, const VoiceParams& p)
    {
        key = std::clamp (key, 0, 127);
        if (keyCount[key] > 1) { --keyCount[key]; return; }
        keyCount[key] = 0;
        if (sustain) { if (std::find (sustained.begin(), sustained.end(), key) == sustained.end()) sustained.push_back (key); return; }
        held.erase (std::remove_if (held.begin(), held.end(), [key] (const Held& h) { return h.key == key; }), held.end());
        if (p.chordBass > 0) updateBass (false, false, 0.0f, p);
        if (p.mode == 0)
        {
            for (auto& v : voices) if (v.isActive() && v.key == key && ! v.isReleasing()) v.release();
            return;
        }
        auto& v = voices[0];
        if (v.key != key) return;
        if (! held.empty())
        {
            const auto& h = held.back();
            v.glideTo ((float) h.key);
            v.key = h.key;
        }
        else { pendingRelease = std::max (1, (int) (p.gapHold * sr)); lastAllOffClock = clock; }   // wait a moment: detached notes in a phrase stay connected
    }

    void setSustain (bool down, const VoiceParams& p)
    {
        if (sustain == down) return;
        sustain = down;
        if (! down)
        {
            auto keys = sustained; sustained.clear();
            for (int k : keys)
            {
                const bool stillHeld = std::find_if (held.begin(), held.end(), [k] (const Held& h) { return h.key == k; }) != held.end();
                if (stillHeld) noteOff (k, p);
            }
        }
    }

    void allNotesOff() { std::fill (std::begin (keyCount), std::end (keyCount), 0); held.clear(); sustained.clear(); for (auto& v : voices) v.release(); bassVoice.release(); bassKey = -1; pendingRelease = 0; }
    void panic() { std::fill (std::begin (keyCount), std::end (keyCount), 0); held.clear(); sustained.clear(); for (auto& v : voices) v.kill(); bassVoice.kill(); bassKey = -1; }

    // Chord bass layer: the lowest held key is doubled by a bass singer ("du" 1 octave down, "deep" 2 octaves down)
    VoiceParams bassParams (const VoiceParams& p) const
    {
        VoiceParams b = p;
        const bool deep = p.chordBass == 2;
        b.size = deep ? 0.74f : 0.84f; b.tension = deep ? 0.36f : 0.45f; b.breath = 0.08f; b.bright = deep ? -0.55f : -0.2f;
        b.body = 0.35f; b.scoop = 0.15f; b.bounce = 0.0f; b.fall = 0.0f; b.vibDepth = 10.0f; b.vibDelay = 400.0f;
        b.humanize = 0.15f; b.consLen = 0.8f; b.vowelBlend = 0.2f; b.punch = 0.1f; b.mode = 2;
        b.attack = std::max (6.0f, p.attack); b.release = std::max (90.0f, p.release * 0.8f);
        b.gain = p.gain * p.chordBassLevel * (deep ? 0.85f : 0.8f);
        b.transpose = p.transpose - (deep ? 24.0f : 12.0f);
        b.spread = 0.0f;
        return b;
    }

    void updateBass (bool isNoteOn, bool sameChord, float vel, const VoiceParams& p)
    {
        if (held.empty()) { bassVoice.release(); bassKey = -1; return; }
        int lowest = 128; for (auto& h : held) lowest = std::min (lowest, h.key);
        const auto bp = bassParams (p);
        Syllable syl; syl.cons = C_D; syl.vowel = p.chordBass == 2 ? V_O : V_U; syl.romaji = p.chordBass == 2 ? "do" : "du";
        if (isNoteOn && (! bassVoice.isActive() || bassVoice.isReleasing() || ! sameChord))
        {
            if (bassVoice.isActive() && ! bassVoice.isReleasing()) bassVoice.legatoNote (syl, (float) lowest, vel, true, bp);
            else bassVoice.start (syl, (float) lowest, vel, bp);
            bassKey = lowest;
        }
        else if (lowest != bassKey) { bassVoice.glideTo ((float) lowest); bassKey = lowest; }
    }

    void setPitchBend (float norm) { bend = norm; }
    void setModWheel (float v) { modWheel = v; }

    void render (float* L, float* R, int n, const VoiceParams& p, float externalPitch = -1.0f)
    {
        const float bendSemis = bend * p.bendRange;
        bool any = false;
        if (tailLeft > 0)   // faded-out tails of stolen voices
        {
            const int m = std::min (n, tailLeft);
            for (int i = 0; i < m; ++i)
            {
                const int k = (tailPos + i) % kTailLen;
                L[i] += tailL[k]; R[i] += tailR[k]; tailL[k] = tailR[k] = 0.0f;
            }
            tailPos = (tailPos + m) % kTailLen; tailLeft -= m;
            any = true;
        }
        if (p.mode == 0)
        {
            int top = -1, count = 0;
            for (auto& v : voices) if (v.isActive() && ! v.isReleasing()) { top = std::max (top, v.key); ++count; }
            const float under = dbToGain (-7.0f * clampf (p.melodyFocus, 0.0f, 1.0f));
            const float stack = 1.0f / std::sqrt (1.0f + 0.3f * (float) std::max (0, count - 1));
            for (auto& v : voices)
                if (v.isActive()) v.mixTarget = (v.key == top && ! v.isReleasing() ? 1.0f : under) * (count > 1 ? stack * 1.25f : 1.0f);
        }
        else for (auto& v : voices) v.mixTarget = 1.0f;
        for (int i = 0; i < MaxVoices; ++i)
        {
            auto& v = voices[i];
            if (! v.isActive()) continue;
            any = true;
            v.render (L, R, n, p, bendSemis, modWheel, (i == 0 && p.mode != 0) ? externalPitch : -1.0f);
        }
        if (pendingRelease > 0) { pendingRelease -= n; if (pendingRelease <= 0) { pendingRelease = 0; if (held.empty()) voices[0].release(); } }
        if (bassVoice.isActive())
        {
            if (p.chordBass <= 0) bassVoice.release();   // switched off while sounding: fade out, no cut
            const auto bp = bassParams (p); bassVoice.render (L, R, n, bp, bendSemis, modWheel); any = true;
        }
        clock += n;
        if (! any) idleSamples += n;
        // post EQ (presence / air / low cut)
        post[0].set (p.bright, p.body, p.power, sr); post[1].set (p.bright, p.body, p.power, sr);
        post[0].process (L, n); post[1].process (R, n);
        // UI info
        if (voices[0].isActive() || any)
        {
            const auto& v = voices[0].isActive() ? voices[0] : voices[findLoudest()];
            uiPitch.store (v.currentPitch()); uiF1.store (v.currentF1()); uiF2.store (v.currentF2());
        }
        uiActive.store (any);
    }

    std::atomic<int> lyricIndex { 0 };
    std::atomic<const BankSyl*> uiSyl { nullptr };   // Talk / Pad: the syllable being sung (static bank, safe to read)
    std::atomic<float> uiPitch { 60 }, uiF1 { 800 }, uiF2 { 1300 };
    std::atomic<bool> uiActive { false };

private:
    struct Held { int key; float vel; };
    int keyCount[128] = {};

    struct PostEq
    {
        Biquad hp, warmth, body, boxy, presence, air, air2, chest, ring; float lastB = -99, lastBody = -99, lastPow = -99; float sr = 48000;
        float drive = 1.0f;
        void prepare (float s) { sr = s; hp.set (Biquad::HighPass, 85.0f, 0.7f, 0, sr); lastB = lastBody = lastPow = -99; }
        void set (float bright, float bodyAmt, float pw, float s)
        {
            sr = s;
            if (std::abs (bright - lastB) < 0.001f && std::abs (bodyAmt - lastBody) < 0.001f && std::abs (pw - lastPow) < 0.001f) return;
            lastB = bright; lastBody = bodyAmt; lastPow = pw;
            // power: strong 1 kHz chest/mid push + 3 kHz singer's ring, less air (forceful, not piercing)
            chest.set (Biquad::Peak, 1100.0f, 0.9f, 2.8f * pw, sr);
            ring.set (Biquad::Peak, 3200.0f, 0.9f, 2.0f * pw, sr);
            drive = 1.0f + 1.4f * pw;
            // low-mid body: chest warmth + vocal body around 300-450 Hz, tidy the 800 Hz "boxy" zone a little
            warmth.set (Biquad::LowShelf, 240.0f, 0.7f, 3.0f * bodyAmt, sr);
            body.set (Biquad::Peak, 380.0f, 0.75f, 7.0f * bodyAmt, sr);
            boxy.set (Biquad::Peak, 900.0f, 1.2f, -1.5f * bodyAmt, sr);
            presence.set (Biquad::Peak, 2350.0f, 0.75f, 5.5f + 3.0f * bright, sr);
            air.set (Biquad::HighShelf, 5500.0f, 0.6f, 5.5f + 4.0f * bright + 0.5f * pw, sr);
            air2.set (Biquad::HighShelf, 10000.0f, 0.7f, 1.5f + 2.0f * bright + 2.0f * pw, sr);
        }
        void process (float* x, int n)
        {
            if (lastPow > 0.001f)
            {
                for (int i = 0; i < n; ++i)
                {
                    float y = ring.process (chest.process (boxy.process (body.process (warmth.process (hp.process (x[i]))))));
                    y = std::tanh (y * drive) / drive;   // unity small-signal gain, rounds off the peaks
                    x[i] = air2.process (air.process (presence.process (y)));
                }
                return;
            }
            for (int i = 0; i < n; ++i)
                x[i] = air2.process (air.process (presence.process (boxy.process (body.process (warmth.process (hp.process (x[i])))))));
        }
    };

    SingerVoice& allocVoice (const VoiceParams& p)
    {
        for (auto& v : voices) if (! v.isActive()) return v;
        SingerVoice* best = nullptr;
        for (auto& v : voices) if (v.isReleasing() && (best == nullptr || v.age < best->age)) best = &v;
        if (best == nullptr) for (auto& v : voices) if (best == nullptr || v.age < best->age) best = &v;
        // voice stealing: render the victim's next few ms with a fade-out into a tail buffer instead of
        // cutting it off (an instant cut was a click when many notes / the sustain pedal ran out of voices)
        {
            const int len = std::min (kTailLen, (int) (0.006f * sr));
            std::fill (stealL, stealL + len, 0.0f); std::fill (stealR, stealR + len, 0.0f);
            best->render (stealL, stealR, len, p, bend * p.bendRange, modWheel);
            for (int i = 0; i < len; ++i)
            {
                const float g = 1.0f - (float) (i + 1) / (float) len;
                const int k = (tailPos + i) % kTailLen;
                tailL[k] += stealL[i] * g; tailR[k] += stealR[i] * g;
            }
            tailLeft = std::max (tailLeft, len);
        }
        best->kill();
        return *best;
    }
    static constexpr int kTailLen = 2048;
    float tailL[kTailLen] {}, tailR[kTailLen] {}, stealL[kTailLen] {}, stealR[kTailLen] {};
    int tailPos = 0, tailLeft = 0;

    int findLoudest() const { for (int i = 0; i < MaxVoices; ++i) if (voices[i].isActive()) return i; return 0; }

    Syllable currentSyllable() const
    {
        if (auto* b = uiSyl.load()) return b->syl;
        if (lyrics && ! lyrics->empty()) return (*lyrics)[(size_t) (lastIndex % (int) lyrics->size())];
        Syllable s; s.vowel = V_A; s.cons = C_L; return s;
    }

    Syllable nextSyllable (const VoiceParams& p, int key)
    {
        if (p.phraseMode == PM_Talk || p.phraseMode == PM_Pad)
        {
            const BankSyl* b = nullptr;
            if (p.phraseMode == PM_Talk) { b = &babbler.next (p.lang, p.talkStyle, key, prevTalkKey, phraseStartFlag); phraseStartFlag = false; }
            else b = &phraseBank().pads[std::clamp (p.lang, 0, PL_Count - 1)][std::clamp (p.pad, 0, kNumPads - 1)];
            prevTalkKey = key;
            uiSyl.store (b);
            return b->syl;
        }
        uiSyl.store (nullptr);
        if (! lyrics || lyrics->empty()) { Syllable s; s.vowel = V_A; s.cons = C_L; s.romaji = "la"; return s; }
        const int nSyl = (int) lyrics->size();
        int idx = 0;
        if (p.lyricMode == 1) idx = 0;
        else if (p.lyricMode == 2) idx = (int) (rng.uni() * (float) nSyl) % nSyl;
        else { idx = lyricPos % nSyl; lyricPos = (lyricPos + 1) % nSyl; }
        lastIndex = idx;
        lyricIndex.store (idx);
        return (*lyrics)[(size_t) idx];
    }

    float sr = 48000;
    SingerVoice voices[MaxVoices];
    std::vector<Held> held;
    std::vector<int> sustained;
    bool sustain = false;
    float bend = 0, modWheel = 0;
    uint64_t ageCounter = 0;
    int lyricPos = 0, lastIndex = 0;
    Babbler babbler;
    bool phraseStartFlag = true;
    int prevTalkKey = -1;
    int64_t lastAllOffClock = -((int64_t) 1 << 40);
    int64_t idleSamples = 0, clock = 0, lastNoteOnClock = -100000;
    SingerVoice bassVoice;
    int bassKey = -1;
    int pendingRelease = 0;
    Syllable lastSyl; bool haveLastSyl = false;
    std::shared_ptr<const std::vector<Syllable>> lyrics;
    PostEq post[2];
    Rng rng;
};
} // namespace mint::voice
