// Mintleaf Audio - UTA Stomp editor (stompbox look)
#pragma once
#include "UtauPlugin.h"
#include "../common/ui/MintUI.h"
#include "../common/ui/FxPanel.h"
#include "../common/ui/PhrasePanel.h"

namespace uui
{
using namespace mint::ui;

inline juce::String noteName (float midi)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int n = (int) std::lround (midi);
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
}

// Big footswitch bound to the "stomp_on" parameter
class FootSwitch : public juce::Button
{
public:
    FootSwitch (juce::AudioProcessorValueTreeState& s) : juce::Button ("Footswitch")
    {
        setClickingTogglesState (true);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "stomp_on", *this);
        setTooltip ("Footswitch: effect on / bypass");
    }
    void paintButton (juce::Graphics& g, bool hi, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (4);
        const auto c = r.getCentre();
        const float rad = std::min (r.getWidth(), r.getHeight()) * 0.5f;
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (juce::Rectangle<float> (rad * 2, rad * 2).withCentre (c.translated (0, 3)));
        juce::ColourGradient ring (juce::Colour (0xffd9dce2), c.x, c.y - rad, juce::Colour (0xff6f747e), c.x, c.y + rad, false);
        g.setGradientFill (ring);
        g.fillEllipse (juce::Rectangle<float> (rad * 2, rad * 2).withCentre (c));
        const float ir = rad * (down ? 0.66f : 0.72f);
        juce::ColourGradient cap (juce::Colour (0xfff2f3f5).brighter (hi ? 0.1f : 0.0f), c.x, c.y - ir, juce::Colour (0xff9aa0aa), c.x, c.y + ir, false);
        g.setGradientFill (cap);
        g.fillEllipse (juce::Rectangle<float> (ir * 2, ir * 2).withCentre (c));
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        for (int i = 0; i < 3; ++i) g.drawEllipse (juce::Rectangle<float> (ir * (1.6f - 0.4f * i), ir * (1.6f - 0.4f * i)).withCentre (c), 1.0f);
    }
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

// The pedal: enclosure, LCD, LED, 3 knobs, footswitch
class Pedal : public juce::Component, private juce::Timer
{
public:
    Pedal (UtauProcessor& p) : proc (p), foot (p.apvts),
        kVoice (p.apvts, "in_wet", "VOICE"), kDry (p.apvts, "in_dry", "DRY"), kGender (p.apvts, "u_formant", "GENDER")
    {
        for (auto* c : std::initializer_list<juce::Component*> { &foot, &kVoice, &kDry, &kGender }) addAndMakeVisible (c);
        for (auto* k : { &kVoice, &kDry, &kGender }) k->labelColour = juce::Colours::white.withAlpha (0.85f);
        startTimerHz (30);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (16);
        lcd = r.removeFromTop (190).reduced (14, 18).toFloat();
        r.removeFromTop (8);
        auto knobs = r.removeFromTop (118).reduced (8, 0);
        const int w = knobs.getWidth() / 3;
        kVoice.setBounds (knobs.removeFromLeft (w).reduced (6, 4));
        kDry.setBounds (knobs.removeFromLeft (w).reduced (6, 4));
        kGender.setBounds (knobs.reduced (6, 4));
        led = juce::Rectangle<float> (16, 16).withCentre ({ (float) getWidth() * 0.5f, (float) r.getY() + 24.0f });
        auto fs = r.withTrimmedTop (56).withTrimmedBottom (60);
        const int d = std::min (fs.getWidth(), fs.getHeight());
        foot.setBounds (fs.withSizeKeepingCentre (d, d));
        brand = r.removeFromBottom (54).toFloat();
    }
    void paint (juce::Graphics& g) override
    {
        auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
        const auto th = laf ? laf->theme : Theme();
        auto r = getLocalBounds().toFloat().reduced (6);
        // enclosure
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (r.translated (0, 5), 22.0f);
        juce::ColourGradient body (juce::Colour (0xffe0455e), r.getX(), r.getY(), juce::Colour (0xff98223a), r.getRight(), r.getBottom(), false);
        g.setGradientFill (body);
        g.fillRoundedRectangle (r, 22.0f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawRoundedRectangle (r.reduced (1.0f), 22.0f, 1.5f);
        // screws
        for (auto pt : { r.getTopLeft().translated (16, 16), r.getTopRight().translated (-16, 16), r.getBottomLeft().translated (16, -16), r.getBottomRight().translated (-16, -16) })
        {
            g.setColour (juce::Colour (0xffb8bcc4)); g.fillEllipse (juce::Rectangle<float> (9, 9).withCentre (pt));
            g.setColour (juce::Colour (0xff6a6e76)); g.drawLine (pt.x - 3, pt.y - 3, pt.x + 3, pt.y + 3, 1.2f);
        }
        // LCD bezel + screen
        auto bez = lcd.expanded (8);
        g.setColour (juce::Colour (0xff2a0d14)); g.fillRoundedRectangle (bez, 10.0f);
        juce::ColourGradient scr (juce::Colour (0xff1f2a33), lcd.getX(), lcd.getY(), juce::Colour (0xff0f161c), lcd.getX(), lcd.getBottom(), false);
        g.setGradientFill (scr); g.fillRoundedRectangle (lcd, 6.0f);
        auto s = lcd.reduced (12, 8);
        const juce::Colour lcdCol (0xff7ff5e6);
        g.setColour (lcdCol.withAlpha (0.55f));
        g.setFont (uiFont (12.5f, true));
        auto top = s.removeFromTop (18);
        auto vb = proc.voicebank();
        g.drawText (vb ? vb->name : juce::String ("BUILT-IN VOICE"), top, juce::Justification::centredLeft, true);
        g.drawText (vb ? "UTAU" : "FORMANT", top, juce::Justification::centredRight);
        g.setColour (active ? lcdCol : lcdCol.withAlpha (0.35f));
        g.setFont (kana.length() > 4 ? labelFont (34.0f, kana) : labelFont (64.0f, kana).boldened());
        g.drawFittedText (kana, s.removeFromTop (92).toNearestInt(), juce::Justification::centred, 1, 0.5f);
        g.setFont (uiFont (20.0f, true));
        g.setColour (lcdCol.withAlpha (active ? 0.95f : 0.35f));
        g.drawText (active ? noteName (pitch) : juce::String ("- - -"), s.removeFromTop (26), juce::Justification::centred);
        g.setFont (uiFont (12.0f));
        g.setColour (lcdCol.withAlpha (0.5f));
        g.drawText (romaji.isNotEmpty() ? "[" + romaji + "]" : juce::String(), s, juce::Justification::centred);

        // LED
        const bool on = foot.getToggleState();
        if (on) { g.setColour (juce::Colour (0xff7dff9a).withAlpha (0.35f)); g.fillEllipse (led.expanded (8)); }
        g.setColour (on ? juce::Colour (0xff7dff9a) : juce::Colour (0xff3a1a20));
        g.fillEllipse (led);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.drawEllipse (led, 1.0f);

        // brand
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        g.setFont (uiFont (30.0f, true));
        g.drawText ("UTA STOMP", brand.removeFromTop (32), juce::Justification::centred);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.setFont (uiFont (11.0f, true));
        g.drawText ("VOCAL GUITAR PEDAL  -  MINTLEAF", brand, juce::Justification::centred);
        juce::ignoreUnused (th);
    }
private:
    void timerCallback() override
    {
        active = proc.engine.uiActive.load();
        pitch = proc.engine.uiPitch.load();
        auto lyr = proc.currentLyrics();
        if (auto* b = proc.engine.uiSyl.load())
        {
            kana = juce::String (juce::CharPointer_UTF8 (b->label.c_str()));
            romaji = b->syl.romaji;
        }
        else if (lyr && ! lyr->empty())
        {
            const auto& sy = (*lyr)[(size_t) juce::jlimit (0, (int) lyr->size() - 1, proc.engine.lyricIndex.load())];
            kana = juce::String (juce::CharPointer_UTF8 (sy.kana.c_str()));
            romaji = sy.romaji;
        }
        repaint (lcd.expanded (10).toNearestInt());
        repaint (led.expanded (10).toNearestInt());
    }
    UtauProcessor& proc;
    FootSwitch foot;
    Knob kVoice, kDry, kGender;
    juce::Rectangle<float> lcd, led, brand;
    bool active = false; float pitch = 60;
    juce::String kana, romaji;
};

class KanaStrip : public juce::Component, private juce::Timer
{
public:
    explicit KanaStrip (UtauProcessor& p) : proc (p) { startTimerHz (24); }
    void paint (juce::Graphics& g) override
    {
        auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
        const auto th = laf ? laf->theme : Theme();
        g.setColour (juce::Colour (0xff0d0f12));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        auto lyr = proc.currentLyrics();
        if (! lyr || lyr->empty()) return;
        const int cur = proc.engine.lyricIndex.load();
        float x = 6;
        const float h = (float) getHeight() - 10;
        for (int i = 0; i < (int) lyr->size(); ++i)
        {
            const auto text = juce::String (juce::CharPointer_UTF8 ((*lyr)[(size_t) i].kana.c_str()));
            const float w = std::max (h, (float) textWidth (jpFont (17.0f), text) + 14.0f);
            if (x + w > (float) getWidth()) break;
            auto chip = juce::Rectangle<float> (x, 5, w, h);
            g.setColour (i == cur ? th.accent : th.control);
            g.fillRoundedRectangle (chip, 5.0f);
            g.setColour (i == cur ? juce::Colours::white : th.text);
            g.setFont (jpFont (17.0f));
            g.drawText (text, chip, juce::Justification::centred);
            x += w + 4;
        }
    }
private:
    void timerCallback() override
    {
        const int c = proc.engine.lyricIndex.load();
        auto l = proc.currentLyrics().get();
        if (c != last || l != lastPtr) { last = c; lastPtr = l; repaint(); }
    }
    UtauProcessor& proc; int last = -1; const void* lastPtr = nullptr;
};
} // namespace uui

class UtauEditor : public mint::ui::MintEditor, private juce::Timer
{
public:
    explicit UtauEditor (UtauProcessor&);
    ~UtauEditor() override;
    void layoutBody() override;

private:
    void timerCallback() override;
    void chooseFolder();
    UtauProcessor& proc;
    uui::Pedal pedal;
    mint::ui::Panel vbPanel { "Voicebank (UTAU)" }, lyricsPanel { "Phrase" }, inputPanel { "Guitar Input" }, voicePanel { "Voice" }, mixPanel { "Envelope & Mode" };
    std::unique_ptr<mint::ui::FxPanel> fxPanel;
    juce::TextButton loadBtn { "Load Voicebank..." }, unloadBtn { "Use Built-in" }, resetBtn { "Reset" };
    juce::Label vbName, vbStatus;
    juce::TextEditor lyricsEdit;
    uui::KanaStrip strip;
    juce::OwnedArray<juce::Component> owned;
    std::unique_ptr<mint::ui::Switch> vibSwitch;
    juce::Component lyricsArea;
    std::unique_ptr<mint::ui::PhraseControls> phraseUi;
    std::vector<juce::Component*> inputItems, voiceItems, mixItems, lyricItems;
    std::unique_ptr<juce::FileChooser> chooser;
};
