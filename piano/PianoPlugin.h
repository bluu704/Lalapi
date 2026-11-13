// Mintleaf Audio - Nocturne Piano
#pragma once
#include <juce_dsp/juce_dsp.h>
#include "../common/MintProcessor.h"
#include "../common/FxRack.h"
#include "PianoEngine.h"

class PianoProcessor : public mint::MintProcessor
{
public:
    static constexpr int fxModules = mint::FxRack::ALL;

    PianoProcessor();
    ~PianoProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 8.0; }


    mint::piano::PianoEngine engine;
    std::atomic<bool> uiSustain { false };

private:
    static mint::params::Layout createLayout();
    void readParams();

    mint::piano::PianoParams pp;
    mint::piano::SampleBank sampleBank;
    mint::FxRack fx;
    mint::piano::ModalBody body;
    juce::AudioBuffer<float> wetBuf;
    mint::FdnReverb resonance;
    mint::Biquad voicing[2][4];
    mint::Biquad sideLow, resHp[2];   // fixed tonal balance (low tidy-up, presence, air)
    juce::AudioBuffer<float> dryBuf, resBuf;
    mint::Smooth outGain, bodyMix, resMix, pedalSm;
    double sr = 48000;
    int loadedModel = -1;
    bool soft = false;

    struct Ptrs
    {
        mint::params::P model, tone, hard, dyn, vel, decay, rel, detune, stretch, hnoise, mech, body, reson, width, audience, tune, transpose, out;
    } p;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoProcessor)
};
