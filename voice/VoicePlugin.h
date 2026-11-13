// Mintleaf Audio - LALAPI Voice (MIDI singer) / LALAPI Guitar (guitar-to-voice)
#pragma once
#include "../common/MintProcessor.h"
#include "../common/FxRack.h"
#include "../common/GuitarInput.h"
#include "../common/PhraseControl.h"
#include "SingerEngine.h"

#ifndef MINT_GUITAR
 #define MINT_GUITAR 0
#endif

class VoiceProcessor : public mint::MintProcessor, private juce::ValueTree::Listener,
                       private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    static constexpr bool isGuitar = MINT_GUITAR != 0;
    static constexpr int fxModules = mint::FxRack::EQ | mint::FxRack::COMP | mint::FxRack::CHORUS | mint::FxRack::DELAY;   // no reverb: add your own in the host
    static const char* defaultLyrics() { return "la la la la la la la la pi pi pi pi pi pi pi pi"; }

    VoiceProcessor();
    ~VoiceProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    void stateRestored() override { updateLyrics(); }

    juce::String getLyrics() const { return apvts.state.getProperty ("lyrics", defaultLyrics()).toString(); }
    void setLyrics (const juce::String& s) { apvts.state.setProperty ("lyrics", s, nullptr); }
    std::shared_ptr<const std::vector<mint::voice::Syllable>> currentLyrics() const { return uiLyrics; }
    void requestLyricReset() { lyricResetRequest.store (true); }

    mint::voice::SingerEngine engine;
    std::atomic<float> uiInputLevel { 0 }, uiDetected { -1 }, uiConfidence { 0 };

private:
    static mint::params::Layout createLayout();
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { updateLyrics(); }
    void updateLyrics();
    void readParams();
    void smoothToneParams (int n);
    mint::voice::VoiceParams vs; bool smoothInit = true;
    void handleMidi (const juce::MidiMessage&);

    mint::voice::VoiceParams vp;
public:
    mint::PhraseControl phrase;
private:
    mint::FxRack fx;
    mint::GuitarInput guitar;
    mint::GuitarInput::Settings gs;
    juce::AudioBuffer<float> monoIn;
    mint::Smooth outGain, dryGain, wetGain;

    juce::SpinLock lyricLock;
    std::shared_ptr<const std::vector<mint::voice::Syllable>> pendingLyrics, uiLyrics;
    std::vector<std::shared_ptr<const std::vector<mint::voice::Syllable>>> keepAlive;
    std::atomic<bool> lyricResetRequest { false };
    bool wasPlaying = false;

    struct Ptrs
    {
        mint::params::P size, tone, body, blend, tension, breath, bright, cons, consLen, human;
        mint::params::P glide, bounce, scoop, fall, vibRate, vibDepth, vibDelay, vibOn;
        mint::params::P att, dec, sus, rel, vel, punch;
        mint::params::P mode, art, oct, bend, tune, spread;
        mint::params::P lyrMode, lyrReset, outGain, ensBass, ensBassLvl, ensFocus;
        mint::params::P inGain, inGate, inSens, inOct, inQuant, inKey, inFollow, inDry, inWet, inRetrig;
    } p;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceProcessor)
};
