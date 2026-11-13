#include "VoicePlugin.h"
#include "VoiceEditor.h"
#include "../common/EnglishDict.h"

using namespace mint;

static std::vector<FactoryPreset> makeFactory()
{
    std::vector<FactoryPreset> f;
    // phr_mode 0 Talk / 1 Pad / 2 Lyrics; phr_lang 0 JA / 1 KO / 2 EN; phr_style 0 Lalapi / 1 Speech / 2 Soft / 3 Scat; phr_pad 1-12
    auto P = [] (std::initializer_list<std::pair<const char*, float>> a, std::initializer_list<std::pair<const char*, float>> b) {
        std::vector<std::pair<juce::String, float>> v; for (auto& x : a) v.push_back (x); for (auto& x : b) v.push_back (x); return v; };
    const std::initializer_list<std::pair<const char*, float>> talkJA = { { "phr_mode", 0.0f }, { "phr_lang", 0.0f } };
    const std::initializer_list<std::pair<const char*, float>> talkKO = { { "phr_mode", 0.0f }, { "phr_lang", 1.0f } };
    const std::initializer_list<std::pair<const char*, float>> talkEN = { { "phr_mode", 0.0f }, { "phr_lang", 2.0f } };
    auto pad = [] (int n) { return std::vector<std::pair<juce::String, float>> { { "phr_mode", 1.0f }, { "phr_pad", (float) n } }; };
    auto join = [] (std::vector<std::pair<juce::String, float>> a, std::initializer_list<std::pair<const char*, float>> b) { for (auto& x : b) a.push_back (x); return a; };
    if (! VoiceProcessor::isGuitar)
    {
        f.push_back ({ "Lalapi Talk (JP)", "Talk", P (talkJA, { { "phr_style", 0.0f } }), {} });
        f.push_back ({ "Lalapi Talk (KR)", "Talk", P (talkKO, { { "phr_style", 0.0f } }), {} });
        f.push_back ({ "Lalapi Talk (EN)", "Talk", P (talkEN, { { "phr_style", 0.0f } }), {} });
        f.push_back ({ "Speech Singer (JP)", "Talk", P (talkJA, { { "phr_style", 1.0f }, { "p_bounce", 0.3f } }), {} });
        f.push_back ({ "Speech Singer (KR)", "Talk", P (talkKO, { { "phr_style", 1.0f }, { "p_bounce", 0.3f } }), {} });
        f.push_back ({ "Speech Singer (EN)", "Talk", P (talkEN, { { "phr_style", 1.0f }, { "p_bounce", 0.2f } }), {} });
        f.push_back ({ "Vocaloid Pop Talk", "Talk", P (talkJA, { { "phr_style", 1.0f }, { "p_fall", 1.2f }, { "p_bounce", 0.85f }, { "p_scoop", 1.2f }, { "v_tension", 0.68f }, { "v_breath", 0.08f }, { "v_human", 0.08f }, { "p_glide", 45.0f }, { "cho_on", 1.0f }, { "cho_mix", 0.18f }, { "cho_depth", 0.25f } }), {} });
        f.push_back ({ "Power Talk", "Talk", P (talkKO, { { "phr_style", 1.0f }, { "v_tone", 1.0f } }), {} });
        f.push_back ({ "Scat Doo-Ba", "Talk", P (talkEN, { { "phr_style", 3.0f }, { "v_size", 1.05f }, { "e_rel", 90.0f }, { "dly_on", 1.0f }, { "dly_mix", 0.15f } }), {} });
        f.push_back ({ "Soft Hum", "Talk", P (talkJA, { { "phr_style", 2.0f }, { "v_tone", 4.0f }, { "e_att", 40.0f }, { "e_rel", 400.0f } }), {} });
        f.push_back ({ "Pad: La", "Pad", join (pad (1), { { "v_size", 1.12f }, { "v_breath", 0.3f }, { "p_vibdepth", 32.0f } }), {} });
        f.push_back ({ "Pad: Pi Staccato", "Pad", join (pad (4), { { "v_size", 1.18f }, { "e_att", 2.0f }, { "e_rel", 60.0f }, { "e_dec", 180.0f }, { "e_sus", 0.55f }, { "dly_on", 1.0f }, { "dly_mix", 0.18f } }), {} });
        f.push_back ({ "Pad: Nya Cat", "Pad", join (pad (7), { { "v_size", 1.2f }, { "p_scoop", 1.2f }, { "v_tension", 0.6f } }), {} });
        f.push_back ({ "Choir Chords + Du Bass", "Choir", join (pad (10), { { "play_mode", 0.0f }, { "v_size", 1.04f }, { "v_breath", 0.25f }, { "p_scoop", 0.2f }, { "p_bounce", 0.0f }, { "e_att", 60.0f }, { "e_rel", 350.0f }, { "ens_bass", 1.0f }, { "cho_on", 1.0f }, { "cho_mix", 0.3f } }), {} });
        f.push_back ({ "Choir Chords + Deep Bass", "Choir", join (pad (1), { { "play_mode", 0.0f }, { "v_size", 1.04f }, { "v_breath", 0.25f }, { "p_scoop", 0.2f }, { "p_bounce", 0.0f }, { "e_att", 80.0f }, { "e_rel", 450.0f }, { "ens_bass", 2.0f }, { "cho_on", 1.0f }, { "cho_mix", 0.3f } }), {} });
        f.push_back ({ "Choir Aah", "Choir", join (pad (10), { { "play_mode", 0.0f }, { "v_size", 1.0f }, { "v_breath", 0.38f }, { "p_vibdepth", 18.0f }, { "p_scoop", 0.2f }, { "e_att", 140.0f }, { "e_rel", 650.0f }, { "cho_on", 1.0f }, { "cho_mix", 0.45f } }), {} });
        f.push_back ({ "Ooh Pad", "Choir", join (pad (11), { { "play_mode", 0.0f }, { "v_bright", -0.4f }, { "v_breath", 0.3f }, { "e_att", 280.0f }, { "e_rel", 900.0f }, { "cho_on", 1.0f }, { "p_scoop", 0.0f } }), {} });
        f.push_back ({ "Mmm Hum", "Choir", join (pad (12), { { "play_mode", 0.0f }, { "v_breath", 0.15f }, { "e_att", 90.0f }, { "e_rel", 500.0f } }), {} });
        f.push_back ({ "Part: Bass Du", "Parts", join (pad (9), { { "v_size", 0.84f }, { "v_tension", 0.45f }, { "v_bright", -0.2f }, { "v_body", 0.4f }, { "out_gain", -3.0f }, { "play_oct", -1.0f }, { "play_mode", 1.0f }, { "p_scoop", 0.15f }, { "p_bounce", 0.0f }, { "p_fall", 0.0f }, { "p_vibdepth", 10.0f }, { "e_rel", 100.0f } }), {} });
        f.push_back ({ "Robot Idol", "Character", P (talkJA, { { "phr_style", 0.0f }, { "p_scoop", 0.0f }, { "p_vibdepth", 0.0f }, { "v_human", 0.0f }, { "v_tension", 0.78f }, { "p_glide", 22.0f }, { "v_bright", 0.5f } }), {} });
        f.push_back ({ "Deep Boy Talk", "Character", P (talkKO, { { "phr_style", 1.0f }, { "v_size", 0.86f }, { "play_oct", -1.0f }, { "v_tension", 0.55f }, { "v_breath", 0.15f }, { "v_bright", -0.1f } }), {} });
        f.push_back ({ "Chipmunk Talk", "Character", P (talkEN, { { "phr_style", 0.0f }, { "v_size", 1.3f }, { "play_oct", 1.0f }, { "p_vibrate", 7.0f } }), {} });
        f.push_back ({ "Whisper Fairy", "Character", P (talkJA, { { "phr_style", 2.0f }, { "v_size", 1.22f }, { "v_breath", 0.92f }, { "v_tension", 0.12f }, { "cho_on", 1.0f } }), {} });
        f.push_back ({ "Lyrics: Lalapi", "Lyrics", { { "phr_mode", 2.0f } }, { { "lyrics", "la la la la la la la la pi pi pi pi pi pi pi pi" } } });
    }
    else
    {
        f.push_back ({ "Lalapi Guitar (JP)", "Talk", P (talkJA, { { "phr_style", 0.0f } }), {} });
        f.push_back ({ "Lalapi Guitar (KR)", "Talk", P (talkKO, { { "phr_style", 0.0f } }), {} });
        f.push_back ({ "Speech Guitar (EN)", "Talk", P (talkEN, { { "phr_style", 1.0f } }), {} });
        f.push_back ({ "Speech Guitar (KR)", "Talk", P (talkKO, { { "phr_style", 1.0f } }), {} });
        f.push_back ({ "Scat Guitar", "Talk", P (talkEN, { { "phr_style", 3.0f }, { "e_rel", 80.0f } }), {} });
        f.push_back ({ "Pipi Lead", "Pad", join (pad (4), { { "e_rel", 70.0f }, { "v_size", 1.18f }, { "dly_on", 1.0f }, { "dly_mix", 0.2f } }), {} });
        f.push_back ({ "Choir Follow", "Pad", join (pad (10), { { "in_quant", 0.0f }, { "e_att", 90.0f }, { "e_rel", 500.0f }, { "v_breath", 0.35f }, { "cho_on", 1.0f } }), {} });
        f.push_back ({ "Robot Tune", "Talk", P (talkJA, { { "phr_style", 0.0f }, { "in_quant", 2.0f }, { "in_follow", 0.0f }, { "p_glide", 18.0f }, { "p_vibdepth", 0.0f }, { "v_human", 0.0f }, { "v_tension", 0.75f } }), {} });
        f.push_back ({ "Boy Octave", "Talk", P (talkKO, { { "phr_style", 1.0f }, { "in_oct", 0.0f }, { "v_size", 0.88f }, { "v_tension", 0.55f } }), {} });
        f.push_back ({ "Voice + Guitar Mix", "Talk", P (talkJA, { { "phr_style", 0.0f }, { "in_dry", 0.7f }, { "in_wet", 0.8f } }), {} });
    }
    return f;
}

params::Layout VoiceProcessor::createLayout()
{
    using namespace params;
    Layout l;
    addFloat (l, "v_size", "Voice Size (Formant)", 0.8f, 1.35f, isGuitar ? 1.12f : 1.10f, "x", 2);
    addFloat (l, "v_body", "Body (Low-Mid)", 0, 1, 0.6f, "%");
    addFloat (l, "v_blend", "Vowel Blend", 0, 1, 0.1f, "%");
    addChoice (l, "v_tone", "Voice Tone", { "Natural", "Power", "Dark", "Husky", "Falsetto" }, 0);
    addFloat (l, "v_tension", "Tension", 0, 1, isGuitar ? 0.5f : 0.48f, "%");
    addFloat (l, "v_breath", "Breath", 0, 1, isGuitar ? 0.25f : 0.14f, "%");
    addFloat (l, "v_bright", "Brightness", -1, 1, isGuitar ? 0.2f : 0.3f, "", 2);
    addFloat (l, "v_cons", "Consonant Level", 0, 2, 1, "x", 2);
    addFloat (l, "v_conslen", "Consonant Length", 0.3f, 1.5f, 0.85f, "x", 2);
    addFloat (l, "v_human", "Humanize", 0, 1, isGuitar ? 0.35f : 0.18f, "%");

    addFloat (l, "p_glide", "Glide", 0, 500, isGuitar ? 45.0f : 55.0f, "ms", 0, 80);
    addFloat (l, "p_bounce", "Bounce", 0, 1, isGuitar ? 0.1f : 0.15f, "%");
    addFloat (l, "p_scoop", "Scoop", 0, 3, isGuitar ? 0.25f : 0.3f, "st", 2);
    addFloat (l, "p_fall", "Release Fall", 0, 12, 0.0f, "st", 1);
    addFloat (l, "p_vibrate", "Vibrato Rate", 2, 9, isGuitar ? 5.6f : 6.0f, "Hz", 2);
    addFloat (l, "p_vibdepth", "Vibrato Depth", 0, 100, isGuitar ? 24.0f : 22.0f, "ct", 0);
    addFloat (l, "p_vibdelay", "Vibrato Delay", 0, 1500, isGuitar ? 280.0f : 260.0f, "ms", 0, 300);
    addBool (l, "p_vibon", "Vibrato On", true);

    addFloat (l, "e_att", "Attack", 1, 800, isGuitar ? 10.0f : 12.0f, "ms", 0, 60);
    addFloat (l, "e_punch", "Punch", 0, 1, 0.12f, "%");
    addFloat (l, "e_dec", "Decay", 10, 3000, 400, "ms", 0, 400);
    addFloat (l, "e_sus", "Sustain", 0, 1, 1, "%");
    addFloat (l, "e_rel", "Release", 10, 3000, isGuitar ? 120.0f : 160.0f, "ms", 0, 300);
    addFloat (l, "e_vel", "Velocity Sens", 0, 1, 0.8f, "%");

    addChoice (l, "play_mode", "Play Mode", { "Poly", "Mono", "Legato" }, 2);
    addBool (l, "play_art", "Legato Re-articulate", true);
    addInt (l, "play_oct", "Octave", -2, 2, 0, "oct");
    addFloat (l, "play_bend", "Bend Range", 0, 12, 2, "st", 0, 0, 1);
    addFloat (l, "play_tune", "Tuning A4", 415, 466, 440, "Hz", 1);
    addFloat (l, "play_spread", "Stereo Spread", 0, 1, 0.3f, "%");

    addChoice (l, "ens_bass", "Chord Bass", { "Off", "Du Bass (-1 oct)", "Deep Bass (-2 oct)" }, 0);
    addFloat (l, "ens_bass_lvl", "Chord Bass Level", 0, 1.5f, 0.6f, "%");
    addFloat (l, "ens_focus", "Melody Focus", 0, 1, 0.5f, "%");
    PhraseControl::addParams (l);
    addChoice (l, "lyr_mode", "Lyric Mode", { "Sequence", "First Only", "Random" }, 0);
    addFloat (l, "lyr_reset", "Lyric Auto-Reset", 0, 10, 2, "s", 1);
    addFloat (l, "out_gain", "Output", -24, 12, 0, "dB", 1);

    if (isGuitar)
    {
        addFloat (l, "in_gain", "Input Gain", -12, 24, 0, "dB", 1);
        addFloat (l, "in_gate", "Gate", -70, -10, -48, "dB", 1);
        addFloat (l, "in_sens", "Pluck Sensitivity", 0, 1, 0.5f, "%");
        addInt (l, "in_oct", "Voice Octave", -2, 3, 1, "oct");
        addChoice (l, "in_quant", "Pitch Snap", { "Off (raw)", "Chromatic", "Major", "Minor", "Major Penta", "Minor Penta" }, 1);
        addChoice (l, "in_key", "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
        addFloat (l, "in_follow", "Bend Follow", 0, 1, 0.15f, "%");
        addFloat (l, "in_dry", "Dry (Guitar)", 0, 1, 0.0f, "%");
        addFloat (l, "in_wet", "Wet (Voice)", 0, 1, 1.0f, "%");
        addBool (l, "in_retrig", "New Syllable on Pitch Change", true);
    }

    FxRack::Defaults d;
    d.delayMix = 0.18f;
    FxRack::addParams (l, fxModules, d);
    return l;
}

VoiceProcessor::VoiceProcessor()
    : MintProcessor (isGuitar ? BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                                 .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                              : BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true),
                     createLayout(), isGuitar ? "LALAPI Guitar" : "LALAPI Voice", true, ! isGuitar)
{
    auto& s = apvts;
    p.size.bind (s, "v_size"); p.tone.bind (s, "v_tone"); p.body.bind (s, "v_body"); p.blend.bind (s, "v_blend"); p.tension.bind (s, "v_tension"); p.breath.bind (s, "v_breath"); p.bright.bind (s, "v_bright");
    p.cons.bind (s, "v_cons"); p.consLen.bind (s, "v_conslen"); p.human.bind (s, "v_human");
    p.glide.bind (s, "p_glide"); p.bounce.bind (s, "p_bounce"); p.scoop.bind (s, "p_scoop"); p.fall.bind (s, "p_fall"); p.vibRate.bind (s, "p_vibrate");
    p.vibDepth.bind (s, "p_vibdepth"); p.vibDelay.bind (s, "p_vibdelay"); p.vibOn.bind (s, "p_vibon");
    p.att.bind (s, "e_att"); p.dec.bind (s, "e_dec"); p.sus.bind (s, "e_sus"); p.rel.bind (s, "e_rel"); p.vel.bind (s, "e_vel"); p.punch.bind (s, "e_punch");
    p.mode.bind (s, "play_mode"); p.art.bind (s, "play_art"); p.oct.bind (s, "play_oct"); p.bend.bind (s, "play_bend");
    p.tune.bind (s, "play_tune"); p.spread.bind (s, "play_spread");
    p.lyrMode.bind (s, "lyr_mode"); p.ensBass.bind (s, "ens_bass"); p.ensBassLvl.bind (s, "ens_bass_lvl"); p.ensFocus.bind (s, "ens_focus"); p.lyrReset.bind (s, "lyr_reset"); p.outGain.bind (s, "out_gain");
    if (isGuitar)
    {
        p.inGain.bind (s, "in_gain"); p.inGate.bind (s, "in_gate"); p.inSens.bind (s, "in_sens"); p.inOct.bind (s, "in_oct");
        p.inQuant.bind (s, "in_quant"); p.inKey.bind (s, "in_key"); p.inFollow.bind (s, "in_follow");
        p.inDry.bind (s, "in_dry"); p.inWet.bind (s, "in_wet"); p.inRetrig.bind (s, "in_retrig");
    }
    fx.attach (apvts, fxModules);
    if (! apvts.state.hasProperty ("lyrics")) apvts.state.setProperty ("lyrics", defaultLyrics(), nullptr);
    apvts.state.addListener (this);
    apvts.addParameterListener ("phr_lang", this);
    ensureEnglishDictionary();
    voice::phraseBank();   // build the syllable banks now (not on the audio thread)
    phrase.attach (apvts);
    initPresets (makeFactory());
    presets->onStateLoaded = [this] { updateLyrics(); requestLyricReset(); };
    updateLyrics();
}

VoiceProcessor::~VoiceProcessor() { apvts.removeParameterListener ("phr_lang", this); apvts.state.removeListener (this); }

void VoiceProcessor::valueTreePropertyChanged (juce::ValueTree& t, const juce::Identifier& id)
{
    if (t == apvts.state && id.toString() == "lyrics") updateLyrics();
}

void VoiceProcessor::updateLyrics()
{
    auto parsed = std::make_shared<std::vector<voice::Syllable>> (voice::parseLyrics (getLyrics().toStdString(), voice::phraseLangToLyricLang ((int) apvts.getRawParameterValue ("phr_lang")->load())));
    std::shared_ptr<const std::vector<voice::Syllable>> c = parsed;
    {
        const juce::SpinLock::ScopedLockType sl (lyricLock);
        pendingLyrics = c;
    }
    uiLyrics = c;
    keepAlive.push_back (c);
    keepAlive.erase (std::remove_if (keepAlive.begin(), keepAlive.end(), [] (const auto& x) { return x.use_count() <= 1; }), keepAlive.end());
}

void VoiceProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    prepareMonoScratch (samplesPerBlock);
    prepareOutputDc (sampleRate);
    smoothInit = true;
    engine.prepare ((float) sampleRate);
    {
        const juce::SpinLock::ScopedLockType sl (lyricLock);
        if (! pendingLyrics) pendingLyrics = uiLyrics;
    }
    fx.prepare (sampleRate, samplesPerBlock);
    guitar.prepare ((float) sampleRate);
    monoIn.setSize (1, samplesPerBlock);
    for (auto* sm : { &outGain, &dryGain, &wetGain }) sm->setTime (30.0f, (float) sampleRate);
    outGain.reset (dbToGain (p.outGain()));
    if (isGuitar) { dryGain.reset (p.inDry()); wetGain.reset (p.inWet()); }
}

// knob / tone-macro changes glide over ~25 ms: the formant bandwidths and voice EQ would otherwise step (click)
void VoiceProcessor::smoothToneParams (int n)
{
    const float k = (smoothInit || getSampleRate() <= 0) ? 1.0f : 1.0f - std::exp (-(float) n / (0.025f * (float) getSampleRate()));
    smoothInit = false;
    auto sm = [k] (float& s, float t) { s += (t - s) * k; return s; };
    vp.body = sm (vs.body, vp.body); vp.vowelBlend = sm (vs.vowelBlend, vp.vowelBlend); vp.size = sm (vs.size, vp.size);
    vp.tension = sm (vs.tension, vp.tension); vp.breath = sm (vs.breath, vp.breath); vp.bright = sm (vs.bright, vp.bright);
    vp.husk = sm (vs.husk, vp.husk); vp.tilt = sm (vs.tilt, vp.tilt); vp.power = sm (vs.power, vp.power);
    vp.consLevel = sm (vs.consLevel, vp.consLevel); vp.humanize = sm (vs.humanize, vp.humanize);
}

void VoiceProcessor::readParams()
{
    vp.body = p.body(); vp.vowelBlend = p.blend(); vp.size = p.size(); vp.tension = p.tension(); vp.breath = p.breath(); vp.bright = p.bright();
    vp.consLevel = p.cons(); vp.consLen = p.consLen(); vp.humanize = p.human();
    vp.husk = 0.0f; vp.tilt = 0.0f; vp.power = 0.0f;
    vp.gapHold = isGuitar ? 0.13f : 0.04f;   // guitar: bridge the short silences between plucks
    // Voice Tone macro (applied on top of the individual knobs)
    switch (p.tone.i())
    {
        case 1: // Power: pressed chest voice, strong mids and ring, not piercing
            // human edge: a bit of breath and natural pitch / level variation so the strength is not "machine-like"
            vp.power = 1.0f; vp.tension += 0.18f; vp.bright = juce::jlimit (-1.0f, 1.0f, vp.bright + 0.2f); vp.size *= 0.98f;
            vp.breath = vp.breath * 0.8f + 0.04f; vp.humanize = juce::jmin (1.0f, vp.humanize + 0.15f); vp.body = juce::jmin (1.0f, vp.body + 0.1f); break;
        case 2: // Dark: warm, round, more chest
            vp.bright = juce::jlimit (-1.0f, 1.0f, vp.bright - 0.85f); vp.tension -= 0.08f; vp.size *= 0.93f; vp.body = juce::jmin (1.0f, vp.body + 0.3f); vp.tilt = 0.3f; break;
        case 3: // Husky: airy, relaxed folds, slightly rough
            vp.breath = juce::jlimit (0.0f, 1.0f, vp.breath + 0.32f); vp.tension -= 0.16f; vp.humanize = juce::jmin (1.0f, vp.humanize + 0.25f);
            vp.bright = juce::jlimit (-1.0f, 1.0f, vp.bright - 0.1f); vp.body = juce::jmin (1.0f, vp.body + 0.1f); vp.husk = 1.0f; break;
        case 4: // Falsetto: light, flute-like head voice with a soft airy edge
            vp.tension -= 0.3f; vp.tilt = 0.72f; vp.breath = juce::jlimit (0.0f, 1.0f, vp.breath + 0.18f); vp.body *= 0.6f; vp.size *= 1.04f;
            vp.bright = juce::jlimit (-1.0f, 1.0f, vp.bright + 0.15f); vp.husk = 0.25f; break;
        default: break;
    }
    vp.tension = juce::jlimit (0.0f, 1.0f, vp.tension);
    vp.bounce = p.bounce(); vp.glideMs = p.glide(); vp.scoop = p.scoop(); vp.fall = p.fall(); vp.vibRate = p.vibRate(); vp.vibDepth = p.vibOn() > 0.5f ? p.vibDepth() : 0.0f; vp.vibDelay = p.vibDelay();
    vp.punch = p.punch(); vp.attack = p.att(); vp.decay = p.dec(); vp.sustain = p.sus(); vp.release = p.rel(); vp.velSens = p.vel();
    vp.mode = isGuitar ? 2 : p.mode.i();
    vp.legatoArticulate = isGuitar ? true : p.art.on();
    vp.bendRange = p.bend(); vp.a4 = p.tune(); vp.spread = p.spread();
    vp.transpose = isGuitar ? 0.0f : 12.0f * (float) p.oct.i();
    phrase.readParams();
    phrase.apply (vp);
    vp.chordBass = p.ensBass.i(); vp.chordBassLevel = p.ensBassLvl(); vp.melodyFocus = p.ensFocus(); vp.lyricMode = p.lyrMode.i(); vp.autoResetSec = p.lyrReset();
    if (isGuitar)
    {
        gs.gateDb = p.inGate(); gs.sensitivity = p.inSens(); gs.octave = p.inOct.i(); gs.quantMode = p.inQuant.i();
        gs.key = p.inKey.i(); gs.follow = p.inFollow(); gs.retrigger = p.inRetrig.on();
    }
}

void VoiceProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (phrase.handleNote (m)) return;   // keyswitch: changes pad / mode / language for the next notes
    if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), vp);
    else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber(), vp);
    else if (m.isPitchWheel()) engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isControllerOfType (1)) engine.setModWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isControllerOfType (64)) engine.setSustain (m.getControllerValue() >= 64, vp);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
}

void VoiceProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    if (processMonoViaStereo (buffer, midi)) return;
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    readParams();

    {
        const juce::SpinLock::ScopedTryLockType tl (lyricLock);
        if (tl.isLocked() && pendingLyrics) { engine.setLyrics (pendingLyrics); pendingLyrics.reset(); }
    }
    if (lyricResetRequest.exchange (false)) engine.resetLyrics();
    const bool playing = hostIsPlaying();
    if (playing && ! wasPlaying) engine.resetLyrics();
    wasPlaying = playing;

    smoothToneParams (n);
    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    // guitar input -> mono buffer (before we overwrite the buffer)
    float externalPitch = -1.0f;
    const int numIn = getTotalNumInputChannels();
    if (isGuitar)
    {
        if (monoIn.getNumSamples() < n) monoIn.setSize (1, n, false, false, true);
        float* mono = monoIn.getWritePointer (0);
        const float g = dbToGain (p.inGain());
        if (numIn > 0)
        {
            const float* in0 = buffer.getReadPointer (0);
            const float* in1 = numIn > 1 ? buffer.getReadPointer (1) : in0;
            for (int i = 0; i < n; ++i) mono[i] = 0.5f * (in0[i] + in1[i]) * g;
        }
        else std::fill (mono, mono + n, 0.0f);
        externalPitch = guitar.process (mono, n, gs,
                                        [this] (int key, float vel) { engine.noteOn (key, vel, vp); },
                                        [this] (int key) { engine.noteOff (key, vp); });
        uiInputLevel.store (guitar.inputLevel());
        uiDetected.store (guitar.active() ? guitar.detectedPitch() : -1.0f);
        uiConfidence.store (guitar.confidence());
    }

    // keep dry signal for mixing
    juce::AudioBuffer<float> dryCopy;
    float* dryL = nullptr; float* dryR = nullptr;
    if (isGuitar)
    {
        dryL = monoIn.getWritePointer (0); dryR = dryL;
    }
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
    if (buffer.getNumChannels() < 2) return;
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    // MIDI, sample accurate
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos) { engine.render (L + pos, R + pos, at - pos, vp, externalPitch); pos = at; }
        handleMidi (meta.getMessage());
    }
    if (pos < n) engine.render (L + pos, R + pos, n - pos, vp, externalPitch);
    midi.clear();

    if (isGuitar)
    {
        dryGain.target = p.inDry(); wetGain.target = p.inWet();
        for (int i = 0; i < n; ++i)
        {
            const float w = wetGain.next(), d = dryGain.next();
            const float dry = dryL[i] * d;
            L[i] = L[i] * w + dry; R[i] = R[i] * w + dryR[i] * d;
        }
    }

    fx.process (buffer, n, hostBpm());

    outGain.target = dbToGain (p.outGain());
    for (int i = 0; i < n; ++i)
    {
        const float g = outGain.next();
        L[i] = juce::jlimit (-1.5f, 1.5f, L[i] * g);
        R[i] = juce::jlimit (-1.5f, 1.5f, R[i] * g);
    }
    blockOutputDc (buffer, n);
    updateMeters (buffer, n);
}

juce::AudioProcessorEditor* VoiceProcessor::createEditor() { return new VoiceEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VoiceProcessor(); }
