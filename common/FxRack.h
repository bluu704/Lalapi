// Mintleaf Audio - effect rack shared by all plugins
#pragma once
#include "Params.h"
#include "dsp/Effects.h"

namespace mint
{
struct FxDefaults
{
    bool reverbOn = true, delayOn = false, chorusOn = false;
    float reverbMix = 0.22f, reverbSize = 0.55f, reverbDecay = 2.2f;
    int reverbType = 3;
    float delayMix = 0.2f;
};

class FxRack
{
public:
    enum Module { EQ = 1, COMP = 2, SAT = 4, CHORUS = 8, PHASER = 16, TREM = 32, DELAY = 64, REVERB = 128, ALL = 255 };

    using Defaults = FxDefaults;

    static juce::StringArray delayDivisions() { return { "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/1" }; }
    static float divisionBeats (int i)
    {
        static const float b[] = { 0.125f, 1.0f / 6.0f, 0.25f, 0.375f, 1.0f / 3.0f, 0.5f, 0.75f, 2.0f / 3.0f, 1.0f, 1.5f, 2.0f, 4.0f };
        return b[juce::jlimit (0, 11, i)];
    }
    static juce::StringArray reverbTypes() { return { "Room", "Chamber", "Plate", "Hall", "Cathedral" }; }

    static void addParams (params::Layout& l, int modules, const FxDefaults& d = FxDefaults())
    {
        using namespace params;
        if (modules & EQ)
        {
            addBool (l, "eq_on", "EQ On", false);
            addFloat (l, "eq_low", "EQ Low", -12, 12, 0, "dB", 1);
            addFloat (l, "eq_mid", "EQ Mid", -12, 12, 0, "dB", 1);
            addFloat (l, "eq_midf", "EQ Mid Freq", 200, 6000, 1200, "Hz", 0, 1200);
            addFloat (l, "eq_high", "EQ High", -12, 12, 0, "dB", 1);
        }
        if (modules & COMP)
        {
            addBool (l, "cmp_on", "Comp On", false);
            addFloat (l, "cmp_thr", "Comp Threshold", -40, 0, -16, "dB", 1);
            addFloat (l, "cmp_ratio", "Comp Ratio", 1, 10, 3, ":1", 1, 3);
            addFloat (l, "cmp_att", "Comp Attack", 0.5f, 80, 10, "ms", 1, 10);
            addFloat (l, "cmp_rel", "Comp Release", 20, 800, 150, "ms", 0, 150);
            addFloat (l, "cmp_mk", "Comp Makeup", 0, 18, 3, "dB", 1);
        }
        if (modules & SAT)
        {
            addBool (l, "sat_on", "Tape On", false);
            addFloat (l, "sat_drive", "Tape Drive", 0, 24, 6, "dB", 1);
            addFloat (l, "sat_tone", "Tape Tone", 2000, 20000, 12000, "Hz", 0, 8000);
            addFloat (l, "sat_mix", "Tape Mix", 0, 1, 1, "%");
        }
        if (modules & CHORUS)
        {
            addBool (l, "cho_on", "Chorus On", d.chorusOn);
            addFloat (l, "cho_rate", "Chorus Rate", 0.05f, 5, 0.6f, "Hz", 2, 0.8f);
            addFloat (l, "cho_depth", "Chorus Depth", 0, 1, 0.45f, "%");
            addFloat (l, "cho_mix", "Chorus Mix", 0, 1, 0.4f, "%");
        }
        if (modules & PHASER)
        {
            addBool (l, "pha_on", "Phaser On", false);
            addFloat (l, "pha_rate", "Phaser Rate", 0.02f, 5, 0.3f, "Hz", 2, 0.5f);
            addFloat (l, "pha_depth", "Phaser Depth", 0, 1, 0.6f, "%");
            addFloat (l, "pha_fb", "Phaser Feedback", -0.9f, 0.9f, 0.4f, "", 2);
            addFloat (l, "pha_mix", "Phaser Mix", 0, 1, 0.5f, "%");
        }
        if (modules & TREM)
        {
            addBool (l, "trm_on", "Tremolo On", false);
            addFloat (l, "trm_rate", "Tremolo Rate", 0.1f, 12, 4.5f, "Hz", 2, 3);
            addFloat (l, "trm_depth", "Tremolo Depth", 0, 1, 0.4f, "%");
            addBool (l, "trm_pan", "Tremolo Auto-Pan", true);
        }
        if (modules & DELAY)
        {
            addBool (l, "dly_on", "Delay On", d.delayOn);
            addBool (l, "dly_sync", "Delay Sync", true);
            addFloat (l, "dly_time", "Delay Time", 20, 2000, 380, "ms", 0, 400);
            addChoice (l, "dly_div", "Delay Division", delayDivisions(), 6);
            addFloat (l, "dly_fb", "Delay Feedback", 0, 0.95f, 0.35f, "%");
            addFloat (l, "dly_tone", "Delay Tone", 800, 16000, 5000, "Hz", 0, 4000);
            addBool (l, "dly_pp", "Delay Ping-Pong", true);
            addFloat (l, "dly_mix", "Delay Mix", 0, 1, d.delayMix, "%");
        }
        if (modules & REVERB)
        {
            addBool (l, "rev_on", "Reverb On", d.reverbOn);
            addChoice (l, "rev_type", "Reverb Type", reverbTypes(), d.reverbType);
            addFloat (l, "rev_size", "Reverb Size", 0, 1, d.reverbSize, "%");
            addFloat (l, "rev_decay", "Reverb Decay", 0.2f, 12, d.reverbDecay, "s", 2, 2.5f);
            addFloat (l, "rev_damp", "Reverb Damping", 1000, 18000, 6500, "Hz", 0, 6000);
            addFloat (l, "rev_pre", "Reverb Pre-Delay", 0, 200, 18, "ms", 0, 40);
            addFloat (l, "rev_width", "Reverb Width", 0, 1, 1, "%");
            addFloat (l, "rev_mix", "Reverb Mix", 0, 1, d.reverbMix, "%");
        }
    }

    void attach (juce::AudioProcessorValueTreeState& s, int modules)
    {
        mods = modules;
        auto b = [&s] (params::P& p, const char* id) { p.bind (s, id); };
        if (mods & EQ)     { b (eqOn, "eq_on"); b (eqLow, "eq_low"); b (eqMid, "eq_mid"); b (eqMidF, "eq_midf"); b (eqHigh, "eq_high"); }
        if (mods & COMP)   { b (cOn, "cmp_on"); b (cThr, "cmp_thr"); b (cRatio, "cmp_ratio"); b (cAtt, "cmp_att"); b (cRel, "cmp_rel"); b (cMk, "cmp_mk"); }
        if (mods & SAT)    { b (sOn, "sat_on"); b (sDrive, "sat_drive"); b (sTone, "sat_tone"); b (sMix, "sat_mix"); }
        if (mods & CHORUS) { b (chOn, "cho_on"); b (chRate, "cho_rate"); b (chDepth, "cho_depth"); b (chMix, "cho_mix"); }
        if (mods & PHASER) { b (phOn, "pha_on"); b (phRate, "pha_rate"); b (phDepth, "pha_depth"); b (phFb, "pha_fb"); b (phMix, "pha_mix"); }
        if (mods & TREM)   { b (tOn, "trm_on"); b (tRate, "trm_rate"); b (tDepth, "trm_depth"); b (tPan, "trm_pan"); }
        if (mods & DELAY)  { b (dOn, "dly_on"); b (dSync, "dly_sync"); b (dTime, "dly_time"); b (dDiv, "dly_div"); b (dFb, "dly_fb"); b (dTone, "dly_tone"); b (dPp, "dly_pp"); b (dMix, "dly_mix"); }
        if (mods & REVERB) { b (rOn, "rev_on"); b (rType, "rev_type"); b (rSize, "rev_size"); b (rDecay, "rev_decay"); b (rDamp, "rev_damp"); b (rPre, "rev_pre"); b (rWidth, "rev_width"); b (rMix, "rev_mix"); }
    }

    void prepare (double sampleRate, int maxBlock)
    {
        rvInit = rvMixInit = true;
        sr = (float) sampleRate;
        eq.prepare (sr); comp.prepare (sr); sat.prepare (sr); chorus.prepare (sr); phaser.prepare (sr);
        trem.prepare (sr); delay.prepare (sr); reverb.prepare (sr);
        tmp.setSize (2, maxBlock); wet.setSize (2, maxBlock);
        for (auto& f : fades) { f.setTime (20.0f, sr); f.reset (0); }
        firstBlock = true;
    }

    void reset() { delay.reset(); reverb.reset(); chorus.reset(); phaser.reset(); }

    // buffer must have 2 channels
    void process (juce::AudioBuffer<float>& buffer, int n, double bpm)
    {
        if (n > tmp.getNumSamples()) { tmp.setSize (2, n, false, false, true); wet.setSize (2, n, false, false, true); }
        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);

        if (mods & EQ)
            runModule (0, eqOn.on(), L, R, n, [&] (float* l, float* r) {
                eq.setParams (eqLow(), eqMid(), eqMidF(), eqHigh());
                eq.process (l, r, n);
            });
        if (mods & COMP)
            runModule (1, cOn.on(), L, R, n, [&] (float* l, float* r) {
                comp.setParams (cThr(), cRatio(), cAtt(), cRel(), cMk());
                comp.process (l, r, n);
            });
        if (mods & SAT)
            runModule (2, sOn.on(), L, R, n, [&] (float* l, float* r) {
                sat.setParams (sDrive(), sTone());
                sat.process (l, r, n, sMix());
            });
        if (mods & CHORUS)
            runModule (3, chOn.on(), L, R, n, [&] (float* l, float* r) {
                chorus.setParams (chRate(), chDepth());
                chorus.process (l, r, n, chMix());
            });
        if (mods & PHASER)
            runModule (4, phOn.on(), L, R, n, [&] (float* l, float* r) {
                phaser.setParams (phRate(), phDepth(), phFb());
                phaser.process (l, r, n, phMix());
            });
        if (mods & TREM)
            runModule (5, tOn.on(), L, R, n, [&] (float* l, float* r) {
                trem.setParams (tRate(), tDepth(), tPan.on());
                trem.process (l, r, n);
            });
        if (mods & DELAY)
            runModule (6, dOn.on(), L, R, n, [&] (float* l, float* r) {
                float ms = dTime();
                if (dSync.on() && bpm > 20.0) ms = (float) (60000.0 / bpm) * divisionBeats (dDiv.i());
                ms = juce::jlimit (5.0f, 2400.0f, ms);
                const bool pp = dPp.on();
                delay.setParams (ms, pp ? ms : ms * 1.03f, dFb(), dTone(), pp);
                delay.process (l, r, n, dMix());
            });
        if (mods & REVERB)
            runModule (7, rOn.on(), L, R, n, [&] (float* l, float* r) {
                static const float scale[] = { 0.42f, 0.65f, 0.58f, 1.0f, 1.55f };
                static const float diffs[] = { 0.70f, 0.80f, 0.95f, 0.80f, 0.85f };
                static const float modu[] = { 0.25f, 0.35f, 0.15f, 0.55f, 0.70f };
                const int t = juce::jlimit (0, 4, rType.i());
                // mix / width / type changes glide (they stepped the output: clicks when automated)
                const float k = rvInit ? 1.0f : 1.0f - std::exp (-(float) n / (0.03f * sr));
                rvInit = false;
                rvWidth += (rWidth() - rvWidth) * k; rvDiff += (diffs[t] - rvDiff) * k; rvMod += (modu[t] - rvMod) * k; rvScale += (scale[t] - rvScale) * k;
                reverb.setParams (rSize(), rDecay(), rDamp(), rPre(), rvWidth, 90.0f, rvDiff, rvMod, rvScale);
                float* wl = wet.getWritePointer (0);
                float* wr = wet.getWritePointer (1);
                reverb.process (l, r, wl, wr, n);
                const float m0 = rvMix, m1 = rvMix + (rMix() - rvMix) * (rvMixInit ? 1.0f : k);
                rvMixInit = false; rvMix = m1;
                for (int i = 0; i < n; ++i)
                {
                    const float m = m0 + (m1 - m0) * (float) (i + 1) / (float) n;
                    const float dry = 1.0f - 0.35f * m;
                    l[i] = l[i] * dry + wl[i] * m * 1.3f; r[i] = r[i] * dry + wr[i] * m * 1.3f;
                }
            });
        firstBlock = false;
    }

    float rvWidth = 1, rvDiff = 0.8f, rvMod = 0.3f, rvScale = 1, rvMix = 0; bool rvInit = true, rvMixInit = true;
    float compGainReduction() const { return comp.gainReductionDb; }

private:
    template <typename F>
    void runModule (int idx, bool on, float* L, float* R, int n, F&& fn)
    {
        auto& f = fades[idx];
        if (firstBlock) f.reset (on ? 1.0f : 0.0f);
        f.target = on ? 1.0f : 0.0f;
        if (f.cur < 1.0e-4f && ! on) { f.cur = 0; return; }
        if (f.cur > 0.9999f && on)
        {
            f.cur = 1.0f;
            fn (L, R);
            return;
        }
        float* tl = tmp.getWritePointer (0);
        float* tr = tmp.getWritePointer (1);
        std::copy (L, L + n, tl); std::copy (R, R + n, tr);
        fn (tl, tr);
        for (int i = 0; i < n; ++i)
        {
            const float a = f.next();
            L[i] += (tl[i] - L[i]) * a;
            R[i] += (tr[i] - R[i]) * a;
        }
    }

    int mods = 0;
    float sr = 48000;
    bool firstBlock = true;
    Smooth fades[8];
    juce::AudioBuffer<float> tmp, wet;

    Eq3 eq; Compressor comp; Saturator sat; Chorus chorus; Phaser phaser; Tremolo trem; StereoDelay delay; FdnReverb reverb;

    params::P eqOn, eqLow, eqMid, eqMidF, eqHigh;
    params::P cOn, cThr, cRatio, cAtt, cRel, cMk;
    params::P sOn, sDrive, sTone, sMix;
    params::P chOn, chRate, chDepth, chMix;
    params::P phOn, phRate, phDepth, phFb, phMix;
    params::P tOn, tRate, tDepth, tPan;
    params::P dOn, dSync, dTime, dDiv, dFb, dTone, dPp, dMix;
    params::P rOn, rType, rSize, rDecay, rDamp, rPre, rWidth, rMix;
};
} // namespace mint
