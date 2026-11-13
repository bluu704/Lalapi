// Mintleaf Audio - UTAU voicebank singer (TD-PSOLA) with built-in formant voice fallback
#pragma once
#include "UtauVoicebank.h"
#include "../voice/SingerEngine.h"

namespace mint::utau
{
struct UtauParams
{
    float formantSemis = 0.0f, consSpeed = 1.0f, glideMs = 30.0f;
    float vibDepth = 20.0f, vibRate = 5.5f, vibDelay = 300.0f;
    float attack = 8.0f, release = 150.0f, punch = 0.12f;
    float a4 = 440.0f, bendRange = 2.0f, transpose = 0.0f;
    int mode = 0;            // 0 mono (legato), 1 poly
    int lyricMode = 0;       // 0 sequence, 1 first only, 2 random
    float autoResetSec = 2.0f;
    int phraseMode = 0, talkStyle = 0, lang = 0, pad = 0;   // see voice/Phrase.h
};

//==============================================================================
class PsolaVoice
{
public:
    static constexpr int RingSize = 16384;

    void prepare (float sampleRate, uint32_t seed)
    {
        sr = sampleRate;
        acc.assign (RingSize, 0.0f);
        rng.seed (seed + 11);
        active = false;
    }

    bool isActive() const { return active; }
    bool isReleasing() const { return releasing; }
    int key = -1;
    uint64_t age = 0;
    float pan = 0;

    void start (const Sample* s, float pitch, float startPitch, float vel, const UtauParams& p)
    {
        smp = s;
        std::fill (acc.begin(), acc.end(), 0.0f);
        outClock = 0; readIdx = 0;
        srcPos = (double) s->playStart; dir = 1;
        curPitch = startPitch; targetPitch = pitch;
        velocity = vel;
        punchEnv = 1.0f; punchRise = 0.0f;
        env = 0; releasing = false; active = true;
        attackInc = 1.0f / std::max (1.0f, p.attack * 0.001f * sr);
        punchDecay = std::exp (-1.0f / (0.05f * sr));
        vibTime = 0; vibPhase = rng.uni();
        haveNext = false;
        nextSynth = 0;
    }

    void glideTo (float pitch) { targetPitch = pitch; }
    void release (float ms) { if (! active) return; releasing = true; relCoef = std::exp (-4.6f / std::max (1.0f, ms * 0.001f * sr)); }
    void kill() { active = false; key = -1; }
    float currentPitch() const { return curPitch; }

    void render (float* L, float* R, int n, const UtauParams& p, float bendSemis, float modWheel, float externalPitch)
    {
        if (! active || smp == nullptr) return;
        const auto& data = *smp->buf;
        const int dataLen = (int) data.size();
        const float srcPerOut = smp->sr / sr;
        const float formantRatio = std::pow (2.0f, p.formantSemis / 12.0f);
        const float glideCoef = p.glideMs <= 0.5f ? 0.0f : std::exp (-1.0f / (p.glideMs * 0.001f * sr / 32.0f));
        const float gainBase = smp->gain * (0.35f + 0.65f * velocity);
        const float panL = std::sqrt (0.5f * (1.0f - pan)), panR = std::sqrt (0.5f * (1.0f + pan));

        for (int i = 0; i < n; ++i)
        {
            if ((i & 31) == 0)
            {
                if (externalPitch >= 0.0f) targetPitch = externalPitch;
                curPitch = targetPitch + (curPitch - targetPitch) * glideCoef;
                const float dt = 32.0f / sr;
                vibTime += dt;
                const float fade = clampf ((vibTime * 1000.0f - p.vibDelay) / 300.0f, 0.0f, 1.0f);
                vibPhase += dt * p.vibRate; if (vibPhase > 1.0f) vibPhase -= 1.0f;
                const float vib = std::sin (kTwoPi * vibPhase) * (p.vibDepth + modWheel * 70.0f) * 0.01f * fade;
                f0 = midiToHz (curPitch + vib + bendSemis + p.transpose, p.a4);
            }

            // place grains just in time
            for (int guard = 0; guard < 8; ++guard)
            {
                if (! haveNext) prepareGrain (formantRatio, srcPerOut);
                if (outClock + 1.0 < nextSynth - (double) gL) break;
                placeGrain (data, dataLen);
                advance (srcPerOut, p);
                haveNext = false;
            }

            const float y = acc[(size_t) readIdx];
            acc[(size_t) readIdx] = 0.0f;
            readIdx = (readIdx + 1) & (RingSize - 1);
            outClock += 1.0;

            if (releasing) { env *= relCoef; if (env < 1.0e-4f) { active = false; key = -1; break; } }
            else if (env < 1.0f) env = std::min (1.0f, env + attackInc);

            punchRise += (1.0f - punchRise) * 0.0018f;
            const float shapedEnv = releasing ? env : env * env * (3.0f - 2.0f * env);
            const float out = y * shapedEnv * gainBase * (1.0f + p.punch * 0.9f * punchEnv * punchRise);
            punchEnv *= punchDecay;
            L[i] += out * panL; R[i] += out * panR;
        }
        age++;
    }

private:
    void prepareGrain (float formantRatio, float srcPerOut)
    {
        const int m = smp->nearestMark ((float) srcPos);
        if (m < 0) { gMark = (int) srcPos; gPsrc = 0.005f * smp->sr; gVoiced = false; }
        else { gMark = smp->marks[(size_t) m]; gPsrc = smp->periods[(size_t) m]; gVoiced = smp->voiced[(size_t) m] != 0; }
        gRate = formantRatio * srcPerOut;                       // source samples per output sample inside a grain
        gPout = gVoiced ? sr / std::max (40.0f, f0) : gPsrc / srcPerOut;
        // grains must overlap: when the pitch is lowered a lot the output period outgrows two source periods
        // and the plain window left silent gaps between pulses (a buzzy, "chopped" low voice)
        gL = (int) std::min (2000.0f, std::max ({ 8.0f, gPsrc / gRate, 0.62f * gPout }));
        if (nextSynth <= 0.0) nextSynth = outClock + (double) gL; // first grain starts now
        haveNext = true;
    }

    void placeGrain (const std::vector<float>& data, int dataLen)
    {
        const int centre = (int) std::lround (nextSynth);
        // constant loudness across pitch shifts: harmonic amplitude ~ 1/Pout, harmonic count ~ Pout
        const float norm = clampf (std::sqrt (gPout / (float) gL), 0.3f, 1.6f);
        const float invL = 1.0f / (float) gL;
        const int baseIdx = centre - (int) std::lround (outClock) + readIdx;
        for (int j = -gL; j <= gL; ++j)
        {
            const float w = 0.5f + 0.5f * std::cos (kPi * (float) j * invL);
            const float sp = (float) gMark + (float) j * gRate;
            const int si = (int) std::floor (sp);
            if (si < 0 || si + 1 >= dataLen) continue;
            const float fr = sp - (float) si;
            const float x = data[(size_t) si] + (data[(size_t) si + 1] - data[(size_t) si]) * fr;
            acc[(size_t) ((baseIdx + j) & (RingSize - 1))] += w * x * norm;
        }
    }

    void advance (float srcPerOut, const UtauParams& p)
    {
        nextSynth += (double) gPout;
        const double step = (double) gPout * (double) srcPerOut;
        if (srcPos < (double) smp->consEnd && dir > 0)
            srcPos += step * (double) clampf (p.consSpeed, 0.3f, 3.0f);
        else
        {
            srcPos += step * (double) dir;
            if (dir > 0 && srcPos > (double) smp->loopEnd) dir = -1;
            else if (dir < 0 && srcPos < (double) smp->loopStart) dir = 1;
        }
    }

    float sr = 48000;
    const Sample* smp = nullptr;
    std::vector<float> acc;
    int readIdx = 0;
    double outClock = 0, nextSynth = 0, srcPos = 0;
    int dir = 1;
    bool active = false, releasing = false, haveNext = false;
    float punchEnv = 0, punchDecay = 0.9995f, punchRise = 0;
    float env = 0, attackInc = 0.01f, relCoef = 0.999f, velocity = 1;
    float curPitch = 60, targetPitch = 60, f0 = 261.6f, vibTime = 0, vibPhase = 0;
    int gMark = 0, gL = 64; float gPsrc = 100, gRate = 1, gPout = 100; bool gVoiced = false;
    Rng rng;
};

//==============================================================================
class UtauEngine
{
public:
    static constexpr int MaxVoices = 6;

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < MaxVoices; ++i) voices[i].prepare (sr, (uint32_t) i);
        singer.prepare (sr);
        held.clear(); held.reserve (128);
        idle = 1 << 30;
        dcL.setFreq (20.0f, sr); dcR.setFreq (20.0f, sr);
    }

    // returns the previous bank so the caller can free it off the audio thread
    std::shared_ptr<const Voicebank> setVoicebank (std::shared_ptr<const Voicebank> v)
    {
        for (auto& vc : voices) vc.kill();
        lastAlias.store (nullptr);
        auto old = std::move (vb);
        vb = std::move (v);
        return old;
    }
    bool hasVoicebank() const { return vb != nullptr; }
    void setLyrics (std::shared_ptr<const std::vector<voice::Syllable>> l) { lyrics = l; singer.setLyrics (l); }
    void resetLyrics() { lyricPos = 0; lyricIndex.store (0); babbler.reset(); phraseStart = true; prevKey = -1; singer.resetLyrics(); }

    voice::VoiceParams singerParams (const UtauParams& p) const
    {
        voice::VoiceParams v;
        v.size = 1.06f * std::pow (2.0f, p.formantSemis / 24.0f);
        v.tension = 0.55f; v.breath = 0.22f; v.bright = 0.25f;
        v.consLen = clampf (1.0f / std::max (0.3f, p.consSpeed), 0.3f, 1.5f);
        v.glideMs = p.glideMs; v.vibDepth = p.vibDepth; v.vibRate = p.vibRate; v.vibDelay = p.vibDelay;
        v.attack = p.attack; v.release = p.release; v.punch = p.punch; v.bounce = 0.4f; v.body = 0.6f; v.vowelBlend = 0.35f; v.mode = p.mode == 1 ? 0 : 2; v.a4 = p.a4; v.bendRange = p.bendRange;
        v.transpose = p.transpose; v.lyricMode = p.lyricMode; v.autoResetSec = p.autoResetSec;
        v.gapHold = 0.12f; v.phraseMode = p.phraseMode; v.talkStyle = p.talkStyle; v.lang = p.lang; v.pad = p.pad;
        return v;
    }

    void noteOn (int key, float vel, const UtauParams& p)
    {
        if (! vb) { singer.noteOn (key, vel, singerParams (p)); return; }
        key = std::clamp (key, 0, 127);
        phraseStart = held.empty() && idle > (int64_t) (0.3f * sr);
        pendingRel = 0;
        ++keyCount[key];
        held.erase (std::remove (held.begin(), held.end(), key), held.end());
        held.push_back (key);
        if (p.autoResetSec > 0 && idle > (int64_t) (p.autoResetSec * sr)) lyricPos = 0;
        idle = 0;

        const auto& syl = nextSyllable (p, key);
        const Sample* s = vb->find (syl.kana, syl.romaji);
        if (s == nullptr) s = vb->find (voice::syllableKanaForVowel (syl.vowel), "a");
        if (s == nullptr) s = vb->samples.empty() ? nullptr : &vb->samples.front();
        if (s == nullptr) return;
        lastAlias = s;

        float startPitch = (float) key;
        if (p.mode == 0)
        {
            for (auto& v : voices)
                if (v.isActive() && ! v.isReleasing())
                {
                    if (p.glideMs > 0.5f) startPitch = v.currentPitch();
                    v.release (std::max (25.0f, s->overlapMs > 0 ? std::min (80.0f, s->overlapMs) : 35.0f));
                }
        }
        auto& v = alloc (p);
        v.key = key;
        v.pan = p.mode == 1 ? clampf ((float) (key - 60) / 30.0f, -0.6f, 0.6f) : 0.0f;
        v.start (s, (float) key, startPitch, vel, p);
        v.age = ++ageCounter;
    }

    void noteOff (int key, const UtauParams& p)
    {
        if (! vb) { singer.noteOff (key, singerParams (p)); return; }
        key = std::clamp (key, 0, 127);
        if (keyCount[key] > 1) { --keyCount[key]; return; }
        keyCount[key] = 0;
        held.erase (std::remove (held.begin(), held.end(), key), held.end());
        for (auto& v : voices)
        {
            if (! v.isActive() || v.isReleasing() || v.key != key) continue;
            if (p.mode == 0 && ! held.empty()) { v.glideTo ((float) held.back()); v.key = held.back(); }
            else if (p.mode == 0) { pendingRel = (int) (0.12f * sr); relMs = p.release; }   // bridge short gaps (guitar plucks)
            else v.release (p.release);
        }
    }

    void allNotesOff() { std::fill (std::begin (keyCount), std::end (keyCount), 0); held.clear(); for (auto& v : voices) v.release (60.0f); singer.allNotesOff(); }
    void setPitchBend (float b) { bend = b; singer.setPitchBend (b); }
    void setModWheel (float m) { mod = m; singer.setModWheel (m); }

    void render (float* L, float* R, int n, const UtauParams& p, float externalPitch)
    {
        if (! vb)
        {
            singer.render (L, R, n, singerParams (p), externalPitch);
            lyricIndex.store (singer.lyricIndex.load());
            uiSyl.store (singer.uiSyl.load());
            uiActive.store (singer.uiActive.load());
            uiPitch.store (singer.uiPitch.load());
            return;
        }
        if (pendingRel > 0 && (pendingRel -= n) <= 0)
        {
            pendingRel = 0;
            if (held.empty()) for (auto& v : voices) if (v.isActive() && ! v.isReleasing()) v.release (relMs);
        }
        bool any = false;
        if (tailLeft > 0)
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
        PsolaVoice* newest = nullptr;
        for (auto& v : voices)
        {
            if (! v.isActive()) continue;
            any = true;
            const bool isNewest = ! v.isReleasing() && (newest == nullptr || v.age > newest->age);
            if (isNewest) newest = &v;
        }
        for (auto& v : voices)
            if (v.isActive())
                v.render (L, R, n, p, bend * p.bendRange, mod, (&v == newest && p.mode == 0) ? externalPitch : -1.0f);
        for (int i = 0; i < n; ++i) { L[i] = dcL.process (L[i]); R[i] = dcR.process (R[i]); }
        if (! any) idle += n;
        uiActive.store (any);
        if (newest) uiPitch.store (newest->currentPitch());
    }

    juce::String currentAlias() const { const auto* a = lastAlias.load(); return a ? a->alias : juce::String(); }

    std::atomic<int> lyricIndex { 0 };
    std::atomic<const voice::BankSyl*> uiSyl { nullptr };
    std::atomic<bool> uiActive { false };
    std::atomic<float> uiPitch { 60 };
    voice::SingerEngine singer;

private:
    PsolaVoice& alloc (const UtauParams& p)
    {
        for (auto& v : voices) if (! v.isActive()) return v;
        PsolaVoice* best = nullptr;
        for (auto& v : voices) if (v.isReleasing() && (best == nullptr || v.age < best->age)) best = &v;
        if (! best) for (auto& v : voices) if (best == nullptr || v.age < best->age) best = &v;
        // steal with a short fade-out tail instead of an instant cut (click)
        const int len = std::min (kTailLen, (int) (0.006f * sr));
        std::fill (stealL, stealL + len, 0.0f); std::fill (stealR, stealR + len, 0.0f);
        best->render (stealL, stealR, len, p, bend * p.bendRange, mod, -1.0f);
        for (int i = 0; i < len; ++i)
        {
            const float g = 1.0f - (float) (i + 1) / (float) len;
            const int k = (tailPos + i) % kTailLen;
            tailL[k] += stealL[i] * g; tailR[k] += stealR[i] * g;
        }
        tailLeft = std::max (tailLeft, len);
        best->kill();
        return *best;
    }
    static constexpr int kTailLen = 2048;
    float tailL[kTailLen] {}, tailR[kTailLen] {}, stealL[kTailLen] {}, stealR[kTailLen] {};
    int tailPos = 0, tailLeft = 0;

    const voice::Syllable& nextSyllable (const UtauParams& p, int key)
    {
        if (p.phraseMode == voice::PM_Talk || p.phraseMode == voice::PM_Pad)
        {
            const voice::BankSyl* b = p.phraseMode == voice::PM_Talk
                ? &babbler.next (p.lang, p.talkStyle, key, prevKey, phraseStart)
                : &voice::phraseBank().pads[std::clamp (p.lang, 0, voice::PL_Count - 1)][std::clamp (p.pad, 0, voice::kNumPads - 1)];
            phraseStart = false; prevKey = key;
            uiSyl.store (b);
            return b->syl;
        }
        uiSyl.store (nullptr);
        static const voice::Syllable def = [] { voice::Syllable d; d.kana = "ら"; d.romaji = "ra"; d.cons = voice::C_R; d.vowel = voice::V_A; return d; }();
        if (! lyrics || lyrics->empty()) return def;
        const int n = (int) lyrics->size();
        int idx = 0;
        if (p.lyricMode == 1) idx = 0;
        else if (p.lyricMode == 2) idx = (int) (rng.uni() * (float) n) % n;
        else { idx = lyricPos % n; lyricPos = (lyricPos + 1) % n; }
        lyricIndex.store (idx);
        return (*lyrics)[(size_t) idx];
    }

    float sr = 48000;
    PsolaVoice voices[MaxVoices];
    std::shared_ptr<const Voicebank> vb;
    std::shared_ptr<const std::vector<voice::Syllable>> lyrics;
    std::vector<int> held;
    int keyCount[128] = {};
    int pendingRel = 0; float relMs = 150.0f;
    int lyricPos = 0;
    voice::Babbler babbler;
    bool phraseStart = true;
    int prevKey = -1;
    int64_t idle = 0;
    uint64_t ageCounter = 0;
    float bend = 0, mod = 0;
    std::atomic<const Sample*> lastAlias { nullptr };
    DCBlock dcL, dcR;
    Rng rng;
};
} // namespace mint::utau
