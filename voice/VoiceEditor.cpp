#include "VoiceEditor.h"

using namespace mint::ui;

static Theme voiceTheme()
{
    Theme t;
    if (VoiceProcessor::isGuitar) { t.accent = juce::Colour (0xff3fd0c9); t.accent2 = juce::Colour (0xffff5fa2); }
    else { t.accent = juce::Colour (0xffff5fa2); t.accent2 = juce::Colour (0xff8f7bff); }
    return t;
}

static constexpr int kW = 1120;
static constexpr int kH = VoiceProcessor::isGuitar ? 790 : 720;

VoiceEditor::VoiceEditor (VoiceProcessor& p)
    : MintEditor (p, voiceTheme(), VoiceProcessor::isGuitar ? "LALAPI Guitar" : "LALAPI Voice",
                  VoiceProcessor::isGuitar ? "Mintleaf Audio  |  guitar-to-voice" : "Mintleaf Audio  |  singing synth",
                  kW, kH, ! VoiceProcessor::isGuitar, 36, 96),
      proc (p), strip (p), display (p)
{
    auto& s = p.apvts;
    auto& b = body();
    auto knob = [this, &s] (const char* id, const char* label) { auto* k = new Knob (s, id, label); owned.add (k); return k; };

    for (auto* pn : { &lyricsPanel, &voicePanel, &pitchPanel, &envPanel, &playPanel }) b.addAndMakeVisible (pn);
    fxPanel = std::make_unique<FxPanel> (s, VoiceProcessor::fxModules);
    b.addAndMakeVisible (*fxPanel);
    b.addAndMakeVisible (display);

    // lyrics
    lyricsEdit.setFont (jpFont (18.0f));
    lyricsEdit.setMultiLine (false);
    lyricsEdit.setReturnKeyStartsNewLine (false);
    lyricsEdit.setText (proc.getLyrics(), false);
    lyricsEdit.applyFontToAllText (cjkFont (18.0f, proc.getLyrics()));
    lyricsEdit.setIndents (10, 7);
    lyricsEdit.setTextToShowWhenEmpty ("Korean / Japanese / English lyrics, e.g.  la la pi pi", juce::Colour (0xff5d6470));
    lyricsEdit.setTooltip ("Each new note sings the next syllable. Romaji (la pi ka), hiragana or katakana.");
    lyricsEdit.onTextChange = [this] { lyricsEdit.applyFontToAllText (cjkFont (18.0f, lyricsEdit.getText())); proc.setLyrics (lyricsEdit.getText()); };
    lyricsArea.addAndMakeVisible (lyricsEdit);
    lyricsArea.addAndMakeVisible (strip);
    lyrMode = std::make_unique<Choice> (s, "lyr_mode", "");
    lyricsArea.addAndMakeVisible (*lyrMode);
    resetBtn.setTooltip ("Restart the lyric sequence from the first syllable");
    resetBtn.onClick = [this] { proc.requestLyricReset(); };
    lyricsArea.addAndMakeVisible (resetBtn);
    phraseUi = std::make_unique<PhraseControls> (s, [this] { return proc.engine.uiSyl.load(); }, lyricsArea);
    lyricsPanel.addAndMakeVisible (*phraseUi);

    voiceKnobs = { knob ("v_size", "Size"), knob ("v_body", "Body"), knob ("v_blend", "Vowel Blend"), knob ("v_tension", "Tension"), knob ("v_breath", "Breath"), knob ("v_bright", "Bright"),
                   knob ("v_cons", "Consonant"), knob ("v_conslen", "Cons. Len"), knob ("v_human", "Humanize") };
    for (auto* c : voiceKnobs) voicePanel.addAndMakeVisible (c);
    toneChoice = std::make_unique<Choice> (s, "v_tone", "");
    toneChoice->box.setTooltip ("Voice tone: Natural / Power / Dark / Husky / Falsetto");
    voicePanel.addAndMakeVisible (*toneChoice);
    pitchKnobs = { knob ("p_bounce", "Bounce"), knob ("p_glide", "Glide"), knob ("p_scoop", "Scoop"), knob ("p_fall", "Fall"),
                   knob ("p_vibrate", "Vib Rate"), knob ("p_vibdepth", "Vib Depth"), knob ("p_vibdelay", "Vib Delay") };
    for (auto* c : pitchKnobs) pitchPanel.addAndMakeVisible (c);
    vibSwitch = std::make_unique<Switch> (s, "p_vibon", "Vibrato");
    vibSwitch->setTooltip ("Vibrato on / off (the mod wheel still adds vibrato when off)");
    vibSwitch->onStateChange = [this] { const bool on = vibSwitch->getToggleState(); for (int i = 4; i < 7; ++i) pitchKnobs[(size_t) i]->setAlpha (on ? 1.0f : 0.4f); };
    vibSwitch->onStateChange();
    pitchPanel.addAndMakeVisible (*vibSwitch);
    envKnobs = { knob ("e_punch", "Punch"), knob ("e_att", "Attack"), knob ("e_dec", "Decay"), knob ("e_sus", "Sustain"), knob ("e_rel", "Release"), knob ("e_vel", "Velocity") };
    outKnob = knob ("out_gain", "Output");
    if (VoiceProcessor::isGuitar) envKnobs.push_back (outKnob);
    for (auto* c : envKnobs) envPanel.addAndMakeVisible (c);

    if (VoiceProcessor::isGuitar)
    {
        auto* q = new Choice (s, "in_quant", "Pitch Snap"); owned.add (q);
        auto* k = new Choice (s, "in_key", "Key"); owned.add (k);
        auto* rt = new Switch (s, "in_retrig", "Syllable per note"); owned.add (rt);
        playItems = { q, k, rt, knob ("in_gain", "Input"), knob ("in_gate", "Gate"), knob ("in_sens", "Pluck Sens"), knob ("in_oct", "Octave"),
                      knob ("in_follow", "Bend Follow"), knob ("in_dry", "Dry"), knob ("in_wet", "Voice") };
    }
    else
    {
        auto* m = new Choice (s, "play_mode", "Mode"); owned.add (m);
        auto* a = new Switch (s, "play_art", "Legato syllables"); owned.add (a);
        auto* cb = new Choice (s, "ens_bass", "Chord Bass"); owned.add (cb);
        playItems = { m, cb, a, knob ("ens_focus", "Focus"), knob ("ens_bass_lvl", "Bass Lvl"), knob ("play_oct", "Octave"), knob ("play_bend", "Bend"), knob ("play_spread", "Spread"), outKnob };
    }
    for (auto* c : playItems) playPanel.addAndMakeVisible (c);

    lyricSync.e = this;
    lyricSync.startTimerHz (5);
    layoutBody();
}

VoiceEditor::~VoiceEditor() { lyricSync.stopTimer(); }

void VoiceEditor::LyricSync::timerCallback()
{
    if (e->lyricsEdit.hasKeyboardFocus (true)) return;
    const auto cur = e->proc.getLyrics();
    if (cur != e->lyricsEdit.getText()) { e->lyricsEdit.setText (cur, false); e->lyricsEdit.applyFontToAllText (mint::ui::cjkFont (18.0f, cur)); }
}

static void knobRow (const std::vector<juce::Component*>& comps, juce::Rectangle<int> area)
{
    if (comps.empty()) return;
    const int w = std::min (86, area.getWidth() / (int) comps.size());
    auto r = area.withSizeKeepingCentre (w * (int) comps.size(), area.getHeight());
    for (auto* c : comps) c->setBounds (r.removeFromLeft (w).reduced (2, 0));
}

void VoiceEditor::layoutBody()
{
    const bool g = VoiceProcessor::isGuitar;
    const int pad = 10, gap = 8;
    int y = 8;
    const int row1 = g ? 214 : 226;

    lyricsPanel.setBounds (pad, y, 600, row1);
    display.setBounds (pad + 600 + gap, y, kW - 2 * pad - 600 - gap, row1);
    phraseUi->setBounds (lyricsPanel.content().withTrimmedTop (2));
    {
        auto r = lyricsArea.getLocalBounds();
        if (r.isEmpty()) r = phraseUi->getLocalBounds().withTrimmedTop (66);
        r = juce::Rectangle<int> (0, 0, r.getWidth(), r.getHeight());
        lyricsEdit.setBounds (r.removeFromTop (32));
        r.removeFromTop (4);
        auto bottom = r.removeFromBottom (30);
        strip.setBounds (r.reduced (0, 2));
        resetBtn.setBounds (bottom.removeFromRight (90).reduced (2, 2));
        lyrMode->setBounds (bottom.removeFromRight (150).reduced (2, 0));
    }
    y += row1 + gap;

    auto playLayout = [this] (juce::Rectangle<int> r) {
        std::vector<juce::Component*> side, knobs;
        for (auto* c : playItems) (dynamic_cast<Knob*> (c) ? knobs : side).push_back (c);
        auto col = r.removeFromLeft (VoiceProcessor::isGuitar ? 150 : 132);
        const int h = std::min (46, col.getHeight() / std::max<int> (1, (int) side.size()));
        for (auto* c : side) c->setBounds (col.removeFromTop (h).reduced (2, 3));
        knobRow (knobs, r);
    };

    if (! g)
    {
        const int rowH = 166;
        voicePanel.setBounds (pad, y, 560, rowH);
        toneChoice->setBounds (560 - 140, 3, 130, 22);
        pitchPanel.setBounds (pad + 560 + gap, y, kW - 2 * pad - 560 - gap, rowH);
        knobRow (voiceKnobs, voicePanel.content().reduced (0, 4));
        knobRow (pitchKnobs, pitchPanel.content().reduced (0, 4));
        vibSwitch->setBounds (pitchPanel.getWidth() - 120, 3, 110, 22);
        y += rowH + gap;
        envPanel.setBounds (pad, y, 300, rowH);
        playPanel.setBounds (pad + 300 + gap, y, 450, rowH);
        fxPanel->setBounds (pad + 300 + gap + 450 + gap, y, kW - 2 * pad - 300 - 450 - 2 * gap, rowH);
        knobRow (envKnobs, envPanel.content().reduced (0, 4));
        playLayout (playPanel.content());
    }
    else
    {
        const int rowH = 160;
        playPanel.setBounds (pad, y, kW - 2 * pad, rowH);
        playLayout (playPanel.content());
        y += rowH + gap;
        voicePanel.setBounds (pad, y, 540, rowH);
        toneChoice->setBounds (540 - 140, 3, 130, 22);
        pitchPanel.setBounds (pad + 540 + gap, y, kW - 2 * pad - 540 - gap, rowH);
        knobRow (voiceKnobs, voicePanel.content().reduced (0, 4));
        knobRow (pitchKnobs, pitchPanel.content().reduced (0, 4));
        vibSwitch->setBounds (pitchPanel.getWidth() - 120, 3, 110, 22);
        y += rowH + gap;
        const int last = bodyBounds().getHeight() - y - 8;
        envPanel.setBounds (pad, y, 450, last);
        fxPanel->setBounds (pad + 450 + gap, y, kW - 2 * pad - 450 - gap, last);
        knobRow (envKnobs, envPanel.content().reduced (0, 4));
    }
}
