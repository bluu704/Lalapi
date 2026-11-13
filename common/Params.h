// Mintleaf Audio - parameter helpers
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace mint::params
{
using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

inline juce::String formatValue (float v, const juce::String& unit, int decimals)
{
    if (unit == "%")  return juce::String (juce::roundToInt (v * 100.0f)) + " %";
    if (unit == "ms" && v >= 1000.0f) return juce::String (v / 1000.0f, 2) + " s";
    if (unit == "Hz" && v >= 1000.0f) return juce::String (v / 1000.0f, 2) + " kHz";
    if (unit == "st") return (v > 0 ? "+" : "") + juce::String (v, decimals) + " st";
    if (unit == "dB") return (v > 0.005f ? "+" : "") + juce::String (v, decimals) + " dB";
    if (unit == ":1") return juce::String (v, decimals) + ":1";
    if (unit == "oct") return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " oct";
    return juce::String (v, decimals) + (unit.isEmpty() ? juce::String() : " " + unit);
}

// skew < 0 means "use centre value -skew" for skew calculation
inline void addFloat (Layout& l, const juce::String& id, const juce::String& name, float min, float max, float def,
                      const juce::String& unit = {}, int decimals = 1, float centre = 0.0f, float step = 0.0f)
{
    juce::NormalisableRange<float> r (min, max, step);
    if (centre > min && centre < max) r.setSkewForCentre (centre);
    auto attr = juce::AudioParameterFloatAttributes()
                    .withLabel (unit)
                    .withStringFromValueFunction ([unit, decimals] (float v, int) { return formatValue (v, unit, decimals); });
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def, attr));
}

inline void addInt (Layout& l, const juce::String& id, const juce::String& name, int min, int max, int def, const juce::String& unit = {})
{
    auto attr = juce::AudioParameterIntAttributes().withStringFromValueFunction ([unit] (int v, int) {
        return formatValue ((float) v, unit, 0);
    });
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, name, min, max, def, attr));
}

inline void addBool (Layout& l, const juce::String& id, const juce::String& name, bool def)
{
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
}

inline void addChoice (Layout& l, const juce::String& id, const juce::String& name, const juce::StringArray& choices, int def)
{
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, choices, def));
}

// Cached raw parameter pointer for audio-thread reads
struct P
{
    std::atomic<float>* ptr = nullptr;
    void bind (juce::AudioProcessorValueTreeState& s, const juce::String& id)
    {
        ptr = s.getRawParameterValue (id);
        jassert (ptr != nullptr);
    }
    float operator()() const { return ptr ? ptr->load (std::memory_order_relaxed) : 0.0f; }
    bool on() const { return (*this)() > 0.5f; }
    int i() const { return (int) std::lround ((*this)()); }
};
} // namespace mint::params
