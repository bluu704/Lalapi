// Mintleaf Audio - converts tracked guitar audio into note events for a mono voice engine
#pragma once
#include "dsp/PitchTracker.h"
#include <vector>

namespace mint
{
class GuitarInput
{
public:
    struct Settings
    {
        float gateDb = -48.0f, sensitivity = 0.5f;
        int octave = 1, quantMode = 1, key = 0;
        float follow = 0.15f;
        bool retrigger = true;
    };

    void prepare (float sr) { tracker.prepare (sr); events.reserve (64); currentKey = -1; }
    void reset() { tracker.reset(); currentKey = -1; }

    // Engine must provide noteOn(int key, float vel) and noteOff(int key).
    // Returns the continuous target pitch (midi) or -1 when no note is active.
    template <typename OnFn, typename OffFn>
    float process (const float* mono, int n, const Settings& s, OnFn&& noteOn, OffFn&& noteOff)
    {
        tracker.setParams (s.gateDb, s.sensitivity);
        events.clear();
        tracker.process (mono, n, events);
        for (const auto& e : events)
        {
            const int key = juce_clampKey ((int) std::lround (shape (e.pitch, s)));
            switch (e.type)
            {
                case PitchTracker::Event::NoteOn:
                case PitchTracker::Event::Repluck:
                {
                    const int old = currentKey;
                    noteOn (key, e.velocity);
                    if (old >= 0 && old != key) noteOff (old);
                    currentKey = key;
                    break;
                }
                case PitchTracker::Event::PitchChange:
                    if (s.retrigger && currentKey >= 0 && key != currentKey)
                    {
                        const int old = currentKey;
                        noteOn (key, 0.7f);
                        noteOff (old);
                        currentKey = key;
                    }
                    break;
                case PitchTracker::Event::NoteOff:
                    if (currentKey >= 0) noteOff (currentKey);
                    currentKey = -1;
                    break;
            }
        }
        if (currentKey < 0) return -1.0f;
        return shape (tracker.currentPitch(), s);
    }

    float shape (float raw, const Settings& s) const
    {
        const float q = quantizePitch (raw, s.quantMode, s.key);
        const float p = s.quantMode == 0 ? raw : q + (raw - q) * s.follow;
        return p + 12.0f * (float) s.octave;
    }

    bool active() const { return currentKey >= 0; }
    float detectedPitch() const { return tracker.currentPitch(); }
    float inputLevel() const { return tracker.level(); }
    float confidence() const { return tracker.getConfidence(); }

private:
    static int juce_clampKey (int k) { return k < 0 ? 0 : (k > 127 ? 127 : k); }
    PitchTracker tracker;
    std::vector<PitchTracker::Event> events;
    int currentKey = -1;
};
} // namespace mint
