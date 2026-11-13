#include "PianoEditor.h"

using namespace mint::ui;

static Theme pianoTheme()
{
    Theme t;
    t.accent = juce::Colour (0xffe0b25e);
    t.accent2 = juce::Colour (0xff6fa8ff);
    t.bgTop = juce::Colour (0xff1b1a19);
    t.bg = juce::Colour (0xff111111);
    t.panelHi = juce::Colour (0xff232220);
    t.panel = juce::Colour (0xff1b1a19);
    t.border = juce::Colour (0xff302e2b);
    t.control = juce::Colour (0xff2c2a27);
    return t;
}

static constexpr int kW = 1120, kH = 720;

PianoEditor::PianoEditor (PianoProcessor& p)
    : MintEditor (p, pianoTheme(), "Nocturne Piano", "Mintleaf Audio  |  sampled & modelled pianos", kW, kH, true, 21, 108),
      proc (p), display (p)
{
    auto& s = p.apvts;
    auto& b = body();
    auto knob = [this, &s] (const char* id, const char* label, bool small = false) { auto* k = new Knob (s, id, label, small); owned.add (k); return k; };

    b.addAndMakeVisible (modelPanel);
    b.addAndMakeVisible (pianoPanel);
    modelPanel.addAndMakeVisible (display);

    auto* aud = new Switch (s, "audience", "Audience view"); owned.add (aud);
    outItems = { knob ("tune", "Tuning", true), knob ("transpose", "Transpose", true), knob ("out_gain", "Output", true), aud };
    for (auto* c : outItems) modelPanel.addAndMakeVisible (c);

    pianoKnobs = { knob ("tone", "Tone"), knob ("hard", "Hardness"), knob ("dyn", "Dynamics"), knob ("vel", "Vel Curve"),
                   knob ("decay", "Sustain"), knob ("rel", "Release"), knob ("width", "Width"),
                   knob ("detune", "Unison"), knob ("stretch", "Stretch"), knob ("hnoise", "Hammer"), knob ("mech", "Mechanics"),
                   knob ("body", "Soundboard"), knob ("reson", "Resonance") };
    for (auto* c : pianoKnobs) pianoPanel.addAndMakeVisible (c);

    auto card = [this, &s, &b] (const char* title, const char* power) { auto* c = cards.add (new pui::FxCard (title, s, power)); b.addAndMakeVisible (c); return c; };
    auto k = [&s] (const char* id, const char* label) { return new Knob (s, id, label, true); };
    { auto* c = card ("EQ", "eq_on"); c->add (k ("eq_low", "Low")); c->add (k ("eq_mid", "Mid")); c->add (k ("eq_midf", "Freq")); c->add (k ("eq_high", "High")); }
    { auto* c = card ("Compressor", "cmp_on"); c->add (k ("cmp_thr", "Thresh")); c->add (k ("cmp_ratio", "Ratio")); c->add (k ("cmp_rel", "Release")); c->add (k ("cmp_mk", "Makeup")); }
    { auto* c = card ("Tape", "sat_on"); c->add (k ("sat_drive", "Drive")); c->add (k ("sat_tone", "Tone")); c->add (k ("sat_mix", "Mix")); }
    { auto* c = card ("Chorus", "cho_on"); c->add (k ("cho_rate", "Rate")); c->add (k ("cho_depth", "Depth")); c->add (k ("cho_mix", "Mix")); }
    { auto* c = card ("Phaser", "pha_on"); c->add (k ("pha_rate", "Rate")); c->add (k ("pha_depth", "Depth")); c->add (k ("pha_fb", "Feedback")); c->add (k ("pha_mix", "Mix")); }
    { auto* c = card ("Tremolo / Pan", "trm_on"); c->add (new Switch (s, "trm_pan", "Auto-Pan")); c->add (k ("trm_rate", "Rate")); c->add (k ("trm_depth", "Depth")); }
    { auto* c = card ("Delay", "dly_on"); c->add (new Switch (s, "dly_sync", "Sync")); c->add (new Choice (s, "dly_div", ""));
      c->add (k ("dly_time", "Time")); c->add (k ("dly_fb", "Feedback")); c->add (k ("dly_tone", "Tone")); c->add (k ("dly_mix", "Mix")); }
    { auto* c = card ("Reverb", "rev_on"); c->add (new Choice (s, "rev_type", "")); c->add (k ("rev_size", "Size")); c->add (k ("rev_decay", "Decay"));
      c->add (k ("rev_pre", "Pre-Dly")); c->add (k ("rev_damp", "Damp")); c->add (k ("rev_width", "Width")); c->add (k ("rev_mix", "Mix")); }

    layoutBody();
}

void PianoEditor::layoutBody()
{
    const int pad = 10, gap = 8;
    int y = 8;
    const int row1 = 214;
    modelPanel.setBounds (pad, y, 400, row1);
    {
        auto r = modelPanel.content();
        display.setBounds (r.removeFromTop (104));
        r.removeFromTop (2);
        auto sw = r.removeFromRight (120);
        outItems[3]->setBounds (sw.withSizeKeepingCentre (120, 26));
        const int w = r.getWidth() / 3;
        for (int i = 0; i < 3; ++i) outItems[(size_t) i]->setBounds (r.removeFromLeft (w));
    }
    pianoPanel.setBounds (pad + 400 + gap, y, kW - 2 * pad - 400 - gap, row1);
    {
        auto r = pianoPanel.content().reduced (0, 2);
        const int cols = 7;
        const int w = r.getWidth() / cols, h = r.getHeight() / 2;
        for (size_t i = 0; i < pianoKnobs.size(); ++i)
            pianoKnobs[i]->setBounds (r.getX() + (int) (i % cols) * w, r.getY() + (int) (i / cols) * h, w, h);
    }
    y += row1 + gap;

    const int fxH = bodyBounds().getHeight() - y - 8;
    const int rowH = (fxH - gap) / 2;
    const int cw = (kW - 2 * pad - 3 * gap) / 4;
    for (int i = 0; i < cards.size(); ++i)
        cards[i]->setBounds (pad + (i % 4) * (cw + gap), y + (i / 4) * (rowH + gap), cw, rowH);
}
