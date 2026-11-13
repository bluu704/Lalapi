// Mintleaf Audio - UTA Stomp: guitar/MIDI -> UTAU voicebank singing pedal
#pragma once
#include "../common/MintProcessor.h"
#include "../common/FxRack.h"
#include "../common/GuitarInput.h"
#include "../common/PhraseControl.h"
#include "UtauEngine.h"

class UtauProcessor : public mint::MintProcessor, private juce::ValueTree::Listener,
                      private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    static constexpr int fxModules = mint::FxRack::EQ | mint::FxRack::COMP | mint::FxRack::CHORUS | mint::FxRack::DELAY;   // no reverb: add your own in the host
    static juce::String defaultLyrics() { return juce::String (juce::CharPointer_UTF8 ("ら ら ら ら ぴ ぴ ぴ ぴ")); }

    UtauProcessor();
    ~UtauProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    void stateRestored() override;

    juce::String getLyrics() const { return apvts.state.getProperty ("lyrics", defaultLyrics()).toString(); }
    void setLyrics (const juce::String& s) { apvts.state.setProperty ("lyrics", s, nullptr); }
    std::shared_ptr<const std::vector<mint::voice::Syllable>> currentLyrics() const { return uiLyrics; }
    void requestLyricReset() { lyricResetRequest.store (true); }

    // voicebank
    void loadVoicebank (const juce::File& folder);
    void unloadVoicebank();
    juce::String voicebankStatus() const { const juce::SpinLock::ScopedLockType sl (statusLock); return status; }
    std::shared_ptr<const mint::utau::Voicebank> voicebank() const { return uiVoicebank; }
    bool isLoading() const { return loading.load(); }
    float loadProgress() const { return progress.load(); }

    mint::utau::UtauEngine engine;
    mint::PhraseControl phrase;
    std::atomic<float> uiInputLevel { 0 }, uiDetected { -1 };

private:
    static mint::params::Layout createLayout();
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { updateLyrics(); }
    void updateLyrics();
    void readParams();
    void setStatus (const juce::String& s) { { const juce::SpinLock::ScopedLockType sl (statusLock); status = s; } }

    struct Loader : juce::Thread
    {
        Loader (UtauProcessor& o) : juce::Thread ("UTAU voicebank loader"), owner (o) {}
        void run() override;
        UtauProcessor& owner;
        juce::File folder;
    } loader { *this };

    mint::utau::UtauParams up;
    mint::FxRack fx;
    mint::GuitarInput guitar;
    mint::GuitarInput::Settings gs;
    juce::AudioBuffer<float> monoIn, bypassBuf;
    mint::Smooth outGain, dryGain, wetGain, stompMix;

    juce::SpinLock lyricLock, vbLock;
    mutable juce::SpinLock statusLock;
    juce::String status;
    std::shared_ptr<const std::vector<mint::voice::Syllable>> pendingLyrics, uiLyrics;
    std::vector<std::shared_ptr<const std::vector<mint::voice::Syllable>>> keepLyrics;
    std::shared_ptr<const mint::utau::Voicebank> pendingVb, uiVoicebank;
    // voicebanks replaced on the audio thread wait here and are freed on the message thread
    static constexpr int kRetired = 4;
    std::shared_ptr<const mint::utau::Voicebank> retired[kRetired];
    std::atomic<bool> retiredUsed[kRetired] {};
    struct Reaper : juce::Timer
    {
        UtauProcessor* owner = nullptr;
        void timerCallback() override
        {
            for (int i = 0; i < kRetired; ++i)
                if (owner->retiredUsed[i].load (std::memory_order_acquire)) { owner->retired[i].reset(); owner->retiredUsed[i].store (false, std::memory_order_release); }
        }
    } reaper;
    bool vbPending = false;
    std::vector<std::shared_ptr<const mint::utau::Voicebank>> keepVb;
    std::atomic<bool> lyricResetRequest { false }, loading { false };
    std::atomic<float> progress { 0 };
    bool wasPlaying = false;

    struct Ptrs
    {
        mint::params::P on, src, inGain, inGate, inSens, inOct, inQuant, inKey, inFollow, inRetrig, inDry, inWet;
        mint::params::P formant, cons, glide, vibDepth, vibRate, vibDelay, vibOn, att, rel, punch, mode, bend, tune, lyrMode, lyrReset, outGain;
    } p;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UtauProcessor)
};
