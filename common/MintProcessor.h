// Mintleaf Audio - base AudioProcessor shared by all plugins
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PresetManager.h"
#include "Params.h"

namespace mint
{
class MintProcessor : public juce::AudioProcessor
{
public:
    MintProcessor (const BusesProperties& buses, params::Layout layout, const juce::String& pluginName,
                   bool wantsMidi, bool isSynth)
        : juce::AudioProcessor (buses),
          apvts (*this, &undoManager, "STATE", std::move (layout)),
          name (pluginName), midiIn (wantsMidi), synth (isSynth)
    {
    }

    // Call at end of derived constructor
    void initPresets (std::vector<FactoryPreset> factory, juce::StringArray localProps = {})
    {
        presets = std::make_unique<PresetManager> (apvts, name, std::move (factory), localProps);
    }

    //==========================================================================
    const juce::String getName() const override { return name; }
    bool acceptsMidi() const override { return midiIn; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presets ? presets->getCurrentName() : juce::String(); }
    void changeProgramName (int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        const auto out = layouts.getMainOutputChannelSet();
        if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
        if (! synth)
        {
            const auto in = layouts.getMainInputChannelSet();
            if (in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono()) return false;
        }
        return true;
    }

    void getStateInformation (juce::MemoryBlock& dest) override
    {
        auto st = apvts.copyState();
        if (presets) st.setProperty ("presetName", presets->getCurrentName(), nullptr);
        if (auto xml = st.createXml()) copyXmlToBinary (*xml, dest);
    }

    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (apvts.state.getType()))
            {
                auto st = juce::ValueTree::fromXml (*xml);
                apvts.replaceState (st);
                const auto pn = st["presetName"].toString();
                juce::MessageManager::callAsync ([safe = juce::WeakReference<MintProcessor> (this), pn] {
                    if (auto* p = safe.get()) if (p->presets) p->presets->setCurrentNameFromState (pn);
                });
                stateRestored();
            }
    }

    virtual void stateRestored() {}

    //==========================================================================
    // Mono tracks: hosts may give a 1-channel buffer. Process in a stereo scratch buffer and fold down
    // (the processors write L and R; without this they stayed silent on mono tracks).
    void prepareMonoScratch (int maxBlock) { monoScratch.setSize (2, std::max (1, maxBlock), false, false, true); }
    bool processMonoViaStereo (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
    {
        if (buffer.getNumChannels() >= 2) return false;
        const int n = buffer.getNumSamples();
        if (monoScratch.getNumSamples() < n) monoScratch.setSize (2, n, false, false, true);
        juce::AudioBuffer<float> st (monoScratch.getArrayOfWritePointers(), 2, n);
        if (buffer.getNumChannels() == 1) { st.copyFrom (0, 0, buffer, 0, 0, n); st.copyFrom (1, 0, buffer, 0, 0, n); }
        else st.clear();
        processBlock (st, midi);
        if (buffer.getNumChannels() == 1)
        {
            buffer.copyFrom (0, 0, st, 0, 0, n);
            buffer.addFrom (0, 0, st, 1, 0, n);
            buffer.applyGain (0, 0, n, 0.5f);
        }
        return true;
    }
    juce::AudioBuffer<float> monoScratch;

    // Output DC blocker (12 Hz): inaudible, keeps any offset (input DC, dense low clusters) off the output
    void prepareOutputDc (double sampleRate)
    {
        for (auto& d : outDc) { d.x1 = d.y1 = 0.0f; d.r = std::exp (-6.2831853f * 12.0f / (float) sampleRate); }
    }
    void blockOutputDc (juce::AudioBuffer<float>& b, int n)
    {
        for (int c = 0; c < std::min (2, b.getNumChannels()); ++c)
        {
            auto* d = b.getWritePointer (c);
            auto& f = outDc[c];
            for (int i = 0; i < n; ++i) { const float y = d[i] - f.x1 + f.r * f.y1; f.x1 = d[i]; f.y1 = std::abs (y) < 1e-20f ? 0.0f : y; d[i] = y; }
        }
    }
    struct OutDc { float x1 = 0, y1 = 0, r = 0.9984f; } outDc[2];

    // Output metering (peak, read by UI)
    void updateMeters (const juce::AudioBuffer<float>& b, int n)
    {
        float pl = b.getMagnitude (0, 0, n);
        float pr = b.getNumChannels() > 1 ? b.getMagnitude (1, 0, n) : pl;
        meterL.store (std::max (pl, meterL.load() * 0.0f + pl));
        meterR.store (pr);
        peakHoldL = std::max (peakHoldL.load(), pl);
        peakHoldR = std::max (peakHoldR.load(), pr);
    }

    double hostBpm() const
    {
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto bpm = pos->getBpm()) return *bpm;
        return 120.0;
    }

    bool hostIsPlaying() const
    {
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition()) return pos->getIsPlaying();
        return false;
    }

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    std::unique_ptr<PresetManager> presets;
    juce::MidiKeyboardState keyboardState;
    std::atomic<float> meterL { 0 }, meterR { 0 }, peakHoldL { 0 }, peakHoldR { 0 };

protected:
    juce::String name;
    bool midiIn = true, synth = true;

private:
    JUCE_DECLARE_WEAK_REFERENCEABLE (MintProcessor)
};
} // namespace mint
