// Mintleaf Audio - LALAPI Voice / Guitar editor
#pragma once
#include "VoicePlugin.h"
#include "../common/ui/MintUI.h"
#include "../common/ui/FxPanel.h"
#include "../common/ui/PhrasePanel.h"

namespace vui
{
using namespace mint::ui;

inline juce::String noteName (float midi)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int n = (int) std::lround (midi);
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
}

// Shows the parsed lyric syllables, highlighting the next one to be sung
class LyricStrip : public juce::Component, private juce::Timer
{
public:
    explicit LyricStrip (VoiceProcessor& p) : proc (p) { startTimerHz (24); }
    void paint (juce::Graphics& g) override
    {
        auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
        const auto th = laf ? laf->theme : Theme();
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff0d0f12));
        g.fillRoundedRectangle (r, 6.0f);
        auto lyr = proc.currentLyrics();
        if (! lyr || lyr->empty())
        {
            g.setColour (th.dim); g.setFont (uiFont (14.0f));
            g.drawText ("(type lyrics above: romaji or kana)", getLocalBounds(), juce::Justification::centred);
            return;
        }
        const int cur = proc.engine.lyricIndex.load();
        const bool sounding = proc.engine.uiActive.load();
        float x = 8.0f;
        const float h = r.getHeight() - 12.0f, y = 6.0f;
        const int n = (int) lyr->size();
        // scroll so that the current syllable is visible
        float total = 0; std::vector<float> widths;
        for (int i = 0; i < n; ++i) { const float w = (float) mint::ui::textWidth (uiFont (15.0f, true), (*lyr)[(size_t) i].romaji) + 16.0f; widths.push_back (w); total += w + 4; }
        float curX = 0; for (int i = 0; i < cur && i < n; ++i) curX += widths[(size_t) i] + 4;
        if (total > r.getWidth() - 16 && curX > r.getWidth() * 0.5f) x -= std::min (curX - r.getWidth() * 0.5f, total - r.getWidth() + 16);
        for (int i = 0; i < n; ++i)
        {
            const float w = widths[(size_t) i];
            auto chip = juce::Rectangle<float> (x, y, w, h);
            const bool isCur = i == cur;
            if (chip.getRight() > 0 && chip.getX() < r.getWidth())
            {
                g.setColour (isCur ? th.accent.withAlpha (sounding ? 1.0f : 0.55f) : th.control);
                g.fillRoundedRectangle (chip, h * 0.5f);
                g.setColour (isCur ? juce::Colours::white : th.text.withAlpha (0.85f));
                g.setFont (uiFont (15.0f, true));
                g.drawText ((*lyr)[(size_t) i].romaji, chip, juce::Justification::centred);
            }
            x += w + 4;
        }
    }
private:
    void timerCallback() override
    {
        const int c = proc.engine.lyricIndex.load();
        const bool a = proc.engine.uiActive.load();
        auto l = proc.currentLyrics().get();
        if (c != lastIdx || a != lastActive || l != lastPtr) { lastIdx = c; lastActive = a; lastPtr = l; repaint(); }
    }
    VoiceProcessor& proc;
    int lastIdx = -1; bool lastActive = false; const void* lastPtr = nullptr;
};

// Vowel chart + current pitch / syllable display
class VowelDisplay : public juce::Component, private juce::Timer
{
public:
    explicit VowelDisplay (VoiceProcessor& p) : proc (p) { startTimerHz (40); }
    void paint (juce::Graphics& g) override
    {
        auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
        const auto th = laf ? laf->theme : Theme();
        auto r = getLocalBounds().toFloat();
        juce::ColourGradient bg (juce::Colour (0xff0c0e12), 0, 0, juce::Colour (0xff141720), 0, r.getHeight(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (th.border);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

        auto chart = r.reduced (14, 12).withTrimmedRight (r.getWidth() * 0.42f);
        auto info = r.reduced (14, 12).removeFromRight (r.getWidth() * 0.40f);

        // grid
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        for (int i = 1; i < 6; ++i) g.drawHorizontalLine ((int) (chart.getY() + chart.getHeight() * i / 6.0f), chart.getX(), chart.getRight());
        for (int i = 1; i < 8; ++i) g.drawVerticalLine ((int) (chart.getX() + chart.getWidth() * i / 8.0f), chart.getY(), chart.getBottom());
        g.setColour (th.dim);
        g.setFont (uiFont (11.0f));
        g.drawText ("F2 (front <-> back)", chart.removeFromBottom (0).withHeight (14).translated (0, -14), juce::Justification::centredRight);

        auto map = [&] (float f1, float f2) {
            const float size = 1.0f;
            const float x = juce::jmap (std::log (f2 / size), std::log (3000.0f), std::log (700.0f), chart.getX(), chart.getRight());
            const float y = juce::jmap (std::log (f1 / size), std::log (250.0f), std::log (1100.0f), chart.getY(), chart.getBottom());
            return juce::Point<float> (juce::jlimit (chart.getX(), chart.getRight(), x), juce::jlimit (chart.getY(), chart.getBottom(), y));
        };
        const float sz = *proc.apvts.getRawParameterValue ("v_size");
        const char* names[] = { "a", "i", "u", "e", "o" };
        for (int v = 0; v < 5; ++v)
        {
            const auto& vs = mint::voice::vowelSpec (v);
            auto pt = map (vs.F[0] * sz, vs.F[1] * sz);
            g.setColour (th.control.brighter (0.2f));
            g.fillEllipse (juce::Rectangle<float> (26, 26).withCentre (pt));
            g.setColour (th.text.withAlpha (0.8f));
            g.setFont (uiFont (15.0f, true));
            g.drawText (names[v], juce::Rectangle<float> (26, 26).withCentre (pt), juce::Justification::centred);
        }
        // trail
        for (size_t i = 0; i < trail.size(); ++i)
        {
            const float a = (float) i / (float) trail.size();
            g.setColour (th.accent.withAlpha (a * 0.5f));
            g.fillEllipse (juce::Rectangle<float> (4 + 6 * a, 4 + 6 * a).withCentre (map (trail[i].x, trail[i].y)));
        }
        if (active)
        {
            auto pt = map (f1, f2);
            g.setColour (th.accent.withAlpha (0.25f));
            g.fillEllipse (juce::Rectangle<float> (30, 30).withCentre (pt));
            g.setColour (th.accent);
            g.fillEllipse (juce::Rectangle<float> (14, 14).withCentre (pt));
        }

        // info
        g.setColour (th.dim);
        g.setFont (uiFont (12.0f, true));
        g.drawText (VoiceProcessor::isGuitar ? "DETECTED / SINGING" : "NOW SINGING", info.removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (active ? th.text : th.dim.withAlpha (0.5f));
        {
            auto big = info.removeFromTop (52);
            const float fh = syllable.length() > 6 ? 26.0f : 44.0f;
            g.setFont (labelFont (fh, syllable));
            g.drawFittedText (syllable, big.toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);
        }
        g.setFont (uiFont (22.0f, true));
        g.setColour (active ? th.accent : th.dim.withAlpha (0.5f));
        g.drawText (active ? noteName (pitch) : juce::String ("--"), info.removeFromTop (28), juce::Justification::centredLeft);
        if (VoiceProcessor::isGuitar)
        {
            const float det = proc.uiDetected.load();
            g.setFont (uiFont (13.0f));
            g.setColour (th.dim);
            juce::String s = "Guitar: ";
            if (det > 0)
            {
                const int cents = (int) std::lround ((det - std::round (det)) * 100.0f);
                s << noteName (det) << "  " << (cents >= 0 ? "+" : "") << cents << " ct";
            }
            else s << "--";
            g.drawText (s, info.removeFromTop (20), juce::Justification::centredLeft);
            // input level bar
            auto bar = info.removeFromTop (12).withWidth (info.getWidth() * 0.9f).reduced (0, 2);
            g.setColour (juce::Colour (0xff0b0c0f)); g.fillRoundedRectangle (bar, 3.0f);
            const float db = juce::Decibels::gainToDecibels (proc.uiInputLevel.load(), -70.0f);
            const float gate = *proc.apvts.getRawParameterValue ("in_gate");
            g.setColour (db > gate ? th.accent : th.dim);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 70.0f) / 70.0f)), 3.0f);
            const float gx = bar.getX() + bar.getWidth() * (gate + 70.0f) / 70.0f;
            g.setColour (juce::Colours::white.withAlpha (0.7f)); g.fillRect (gx - 1, bar.getY() - 2, 2.0f, bar.getHeight() + 4);
        }
    }
private:
    void timerCallback() override
    {
        active = proc.engine.uiActive.load();
        f1 = proc.engine.uiF1.load(); f2 = proc.engine.uiF2.load(); pitch = proc.engine.uiPitch.load();
        if (auto* b = proc.engine.uiSyl.load()) { syllable = juce::String (juce::CharPointer_UTF8 (b->label.c_str())); sub = b->syl.romaji; }
        else
        {
            auto lyr = proc.currentLyrics();
            const int idx = proc.engine.lyricIndex.load();
            if (lyr && ! lyr->empty()) syllable = (*lyr)[(size_t) juce::jlimit (0, (int) lyr->size() - 1, idx)].romaji;
            sub = {};
        }
        if (active) { trail.push_back ({ f1, f2 }); if (trail.size() > 24) trail.erase (trail.begin()); }
        else if (! trail.empty()) trail.erase (trail.begin());
        repaint();
    }
    VoiceProcessor& proc;
    bool active = false; float f1 = 800, f2 = 1300, pitch = 60;
    juce::String syllable { "la" }, sub;
    std::vector<juce::Point<float>> trail;
};
} // namespace vui

class VoiceEditor : public mint::ui::MintEditor
{
public:
    explicit VoiceEditor (VoiceProcessor&);
    ~VoiceEditor() override;
    void layoutBody() override;
    void resized() override { MintEditor::resized(); }

private:
    VoiceProcessor& proc;
    mint::ui::Panel lyricsPanel { "Phrase" }, voicePanel { "Voice" }, pitchPanel { "Pitch & Vibrato" }, envPanel { "Envelope" },
        playPanel { VoiceProcessor::isGuitar ? "Guitar Input" : "Play" };
    std::unique_ptr<mint::ui::FxPanel> fxPanel;
    juce::TextEditor lyricsEdit;
    vui::LyricStrip strip;
    vui::VowelDisplay display;
    juce::TextButton resetBtn { "Reset" };
    juce::Component lyricsArea;
    std::unique_ptr<mint::ui::PhraseControls> phraseUi;
    std::unique_ptr<mint::ui::Choice> lyrMode, toneChoice;
    std::unique_ptr<mint::ui::Switch> vibSwitch;
    juce::OwnedArray<juce::Component> owned;
    std::vector<juce::Component*> voiceKnobs, pitchKnobs, envKnobs, playItems;
    mint::ui::Knob* outKnob = nullptr;
    struct LyricSync : juce::Timer { VoiceEditor* e = nullptr; void timerCallback() override; } lyricSync;
};
