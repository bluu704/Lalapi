// Mintleaf Audio - monophonic guitar pitch / onset tracker (YIN on a decimated signal)
#pragma once
#include "DspCore.h"

namespace mint
{
class PitchTracker
{
public:
    struct Event
    {
        enum Type { NoteOn, NoteOff, PitchChange, Repluck };
        Type type;
        float pitch;     // midi (float)
        float velocity;
        int sampleOffset;
    };

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        dec = std::max (1, (int) std::lround (sr / 11025.0f));
        srd = sr / (float) dec;
        hop = std::max (8, (int) (srd * 0.0035f));
        win = (int) (srd * 0.020f);
        maxLag = (int) (srd / 65.0f);
        minLag = std::max (2, (int) (srd / 1400.0f));
        ring.assign ((size_t) 4096, 0.0f);
        ringMask = 4095; ringW = 0;
        frame.assign ((size_t) (win + maxLag + 4), 0.0f);
        diff.assign ((size_t) maxLag + 2, 0.0f);
        hp.set (Biquad::HighPass, 70.0f, 0.707f, 0, sr);
        lp1.set (Biquad::LowPass, 1100.0f, 0.707f, 0, sr);
        lp2.set (Biquad::LowPass, 1100.0f, 0.707f, 0, sr);
        envAtt = std::exp (-1.0f / (0.0007f * sr));
        envRel = std::exp (-1.0f / (0.060f * sr));
        histLen = (int) (0.012f * sr);
        envHist.assign ((size_t) histLen + 1, 0.0f); histPos = 0;
        reset();
    }

    void reset()
    {
        env = 0; gate = false; pending = false; decCount = 0; hopCount = 0;
        pitch = 60; notePitch = 60; confidence = 0; belowCount = 0; changeCount = 0; sinceOnset = 1 << 30;
        std::fill (ring.begin(), ring.end(), 0.0f);
        std::fill (envHist.begin(), envHist.end(), 0.0f);
    }

    // gateDb: open threshold, sensitivity 0..1 (re-pluck detection)
    void setParams (float gateDb, float sensitivity) { gateOn = dbToGain (gateDb); sens = clampf (sensitivity, 0, 1); }

    // Process mono input; events are appended to 'events'
    template <typename Vec>
    void process (const float* in, int n, Vec& events)
    {
        const float repluckRatio = 2.4f - 1.3f * sens;
        const float gateOff = gateOn * 0.45f;
        for (int i = 0; i < n; ++i)
        {
            const float x = hp.process (in[i]);
            const float a = std::abs (x);
            env = a > env ? a + (env - a) * envAtt : a + (env - a) * envRel;
            const float old = envHist[(size_t) histPos];
            envHist[(size_t) histPos] = env;
            histPos = (histPos + 1) % (histLen + 1);
            ++sinceOnset;

            // decimate the low-passed signal for YIN
            const float y = lp2.process (lp1.process (x));
            if (++decCount >= dec)
            {
                decCount = 0;
                ring[(size_t) ringW] = y; ringW = (ringW + 1) & ringMask;
                if (++hopCount >= hop) { hopCount = 0; analyse(); fresh = true; }
            }

            if (! gate)
            {
                if (env > gateOn && ! pending) { pending = true; pendingAge = 0; peak = env; }
                if (pending)
                {
                    peak = std::max (peak, env);
                    ++pendingAge;
                    if (fresh && confidence > 0.82f && (stable || pendingAge > (int) (0.05f * sr)))
                    {
                        gate = true; pending = false; notePitch = pitch; sinceOnset = 0; belowCount = 0;
                        events.push_back ({ Event::NoteOn, pitch, velocityFromPeak(), i });
                    }
                    else if (pendingAge > (int) (0.09f * sr) || env < gateOff) pending = false;
                }
            }
            else
            {
                // note off after level stays low
                if (env < gateOff) { if (++belowCount > (int) (0.035f * sr)) { gate = false; events.push_back ({ Event::NoteOff, notePitch, 0.0f, i }); } }
                else belowCount = 0;

                // re-pluck: sharp rise of the envelope
                if (gate && sinceOnset > (int) (0.07f * sr) && env > gateOn && env > old * repluckRatio && ! repluckPending)
                { repluckPending = true; pendingAge = 0; peak = env; }
                if (repluckPending)
                {
                    peak = std::max (peak, env);
                    if (++pendingAge > (int) (0.008f * sr) && fresh && confidence > 0.75f && (stable || pendingAge > (int) (0.05f * sr)))
                    {
                        repluckPending = false; notePitch = pitch; sinceOnset = 0; changeCount = 0;
                        events.push_back ({ Event::Repluck, pitch, velocityFromPeak(), i });
                    }
                    else if (pendingAge > (int) (0.08f * sr)) repluckPending = false;
                }

                // legato pitch change (hammer-on / slide)
                if (gate && fresh && confidence > 0.8f && ! repluckPending)
                {
                    if (std::abs (pitch - notePitch) > 0.7f) { if (++changeCount >= 3) { notePitch = pitch; changeCount = 0; events.push_back ({ Event::PitchChange, pitch, 0.0f, i }); } }
                    else changeCount = 0;
                }
            }
            fresh = false;
        }
    }

    bool isGateOpen() const { return gate; }
    float currentPitch() const { return pitch; }     // continuous (smoothed) midi pitch
    float currentNote() const { return notePitch; }
    float level() const { return env; }
    float getConfidence() const { return confidence; }

private:
    float velocityFromPeak() const { return clampf (0.35f + 0.65f * (gainToDb (peak) + 40.0f) / 34.0f, 0.2f, 1.0f); }

    void analyse()
    {
        const int len = win + maxLag;
        for (int i = 0; i < len; ++i) frame[(size_t) i] = ring[(size_t) ((ringW - len + i) & ringMask)];
        // energy check
        float e = 0; for (int i = 0; i < win; ++i) e += frame[(size_t) i] * frame[(size_t) i];
        if (e < 1.0e-9f) { confidence = 0; return; }

        diff[0] = 1.0f;
        float running = 0;
        int best = -1;
        const float thr = 0.14f;
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            float d = 0;
            const float* a = frame.data();
            const float* b = frame.data() + tau;
            for (int j = 0; j < win; ++j) { const float v = a[j] - b[j]; d += v * v; }
            running += d;
            diff[(size_t) tau] = running > 0 ? d * (float) tau / running : 1.0f;
        }
        for (int tau = minLag; tau < maxLag; ++tau)
            if (diff[(size_t) tau] < thr)
            {
                while (tau + 1 < maxLag && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
                best = tau; break;
            }
        if (best < 0)
        {
            // fallback: global minimum with low confidence
            float m = 1e9f;
            for (int tau = minLag; tau < maxLag; ++tau) if (diff[(size_t) tau] < m) { m = diff[(size_t) tau]; best = tau; }
            confidence = clampf (1.0f - m, 0, 1) * 0.7f;
        }
        else confidence = clampf (1.0f - diff[(size_t) best], 0, 1);

        float t = (float) best;
        if (best > 1 && best < maxLag)
        {
            const float s0 = diff[(size_t) best - 1], s1 = diff[(size_t) best], s2 = diff[(size_t) best + 1];
            const float den = s0 - 2 * s1 + s2;
            if (std::abs (den) > 1e-9f) t += 0.5f * (s0 - s2) / den;
        }
        const float hz = srd / t;
        if (hz < 60.0f || hz > 1500.0f) { confidence *= 0.5f; return; }
        const float m = hzToMidi (hz);
        if (confidence > 0.6f)
        {
            // suppress single-frame octave jumps
            if (gate && std::abs (m - pitch) > 10.0f && ++octaveCount < 3) return;
            octaveCount = 0;
            stable = std::abs (m - lastRaw) < 0.35f;
            lastRaw = m;
            pitch = (gate && std::abs (m - pitch) < 0.8f) ? pitch + (m - pitch) * 0.6f : m;
        }
    }

    float sr = 48000, srd = 12000;
    int dec = 4, hop = 48, win = 240, maxLag = 180, minLag = 8;
    std::vector<float> ring, frame, diff, envHist;
    int ringMask = 4095, ringW = 0, decCount = 0, hopCount = 0, histLen = 500, histPos = 0;
    Biquad hp, lp1, lp2;
    float env = 0, envAtt = 0.9f, envRel = 0.999f, gateOn = 0.004f, sens = 0.5f, peak = 0;
    bool gate = false, pending = false, repluckPending = false, fresh = false;
    int pendingAge = 0, belowCount = 0, changeCount = 0, octaveCount = 0, sinceOnset = 0;
    float pitch = 60, notePitch = 60, confidence = 0, lastRaw = 0;
    bool stable = false;
};

// Snap a midi pitch to a scale. mode: 0 off, 1 chromatic, 2 major, 3 minor, 4 major pentatonic, 5 minor pentatonic
inline float quantizePitch (float midi, int mode, int key)
{
    if (mode <= 0) return midi;
    static const int scales[6][12] = {
        { 1,1,1,1,1,1,1,1,1,1,1,1 }, { 1,1,1,1,1,1,1,1,1,1,1,1 },
        { 1,0,1,0,1,1,0,1,0,1,0,1 }, { 1,0,1,1,0,1,0,1,1,0,1,0 },
        { 1,0,1,0,1,0,0,1,0,1,0,0 }, { 1,0,0,1,0,1,0,1,0,0,1,0 } };
    const int m = std::min (mode, 5);
    const int base = (int) std::lround (midi);
    int bestN = base; float bestD = 1e9f;
    for (int d = -6; d <= 6; ++d)
    {
        const int nn = base + d;
        const int deg = ((nn - key) % 12 + 12) % 12;
        if (! scales[m][deg]) continue;
        const float dist = std::abs ((float) nn - midi);
        if (dist < bestD) { bestD = dist; bestN = nn; }
    }
    return (float) bestN;
}
} // namespace mint
