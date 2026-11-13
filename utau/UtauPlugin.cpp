#include "UtauPlugin.h"
#include "UtauEditor.h"
#include "../common/EnglishDict.h"

using namespace mint;

static juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }

static std::vector<FactoryPreset> makeFactory()
{
    std::vector<FactoryPreset> f;
    using V = std::vector<std::pair<juce::String, float>>;
    // phr_mode 0 Talk / 1 Pad / 2 Lyrics; phr_lang 0 JA / 1 KO / 2 EN; phr_style 0 Lalapi / 1 Speech / 2 Soft / 3 Scat
    f.push_back ({ "Stomp Lalapi", "Talk", V { { "phr_mode", 0.0f }, { "phr_style", 0.0f } } });
    f.push_back ({ "Stomp Speech JP", "Talk", V { { "phr_mode", 0.0f }, { "phr_style", 1.0f } } });
    f.push_back ({ "Stomp Speech KR", "Talk", V { { "phr_mode", 0.0f }, { "phr_style", 1.0f }, { "phr_lang", 1.0f } } });
    f.push_back ({ "Stomp Speech EN", "Talk", V { { "phr_mode", 0.0f }, { "phr_style", 1.0f }, { "phr_lang", 2.0f } } });
    f.push_back ({ "Scat Stomp", "Talk", V { { "phr_mode", 0.0f }, { "phr_style", 3.0f }, { "e_rel", 90.0f } } });
    f.push_back ({ "La Lead", "Pad", V { { "phr_mode", 1.0f }, { "phr_pad", 1.0f }, { "dly_on", 1.0f }, { "dly_mix", 0.18f } } });
    f.push_back ({ "Pi Lead", "Pad", V { { "phr_mode", 1.0f }, { "phr_pad", 4.0f }, { "e_rel", 80.0f } } });
    f.push_back ({ "Robot Snap", "Talk", V { { "phr_mode", 0.0f }, { "phr_style", 0.0f }, { "in_quant", 2.0f }, { "in_follow", 0.0f }, { "u_vibdepth", 0.0f }, { "u_glide", 15.0f } } });
    f.push_back ({ "Low Formant", "Talk", V { { "phr_mode", 0.0f }, { "phr_style", 1.0f }, { "u_formant", -4.0f }, { "in_oct", 0.0f } } });
    f.push_back ({ "Echo Idol", "Talk", V { { "phr_mode", 0.0f }, { "phr_style", 0.0f }, { "dly_on", 1.0f }, { "dly_mix", 0.3f }, { "dly_fb", 0.5f } } });
    f.push_back ({ "Choir Pad (MIDI)", "MIDI", V { { "phr_mode", 1.0f }, { "phr_pad", 10.0f }, { "u_mode", 1.0f }, { "in_src", 2.0f }, { "e_att", 140.0f }, { "e_rel", 700.0f }, { "cho_on", 1.0f } } });
    f.push_back ({ "Lead Talk (MIDI)", "MIDI", V { { "phr_mode", 0.0f }, { "phr_style", 1.0f }, { "in_src", 2.0f }, { "u_glide", 45.0f } } });
    f.push_back ({ "Lyrics: Arigatou", "Lyrics", V { { "phr_mode", 2.0f } }, { { "lyrics", u8 ("ありがとう") } } });
    return f;
}

params::Layout UtauProcessor::createLayout()
{
    using namespace params;
    Layout l;
    addBool (l, "stomp_on", "Stomp On", true);
    addChoice (l, "in_src", "Trigger Source", { "Guitar + MIDI", "Guitar only", "MIDI only" }, 0);
    addFloat (l, "in_gain", "Input Gain", -12, 24, 0, "dB", 1);
    addFloat (l, "in_gate", "Gate", -70, -10, -48, "dB", 1);
    addFloat (l, "in_sens", "Pluck Sensitivity", 0, 1, 0.5f, "%");
    addInt (l, "in_oct", "Voice Octave", -2, 3, 1, "oct");
    addChoice (l, "in_quant", "Pitch Snap", { "Off (raw)", "Chromatic", "Major", "Minor", "Major Penta", "Minor Penta" }, 1);
    addChoice (l, "in_key", "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    addFloat (l, "in_follow", "Bend Follow", 0, 1, 0.15f, "%");
    addBool (l, "in_retrig", "New Syllable on Pitch Change", true);
    addFloat (l, "in_dry", "Dry (Guitar)", 0, 1, 0.0f, "%");
    addFloat (l, "in_wet", "Voice Level", 0, 1, 1.0f, "%");

    addFloat (l, "u_formant", "Formant (Gender)", -12, 12, 0, "st", 1);
    addFloat (l, "u_cons", "Consonant Speed", 0.3f, 3, 1, "x", 2, 1);
    addFloat (l, "u_glide", "Glide", 0, 300, 30, "ms", 0, 60);
    addFloat (l, "u_vibdepth", "Vibrato Depth", 0, 100, 20, "ct", 0);
    addFloat (l, "u_vibrate", "Vibrato Rate", 2, 9, 5.5f, "Hz", 2);
    addFloat (l, "u_vibdelay", "Vibrato Delay", 0, 1500, 300, "ms", 0, 300);
    addBool (l, "u_vibon", "Vibrato On", true);
    addFloat (l, "e_att", "Attack", 1, 500, 8, "ms", 0, 40);
    addFloat (l, "e_punch", "Punch", 0, 1, 0.12f, "%");
    addFloat (l, "e_rel", "Release", 10, 2000, 150, "ms", 0, 250);
    addChoice (l, "u_mode", "Voice Mode", { "Mono", "Poly (MIDI)" }, 0);
    addFloat (l, "play_bend", "Bend Range", 0, 12, 2, "st", 0, 0, 1);
    addFloat (l, "play_tune", "Tuning A4", 415, 466, 440, "Hz", 1);
    PhraseControl::addParams (l);
    addChoice (l, "lyr_mode", "Lyric Mode", { "Sequence", "First Only", "Random" }, 0);
    addFloat (l, "lyr_reset", "Lyric Auto-Reset", 0, 10, 2, "s", 1);
    addFloat (l, "out_gain", "Output", -24, 12, 0, "dB", 1);

    FxRack::Defaults d;
    FxRack::addParams (l, fxModules, d);
    return l;
}

UtauProcessor::UtauProcessor()
    : MintProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true),
                     createLayout(), "UTA Stomp", true, false)
{
    reaper.owner = this; reaper.startTimer (500);
    auto& s = apvts;
    p.on.bind (s, "stomp_on"); p.src.bind (s, "in_src"); p.inGain.bind (s, "in_gain"); p.inGate.bind (s, "in_gate");
    p.inSens.bind (s, "in_sens"); p.inOct.bind (s, "in_oct"); p.inQuant.bind (s, "in_quant"); p.inKey.bind (s, "in_key");
    p.inFollow.bind (s, "in_follow"); p.inRetrig.bind (s, "in_retrig"); p.inDry.bind (s, "in_dry"); p.inWet.bind (s, "in_wet");
    p.formant.bind (s, "u_formant"); p.cons.bind (s, "u_cons"); p.glide.bind (s, "u_glide"); p.vibDepth.bind (s, "u_vibdepth");
    p.vibRate.bind (s, "u_vibrate"); p.vibDelay.bind (s, "u_vibdelay"); p.vibOn.bind (s, "u_vibon"); p.att.bind (s, "e_att"); p.punch.bind (s, "e_punch"); p.rel.bind (s, "e_rel");
    p.mode.bind (s, "u_mode"); p.bend.bind (s, "play_bend"); p.tune.bind (s, "play_tune");
    p.lyrMode.bind (s, "lyr_mode"); p.lyrReset.bind (s, "lyr_reset"); p.outGain.bind (s, "out_gain");
    fx.attach (apvts, fxModules);
    if (! apvts.state.hasProperty ("lyrics")) apvts.state.setProperty ("lyrics", defaultLyrics(), nullptr);
    apvts.state.addListener (this);
    apvts.addParameterListener ("phr_lang", this);
    ensureEnglishDictionary();
    voice::phraseBank();
    phrase.attach (apvts);
    initPresets (makeFactory(), { "voicebank" });
    presets->onStateLoaded = [this] { updateLyrics(); requestLyricReset(); };
    updateLyrics();
    setStatus ("No voicebank loaded - using the built-in voice. Click \"Load Voicebank\" and pick a folder with oto.ini.");
}

UtauProcessor::~UtauProcessor()
{
    reaper.stopTimer();
    loader.stopThread (4000);
    apvts.removeParameterListener ("phr_lang", this);
    apvts.state.removeListener (this);
}

void UtauProcessor::stateRestored()
{
    updateLyrics();
    const juce::File f (apvts.state["voicebank"].toString());
    if (f.isDirectory() && (! uiVoicebank || uiVoicebank->folder != f)) loadVoicebank (f);
}

void UtauProcessor::valueTreePropertyChanged (juce::ValueTree& t, const juce::Identifier& id)
{
    if (t == apvts.state && id.toString() == "lyrics") updateLyrics();
}

void UtauProcessor::updateLyrics()
{
    std::shared_ptr<const std::vector<voice::Syllable>> c = std::make_shared<std::vector<voice::Syllable>> (voice::parseLyrics (getLyrics().toStdString(), voice::phraseLangToLyricLang ((int) apvts.getRawParameterValue ("phr_lang")->load())));
    { const juce::SpinLock::ScopedLockType sl (lyricLock); pendingLyrics = c; }
    uiLyrics = c;
    keepLyrics.push_back (c);
    keepLyrics.erase (std::remove_if (keepLyrics.begin(), keepLyrics.end(), [] (const auto& x) { return x.use_count() <= 1; }), keepLyrics.end());
}

void UtauProcessor::loadVoicebank (const juce::File& folder)
{
    loader.stopThread (4000);
    loader.folder = folder;
    loading = true; progress = 0;
    setStatus ("Loading " + folder.getFileName() + " ...");
    loader.startThread();
}

void UtauProcessor::unloadVoicebank()
{
    loader.stopThread (4000);
    { const juce::SpinLock::ScopedLockType sl (vbLock); pendingVb = nullptr; vbPending = true; }
    uiVoicebank = nullptr;
    apvts.state.removeProperty ("voicebank", nullptr);
    setStatus ("No voicebank loaded - using the built-in voice.");
}

void UtauProcessor::Loader::run()
{
    juce::String err;
    auto vb = utau::Voicebank::load (folder, err, &owner.progress, [this] { return threadShouldExit(); });
    if (threadShouldExit()) { owner.loading = false; return; }
    if (vb == nullptr)
    {
        owner.setStatus ("Could not load voicebank: " + err);
        owner.loading = false;
        return;
    }
    std::shared_ptr<const utau::Voicebank> c = vb;
    { const juce::SpinLock::ScopedLockType sl (owner.vbLock); owner.pendingVb = c; owner.vbPending = true; }
    const auto name = vb->name;
    const auto count = (int) vb->samples.size();
    const auto path = folder.getFullPathName();
    juce::MessageManager::callAsync ([safe = juce::WeakReference<MintProcessor> (&owner), c, name, count, path] {
        if (auto* mp = safe.get())
        {
            auto* self = static_cast<UtauProcessor*> (mp);
            self->uiVoicebank = c;
            self->keepVb.push_back (c);
            self->keepVb.erase (std::remove_if (self->keepVb.begin(), self->keepVb.end(), [] (const auto& x) { return x.use_count() <= 1; }), self->keepVb.end());
            self->apvts.state.setProperty ("voicebank", path, nullptr);
            self->setStatus ("Loaded \"" + name + "\"  -  " + juce::String (count) + " samples");
        }
    });
    owner.loading = false;
}

void UtauProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    prepareMonoScratch (samplesPerBlock);
    prepareOutputDc (sampleRate);
    engine.prepare ((float) sampleRate);
    {
        const juce::SpinLock::ScopedLockType sl (lyricLock);
        if (! pendingLyrics) pendingLyrics = uiLyrics;
    }
    {
        const juce::SpinLock::ScopedLockType sl (vbLock);
        if (! vbPending && uiVoicebank) { pendingVb = uiVoicebank; vbPending = true; }
    }
    fx.prepare (sampleRate, samplesPerBlock);
    guitar.prepare ((float) sampleRate);
    monoIn.setSize (1, samplesPerBlock);
    bypassBuf.setSize (2, samplesPerBlock);
    for (auto* sm : { &outGain, &dryGain, &wetGain, &stompMix }) sm->setTime (25.0f, (float) sampleRate);
    outGain.reset (dbToGain (p.outGain())); dryGain.reset (p.inDry()); wetGain.reset (p.inWet()); stompMix.reset (p.on.on() ? 1.0f : 0.0f);
}

void UtauProcessor::readParams()
{
    up.formantSemis = p.formant(); up.consSpeed = p.cons(); up.glideMs = p.glide();
    up.vibDepth = p.vibOn() > 0.5f ? p.vibDepth() : 0.0f; up.vibRate = p.vibRate(); up.vibDelay = p.vibDelay();
    up.punch = p.punch(); up.attack = p.att(); up.release = p.rel(); up.mode = p.mode.i(); up.bendRange = p.bend(); up.a4 = p.tune();
    up.lyricMode = p.lyrMode.i(); up.autoResetSec = p.lyrReset();
    phrase.readParams();
    phrase.apply (up);
    gs.gateDb = p.inGate(); gs.sensitivity = p.inSens(); gs.octave = p.inOct.i(); gs.quantMode = p.inQuant.i();
    gs.key = p.inKey.i(); gs.follow = p.inFollow(); gs.retrigger = p.inRetrig.on();
}

void UtauProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    if (processMonoViaStereo (buffer, midi)) return;
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    readParams();
    {
        const juce::SpinLock::ScopedTryLockType tl (lyricLock);
        if (tl.isLocked() && pendingLyrics) { engine.setLyrics (pendingLyrics); pendingLyrics.reset(); }
    }
    {
        const juce::SpinLock::ScopedTryLockType tl (vbLock);
        if (tl.isLocked() && vbPending)
        {
            auto old = engine.setVoicebank (pendingVb);   // pendingVb keeps the new one alive; drop our ref below
            pendingVb.reset(); vbPending = false;
            // a voicebank holds megabytes of samples: never free it here, hand it to the message thread
            if (old)
                for (int i = 0; i < kRetired; ++i)
                    if (! retiredUsed[i].load (std::memory_order_acquire)) { retired[i] = std::move (old); retiredUsed[i].store (true, std::memory_order_release); break; }
        }
    }
    if (lyricResetRequest.exchange (false)) engine.resetLyrics();
    const bool playing = hostIsPlaying();
    if (playing && ! wasPlaying) engine.resetLyrics();
    wasPlaying = playing;

    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    const int src = p.src.i();
    const bool useGuitar = src != 2, useMidi = src != 1;

    if (monoIn.getNumSamples() < n) monoIn.setSize (1, n, false, false, true);
    float* mono = monoIn.getWritePointer (0);
    const int numIn = getTotalNumInputChannels();
    const float g = dbToGain (p.inGain());
    if (numIn > 0)
    {
        const float* in0 = buffer.getReadPointer (0);
        const float* in1 = numIn > 1 ? buffer.getReadPointer (1) : in0;
        for (int i = 0; i < n; ++i) mono[i] = 0.5f * (in0[i] + in1[i]) * g;
    }
    else std::fill (mono, mono + n, 0.0f);

    // keep the untouched input for true bypass
    if (bypassBuf.getNumSamples() < n) bypassBuf.setSize (2, n, false, false, true);
    float* dryInL = bypassBuf.getWritePointer (0);
    float* dryInR = bypassBuf.getWritePointer (1);
    const bool canCopy = numIn > 0;
    if (canCopy)
    {
        std::copy (buffer.getReadPointer (0), buffer.getReadPointer (0) + n, dryInL);
        const float* r = numIn > 1 ? buffer.getReadPointer (1) : buffer.getReadPointer (0);
        std::copy (r, r + n, dryInR);
    }

    float externalPitch = -1.0f;
    if (useGuitar)
    {
        externalPitch = guitar.process (mono, n, gs,
                                        [this] (int key, float vel) { engine.noteOn (key, vel, up); },
                                        [this] (int key) { engine.noteOff (key, up); });
        uiDetected.store (guitar.active() ? guitar.detectedPitch() : -1.0f);
    }
    else uiDetected.store (-1.0f);
    uiInputLevel.store (guitar.inputLevel());

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
    if (buffer.getNumChannels() < 2) return;
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos) { engine.render (L + pos, R + pos, at - pos, up, externalPitch); pos = at; }
        const auto m = meta.getMessage();
        if (useMidi && phrase.handleNote (m)) continue;   // keyswitch
        if (useMidi)
        {
            if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), up);
            else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber(), up);
        }
        if (m.isPitchWheel()) engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
        else if (m.isControllerOfType (1)) engine.setModWheel ((float) m.getControllerValue() / 127.0f);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    if (pos < n) engine.render (L + pos, R + pos, n - pos, up, externalPitch);
    midi.clear();

    dryGain.target = p.inDry(); wetGain.target = p.inWet();
    for (int i = 0; i < n; ++i)
    {
        const float w = wetGain.next(), d = dryGain.next();
        L[i] = L[i] * w + mono[i] * d;
        R[i] = R[i] * w + mono[i] * d;
    }
    fx.process (buffer, n, hostBpm());

    outGain.target = dbToGain (p.outGain());
    stompMix.target = p.on.on() ? 1.0f : 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float og = outGain.next(), m = stompMix.next();
        const float bl = canCopy ? dryInL[i] : 0.0f, br = canCopy ? dryInR[i] : 0.0f;
        L[i] = juce::jlimit (-1.5f, 1.5f, L[i] * og * m + bl * (1.0f - m));
        R[i] = juce::jlimit (-1.5f, 1.5f, R[i] * og * m + br * (1.0f - m));
    }
    blockOutputDc (buffer, n);
    updateMeters (buffer, n);
}

juce::AudioProcessorEditor* UtauProcessor::createEditor() { return new UtauEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new UtauProcessor(); }
