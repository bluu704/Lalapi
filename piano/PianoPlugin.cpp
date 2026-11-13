#include "PianoPlugin.h"
#include "PianoEditor.h"
#include "PianoData.h"

using namespace mint;

static juce::StringArray modelNames()
{
    juce::StringArray s;
    for (int i = 0; i < piano::NumModels; ++i) s.add (piano::models()[i].name);
    return s;
}

static std::vector<FactoryPreset> makeFactory()
{
    std::vector<FactoryPreset> f;
    f.push_back ({ "Grand Piano Hall", "Sampled", { { "model", 8 }, { "rev_type", 3 }, { "rev_mix", 0.22f }, { "rev_decay", 2.4f } } });
    f.push_back ({ "Grand Piano Studio", "Sampled", { { "model", 8 }, { "rev_type", 0 }, { "rev_mix", 0.12f } } });
    f.push_back ({ "Bright Pop Grand", "Sampled", { { "model", 9 }, { "cmp_on", 1 }, { "cmp_thr", -18 }, { "cmp_ratio", 2.2f }, { "cmp_att", 25 }, { "rev_type", 0 }, { "rev_mix", 0.14f } } });
    f.push_back ({ "Ballad Grand", "Sampled", { { "model", 8 }, { "tone", -0.35f }, { "rev_type", 3 }, { "rev_mix", 0.3f }, { "rev_decay", 3.2f } } });
    f.push_back ({ "Saloon Honky-Tonk", "Sampled", { { "model", 10 }, { "rev_type", 0 }, { "rev_mix", 0.14f } } });
    f.push_back ({ "Stage Electric Grand", "Sampled Keys", { { "model", 11 }, { "cho_on", 1 }, { "cho_mix", 0.25f }, { "rev_type", 0 }, { "rev_mix", 0.14f } } });
    f.push_back ({ "Tine EP Sampled", "Sampled Keys", { { "model", 12 }, { "trm_on", 1 }, { "trm_pan", 1 }, { "trm_rate", 4.0f }, { "trm_depth", 0.35f }, { "rev_type", 2 }, { "rev_mix", 0.16f } } });
    f.push_back ({ "Suitcase EP Sampled", "Sampled Keys", { { "model", 13 }, { "pha_on", 1 }, { "pha_rate", 0.35f }, { "pha_mix", 0.45f }, { "rev_mix", 0.16f } } });
    f.push_back ({ "Baroque Harpsichord", "Sampled Keys", { { "model", 14 }, { "rev_type", 1 }, { "rev_mix", 0.22f } } });
    f.push_back ({ "Funky Clavinet", "Sampled Keys", { { "model", 15 }, { "cmp_on", 1 }, { "cmp_thr", -20 }, { "rev_mix", 0.08f } } });
    f.push_back ({ "Celesta Sampled", "Sampled Keys", { { "model", 16 }, { "rev_type", 3 }, { "rev_mix", 0.3f } } });
    f.push_back ({ "Music Box Sampled", "Sampled Keys", { { "model", 17 }, { "dly_on", 1 }, { "dly_mix", 0.18f }, { "rev_type", 4 }, { "rev_mix", 0.35f } } });
    f.push_back ({ "Concert Grand Hall", "Modelled", { { "model", 0 }, { "rev_type", 3 }, { "rev_mix", 0.24f }, { "rev_decay", 2.6f } } });
    f.push_back ({ "Concert Grand Dry", "Modelled", { { "model", 0 }, { "rev_on", 0 } } });
    f.push_back ({ "Studio Pop Grand", "Modelled", { { "model", 1 }, { "cmp_on", 1 }, { "cmp_thr", -18 }, { "cmp_ratio", 2.2f }, { "cmp_att", 25 }, { "cmp_rel", 220 }, { "eq_on", 1 }, { "eq_high", 1.5f }, { "eq_low", -1.5f }, { "rev_type", 0 }, { "rev_mix", 0.16f } } });
    f.push_back ({ "Rock Piano", "Modelled", { { "model", 1 }, { "hard", 0.45f }, { "sat_on", 1 }, { "sat_drive", 9 }, { "cmp_on", 1 }, { "cmp_thr", -24 }, { "cmp_ratio", 4.5f }, { "rev_type", 0 }, { "rev_mix", 0.12f } } });
    f.push_back ({ "Dark Ballad", "Modelled", { { "model", 5 }, { "rev_type", 3 }, { "rev_mix", 0.3f }, { "rev_decay", 3.4f } } });
    f.push_back ({ "Film Score Piano", "Modelled", { { "model", 5 }, { "width", 1.0f }, { "rev_type", 4 }, { "rev_mix", 0.38f }, { "rev_decay", 5.5f }, { "rev_pre", 35 }, { "reson", 0.6f } } });
    f.push_back ({ "Vintage Upright", "Upright", { { "model", 2 }, { "rev_type", 1 }, { "rev_mix", 0.18f } } });
    f.push_back ({ "Lo-Fi Upright", "Upright", { { "model", 2 }, { "sat_on", 1 }, { "sat_drive", 10 }, { "sat_tone", 5500 }, { "cho_on", 1 }, { "cho_depth", 0.2f }, { "cho_mix", 0.25f }, { "eq_on", 1 }, { "eq_low", -3 }, { "rev_type", 0 }, { "rev_mix", 0.2f } } });
    f.push_back ({ "Honky-Tonk Saloon", "Upright", { { "model", 4 }, { "rev_type", 0 }, { "rev_mix", 0.14f } } });
    f.push_back ({ "Felt Piano Intimate", "Felt", { { "model", 3 }, { "rev_type", 0 }, { "rev_mix", 0.16f }, { "width", 0.5f } } });
    f.push_back ({ "Felt Dreams", "Felt", { { "model", 3 }, { "rev_type", 4 }, { "rev_mix", 0.42f }, { "rev_decay", 6.0f }, { "dly_on", 1 }, { "dly_mix", 0.16f }, { "dly_div", 6 } } });
    f.push_back ({ "Tine EP Classic", "Electric", { { "model", 6 }, { "trm_on", 1 }, { "trm_pan", 1 }, { "trm_rate", 4.2f }, { "trm_depth", 0.45f }, { "rev_type", 2 }, { "rev_mix", 0.15f } } });
    f.push_back ({ "EP Phaser Funk", "Electric", { { "model", 6 }, { "hard", 0.4f }, { "pha_on", 1 }, { "pha_rate", 0.4f }, { "pha_mix", 0.6f }, { "cmp_on", 1 }, { "rev_mix", 0.12f } } });
    f.push_back ({ "EP Chorus Ballad", "Electric", { { "model", 6 }, { "hard", -0.4f }, { "cho_on", 1 }, { "cho_mix", 0.5f }, { "rev_type", 3 }, { "rev_mix", 0.26f } } });
    f.push_back ({ "Celesta Sparkle", "Bells", { { "model", 7 }, { "transpose", 12 }, { "rev_type", 2 }, { "rev_mix", 0.28f } } });
    f.push_back ({ "Music Box Dream", "Bells", { { "model", 7 }, { "transpose", 12 }, { "dly_on", 1 }, { "dly_mix", 0.22f }, { "rev_type", 4 }, { "rev_mix", 0.4f } } });
    return f;
}

params::Layout PianoProcessor::createLayout()
{
    using namespace params;
    Layout l;
    addChoice (l, "model", "Piano Model", modelNames(), 8);
    addFloat (l, "tone", "Tone", -1, 1, 0, "", 2);
    addFloat (l, "hard", "Hammer Hardness", -1, 1, 0, "", 2);
    addFloat (l, "dyn", "Dynamic Range", 10, 60, 36, "dB", 0);
    addFloat (l, "vel", "Velocity Curve", 0.4f, 2.5f, 1.0f, "", 2, 1.0f);
    addFloat (l, "decay", "Sustain Time", 0.3f, 2.5f, 1.0f, "x", 2, 1.0f);
    addFloat (l, "rel", "Damper Release", 0.3f, 3.0f, 1.0f, "x", 2, 1.0f);
    addFloat (l, "detune", "Unison Detune", 0, 3, 1, "x", 2);
    addFloat (l, "stretch", "Stretch Tuning", 0, 2, 1, "x", 2);
    addFloat (l, "hnoise", "Hammer Noise", 0, 2, 1, "x", 2);
    addFloat (l, "mech", "Mechanics Noise", 0, 2, 1, "x", 2);
    addFloat (l, "body", "Soundboard", 0, 1, 0.4f, "%");
    addFloat (l, "reson", "Pedal Resonance", 0, 1, 0.3f, "%");
    addFloat (l, "width", "Stereo Width", 0, 1, 0.7f, "%");
    addBool (l, "audience", "Audience Perspective", false);
    addFloat (l, "tune", "Tuning A4", 415, 466, 440, "Hz", 1);
    addInt (l, "transpose", "Transpose", -24, 24, 0, "st");
    addFloat (l, "out_gain", "Output", -24, 12, 0, "dB", 1);
    FxRack::Defaults d; d.reverbMix = 0.2f; d.reverbType = 3; d.reverbDecay = 2.4f; d.reverbSize = 0.6f;
    FxRack::addParams (l, fxModules, d);
    return l;
}

PianoProcessor::PianoProcessor()
    : MintProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true), createLayout(), "Nocturne Piano", true, true)
{
    auto& s = apvts;
    p.model.bind (s, "model"); p.tone.bind (s, "tone"); p.hard.bind (s, "hard"); p.dyn.bind (s, "dyn"); p.vel.bind (s, "vel");
    p.decay.bind (s, "decay"); p.rel.bind (s, "rel"); p.detune.bind (s, "detune"); p.stretch.bind (s, "stretch");
    p.hnoise.bind (s, "hnoise"); p.mech.bind (s, "mech"); p.body.bind (s, "body"); p.reson.bind (s, "reson"); p.width.bind (s, "width");
    p.audience.bind (s, "audience"); p.tune.bind (s, "tune"); p.transpose.bind (s, "transpose"); p.out.bind (s, "out_gain");
    fx.attach (apvts, fxModules);
    sampleBank.parse (PianoData::KeysSamples_bin, (size_t) PianoData::KeysSamples_binSize);
    engine.setSampleBank (&sampleBank);
    initPresets (makeFactory());
}

void PianoProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    prepareMonoScratch (samplesPerBlock);
    prepareOutputDc (sampleRate);
    sr = sampleRate;
    engine.prepare ((float) sampleRate);
    fx.prepare (sampleRate, samplesPerBlock);
    loadedModel = p.model.i();
    body.build (loadedModel, (float) sampleRate);
    wetBuf.setSize (2, samplesPerBlock);
    resonance.prepare ((float) sampleRate);
    for (auto& ch : voicing)
    {
        ch[0].set (mint::Biquad::LowShelf, 90.0f, 0.7f, -1.5f, (float) sampleRate);
        ch[1].set (mint::Biquad::Peak, 320.0f, 1.0f, 0.0f, (float) sampleRate);
        ch[2].set (mint::Biquad::Peak, 3300.0f, 0.9f, -1.0f, (float) sampleRate);
        ch[3].set (mint::Biquad::HighShelf, 10000.0f, 0.7f, 0.0f, (float) sampleRate);
        for (auto& b : ch) b.reset();
    }
    sideLow.set (mint::Biquad::LowPass, 200.0f, 0.7f, 0, (float) sampleRate); sideLow.reset();
    for (auto& h : resHp) { h.set (mint::Biquad::HighPass, 160.0f, 0.7f, 0, (float) sampleRate); h.reset(); }
    dryBuf.setSize (2, samplesPerBlock);
    resBuf.setSize (2, samplesPerBlock);
    for (auto* sm : { &outGain, &bodyMix, &resMix, &pedalSm }) sm->setTime (40.0f, (float) sampleRate);
    pedalSm.setTime (150.0f, (float) sampleRate);
    outGain.reset (dbToGain (p.out())); bodyMix.reset (p.body()); resMix.reset (0); pedalSm.reset (0);
    setLatencySamples (0);
}

void PianoProcessor::readParams()
{
    pp.model = p.model.i(); pp.tone = p.tone(); pp.hardness = p.hard(); pp.dynamics = p.dyn(); pp.velCurve = p.vel();
    pp.decay = p.decay(); pp.release = p.rel(); pp.detune = p.detune(); pp.stretch = p.stretch();
    pp.hammerNoise = p.hnoise(); pp.mechNoise = p.mech(); pp.width = p.width(); pp.audience = p.audience.on();
    pp.a4 = p.tune(); pp.transpose = (float) p.transpose.i(); pp.softPedal = soft;
}

void PianoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    if (processMonoViaStereo (buffer, midi)) return;
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    readParams();
    if (pp.model != loadedModel) { loadedModel = pp.model; body.build (loadedModel, (float) sr); }

    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    buffer.clear();
    if (buffer.getNumChannels() < 2) return;
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos) { engine.render (L + pos, R + pos, at - pos); pos = at; }
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), pp);
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber(), pp);
        else if (m.isControllerOfType (64)) engine.setSustain (m.getControllerValue() >= 64, pp);
        else if (m.isControllerOfType (67)) { soft = m.getControllerValue() >= 64; pp.softPedal = soft; }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff (pp);
    }
    if (pos < n) engine.render (L + pos, R + pos, n - pos);
    midi.clear();
    uiSustain.store (engine.sustainDown());

    // soundboard body (convolution) mixed with the direct sound
    const auto& M = piano::models()[juce::jlimit (0, piano::NumModels - 1, pp.model)];
    if (dryBuf.getNumSamples() < n) { dryBuf.setSize (2, n, false, false, true); resBuf.setSize (2, n, false, false, true); }
    for (int c = 0; c < 2; ++c) dryBuf.copyFrom (c, 0, buffer, c, 0, n);
    if (wetBuf.getNumSamples() < n) wetBuf.setSize (2, n, false, false, true);
    body.process (dryBuf.getReadPointer (0), dryBuf.getReadPointer (1), wetBuf.getWritePointer (0), wetBuf.getWritePointer (1), n);
    const float* bl = wetBuf.getReadPointer (0);
    const float* br = wetBuf.getReadPointer (1);
    bodyMix.target = M.type == 1 ? 0.0f : (M.type == 3 ? p.body() * 0.25f : p.body());
    const float* dl = dryBuf.getReadPointer (0);
    const float* dr = dryBuf.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        const float b = bodyMix.next();
        L[i] = dl[i] * (1.0f - 0.25f * b) + bl[i] * b;
        R[i] = dr[i] * (1.0f - 0.25f * b) + br[i] * b;
    }

    // sympathetic / pedal resonance
    const float rAmt = M.type == 1 ? 0.0f : p.reson();
    pedalSm.target = engine.sustainDown() ? 1.0f : 0.0f;
    resonance.setParams (0.28f, 1.6f + 2.4f * rAmt, 3200.0f, 0.0f, 1.0f, 70.0f, 0.92f, 0.12f, 0.6f);
    {
        float* hl = dryBuf.getWritePointer (0); float* hr = dryBuf.getWritePointer (1);
        for (int i = 0; i < n; ++i) { hl[i] = resHp[0].process (L[i]); hr[i] = resHp[1].process (R[i]); }
        resonance.process (hl, hr, resBuf.getWritePointer (0), resBuf.getWritePointer (1), n);
    }
    const float* rl = resBuf.getReadPointer (0);
    const float* rr = resBuf.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        const float ped = pedalSm.next();
        resMix.target = rAmt * (0.12f + 0.88f * ped) * 0.45f;
        const float m = resMix.next();
        L[i] += rl[i] * m; R[i] += rr[i] * m;
    }

    for (int c = 0; c < 2 && M.type != 3; ++c)
    {
        float* d = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i) d[i] = voicing[c][3].process (voicing[c][2].process (voicing[c][1].process (voicing[c][0].process (d[i]))));
    }
    // focus the low end: remove stereo spread below ~200 Hz
    for (int i = 0; i < n; ++i)
    {
        const float m = 0.5f * (L[i] + R[i]), sd = 0.5f * (L[i] - R[i]);
        const float sdo = sd - sideLow.process (sd);
        L[i] = m + sdo; R[i] = m - sdo;
    }
    fx.process (buffer, n, hostBpm());
    blockOutputDc (buffer, n);

    outGain.target = dbToGain (p.out());
    auto limit = [] (float x) {
        const float a = std::abs (x);
        return a < 0.85f ? x : std::copysign (0.85f + 0.15f * std::tanh ((a - 0.85f) / 0.15f), x);
    };
    for (int i = 0; i < n; ++i)
    {
        const float g = outGain.next();
        L[i] = limit (L[i] * g); R[i] = limit (R[i] * g);
    }
    updateMeters (buffer, n);
}

juce::AudioProcessorEditor* PianoProcessor::createEditor() { return new PianoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PianoProcessor(); }
