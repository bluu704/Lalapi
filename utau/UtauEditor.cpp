#include "UtauEditor.h"

using namespace mint::ui;

static Theme utauTheme()
{
    Theme t;
    t.accent = juce::Colour (0xffe8465f);
    t.accent2 = juce::Colour (0xff7ff5e6);
    return t;
}

static constexpr int kW = 1180, kH = 760;

UtauEditor::UtauEditor (UtauProcessor& p)
    : MintEditor (p, utauTheme(), "UTA Stomp", "Mintleaf Audio  |  UTAU vocal pedal", kW, kH, false), proc (p), pedal (p), strip (p)
{
    auto& s = p.apvts;
    auto& b = body();
    auto knob = [this, &s] (const char* id, const char* label) { auto* k = new Knob (s, id, label); owned.add (k); return k; };
    auto choice = [this, &s] (const char* id, const char* label) { auto* c = new Choice (s, id, label); owned.add (c); return c; };

    b.addAndMakeVisible (pedal);
    for (auto* pn : { &vbPanel, &lyricsPanel, &inputPanel, &voicePanel, &mixPanel }) b.addAndMakeVisible (pn);
    fxPanel = std::make_unique<FxPanel> (s, UtauProcessor::fxModules);
    b.addAndMakeVisible (*fxPanel);

    // voicebank
    loadBtn.onClick = [this] { chooseFolder(); };
    loadBtn.setTooltip ("Choose a UTAU voicebank folder (the one containing oto.ini), e.g. Kasane Teto");
    unloadBtn.onClick = [this] { proc.unloadVoicebank(); };
    unloadBtn.setTooltip ("Unload the voicebank and use the built-in formant voice");
    vbName.setFont (jpFont (20.0f).boldened());
    vbStatus.setFont (jpFont (14.0f));
    vbStatus.setColour (juce::Label::textColourId, juce::Colour (0xff9aa3b2));
    vbStatus.setMinimumHorizontalScale (0.7f);
    for (auto* c : std::initializer_list<juce::Component*> { &loadBtn, &unloadBtn, &vbName, &vbStatus }) vbPanel.addAndMakeVisible (c);

    // lyrics
    lyricsEdit.setFont (jpFont (19.0f));
    lyricsEdit.setText (proc.getLyrics(), false);
    lyricsEdit.setIndents (10, 6);
    lyricsEdit.setTextToShowWhenEmpty (juce::String (juce::CharPointer_UTF8 ("lyrics: かな / 한글 / English")), juce::Colour (0xff5d6470));
    lyricsEdit.onTextChange = [this] { lyricsEdit.applyFontToAllText (cjkFont (19.0f, lyricsEdit.getText())); proc.setLyrics (lyricsEdit.getText()); };
    lyricsArea.addAndMakeVisible (lyricsEdit);
    lyricsArea.addAndMakeVisible (strip);
    resetBtn.onClick = [this] { proc.requestLyricReset(); };
    resetBtn.setTooltip ("Restart lyrics from the first syllable");
    lyricsArea.addAndMakeVisible (resetBtn);
    lyricItems = { choice ("lyr_mode", "") };
    for (auto* c : lyricItems) lyricsArea.addAndMakeVisible (c);
    phraseUi = std::make_unique<PhraseControls> (s, [this] { return proc.engine.uiSyl.load(); }, lyricsArea);
    lyricsPanel.addAndMakeVisible (*phraseUi);

    inputItems = { choice ("in_src", "Trigger"), choice ("in_quant", "Pitch Snap"), choice ("in_key", "Key"),
                   knob ("in_gain", "Input"), knob ("in_gate", "Gate"), knob ("in_sens", "Pluck"), knob ("in_oct", "Octave"), knob ("in_follow", "Bend") };
    for (auto* c : inputItems) inputPanel.addAndMakeVisible (c);
    voiceItems = { knob ("u_formant", "Formant"), knob ("u_cons", "Cons. Speed"), knob ("u_glide", "Glide"),
                   knob ("u_vibdepth", "Vib Depth"), knob ("u_vibrate", "Vib Rate"), knob ("u_vibdelay", "Vib Delay") };
    for (auto* c : voiceItems) voicePanel.addAndMakeVisible (c);
    vibSwitch = std::make_unique<Switch> (s, "u_vibon", "Vibrato");
    vibSwitch->setTooltip ("Vibrato on / off (the mod wheel still adds vibrato when off)");
    vibSwitch->onStateChange = [this] { const bool on = vibSwitch->getToggleState(); for (int i = 3; i < 6; ++i) voiceItems[(size_t) i]->setAlpha (on ? 1.0f : 0.4f); };
    vibSwitch->onStateChange();
    voicePanel.addAndMakeVisible (*vibSwitch);
    auto* retrig = new Switch (s, "in_retrig", "Syllable per note"); owned.add (retrig);
    mixItems = { choice ("u_mode", "Mode"), retrig, knob ("e_punch", "Punch"), knob ("e_att", "Attack"), knob ("e_rel", "Release"), knob ("out_gain", "Output") };
    for (auto* c : mixItems) mixPanel.addAndMakeVisible (c);

    startTimerHz (6);
    timerCallback();
    layoutBody();
}

UtauEditor::~UtauEditor() { stopTimer(); }

void UtauEditor::chooseFolder()
{
    auto start = juce::File (proc.apvts.state["voicebank"].toString());
    if (! start.isDirectory()) start = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> ("Choose a UTAU voicebank folder (contains oto.ini)", start);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& fc) {
                              auto f = fc.getResult();
                              if (f.existsAsFile()) f = f.getParentDirectory(); // user picked oto.ini itself
                              if (f.isDirectory()) proc.loadVoicebank (f);
                          });
}

void UtauEditor::timerCallback()
{
    auto vb = proc.voicebank();
    vbName.setText (vb ? vb->name : juce::String ("Built-in formant voice"), juce::dontSendNotification);
    auto st = proc.voicebankStatus();
    if (proc.isLoading()) st = "Loading... " + juce::String (juce::roundToInt (proc.loadProgress() * 100.0f)) + " %";
    vbStatus.setText (st, juce::dontSendNotification);
    unloadBtn.setEnabled (vb != nullptr);
    if (! lyricsEdit.hasKeyboardFocus (true) && lyricsEdit.getText() != proc.getLyrics())
        lyricsEdit.setText (proc.getLyrics(), false);
}

static void row (const std::vector<juce::Component*>& comps, juce::Rectangle<int> area, int sideW)
{
    std::vector<juce::Component*> side, knobs;
    for (auto* c : comps) (dynamic_cast<Knob*> (c) ? knobs : side).push_back (c);
    if (! side.empty())
    {
        auto col = area.removeFromLeft (sideW);
        const int h = std::min (46, col.getHeight() / (int) side.size());
        for (auto* c : side) c->setBounds (col.removeFromTop (h).reduced (2, 3));
        area.removeFromLeft (6);
    }
    if (knobs.empty()) return;
    const int w = std::min (80, area.getWidth() / (int) knobs.size());
    auto r = area.withSizeKeepingCentre (w * (int) knobs.size(), area.getHeight());
    for (auto* c : knobs) c->setBounds (r.removeFromLeft (w).reduced (1, 0));
}

void UtauEditor::layoutBody()
{
    const int pad = 10, gap = 8;
    const int bh = bodyBounds().getHeight();
    pedal.setBounds (pad, 6, 340, bh - 12);
    const int x = pad + 340 + 12, w = kW - x - pad;
    int y = 8;

    vbPanel.setBounds (x, y, w, 106);
    {
        auto r = vbPanel.content();
        auto btns = r.removeFromRight (170);
        loadBtn.setBounds (btns.removeFromTop (r.getHeight() / 2).reduced (2));
        unloadBtn.setBounds (btns.reduced (2));
        vbName.setBounds (r.removeFromTop (30));
        vbStatus.setBounds (r);
    }
    y += 106 + gap;

    lyricsPanel.setBounds (x, y, w, 210);
    phraseUi->setBounds (lyricsPanel.content().withTrimmedTop (2));
    {
        auto r = lyricsArea.getLocalBounds();
        lyricsEdit.setBounds (r.removeFromTop (32));
        r.removeFromTop (4);
        auto bottom = r.removeFromBottom (30);
        strip.setBounds (r.reduced (0, 2));
        resetBtn.setBounds (bottom.removeFromRight (90).reduced (2, 2));
        lyricItems[0]->setBounds (bottom.removeFromRight (150).reduced (2, 0));
    }
    y += 210 + gap;

    const int rowH = 168;
    inputPanel.setBounds (x, y, 420, rowH);
    row (inputItems, inputPanel.content(), 120);
    voicePanel.setBounds (x + 420 + gap, y, w - 420 - gap, rowH);
    row (voiceItems, voicePanel.content(), 0);
    vibSwitch->setBounds (voicePanel.getWidth() - 120, 3, 110, 22);
    y += rowH + gap;

    const int last = bh - y - 8;
    mixPanel.setBounds (x, y, 330, last);
    row (mixItems, mixPanel.content(), 130);
    fxPanel->setBounds (x + 330 + gap, y, w - 330 - gap, last);
}
