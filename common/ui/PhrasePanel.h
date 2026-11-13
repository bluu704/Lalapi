// Mintleaf Audio - phrase controls for the singing plugins:
// mode (Talk / Pad / Lyrics), language, talk style and the 12 syllable pads.
#pragma once
#include "MintUI.h"
#include "../PhraseControl.h"

namespace mint::ui
{
inline juce::String utf8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }

inline juce::Font labelFont (float h, const juce::String& t, bool bold = true)
{
    const bool ascii = t.containsOnly ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 .,-+_/!?()'&:*#%");
    return ascii ? uiFont (h, bold) : cjkFont (h, t);
}

inline Theme themeOf (juce::Component& c)
{
    if (auto* l = dynamic_cast<MintLookAndFeel*> (&c.getLookAndFeel())) return l->theme;
    return Theme();
}

//==============================================================================
// Segmented switch bound to a choice parameter
class Segmented : public juce::Component, public juce::SettableTooltipClient
{
public:
    Segmented (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, juce::StringArray labels)
        : names (std::move (labels)),
          att (*s.getParameter (paramId), [this] (float v) { index = (int) std::lround (v); repaint(); if (onChange) onChange (index); }, nullptr)
    {
        att.sendInitialUpdate();
    }
    void paint (juce::Graphics& g) override
    {
        const auto th = themeOf (*this);
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (juce::Colour (0xff0d0f12));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (th.border);
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
        const int n = names.size();
        const float w = r.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            auto cell = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.0f);
            const bool on = i == index;
            if (on)
            {
                g.setColour (dim ? th.accent.withAlpha (0.35f) : th.accent);
                g.fillRoundedRectangle (cell, cell.getHeight() * 0.5f);
            }
            else if (i == hover)
            {
                g.setColour (th.control);
                g.fillRoundedRectangle (cell, cell.getHeight() * 0.5f);
            }
            g.setColour (on ? juce::Colours::white : th.text.withAlpha (dim ? 0.45f : 0.8f));
            g.setFont (labelFont (std::min (15.0f, cell.getHeight() * 0.6f), names[i]));
            g.drawText (names[i], cell, juce::Justification::centred, true);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = juce::jlimit (0, names.size() - 1, (int) (e.position.x / ((float) getWidth() / (float) names.size())));
        att.setValueAsCompleteGesture ((float) i);
    }
    void mouseMove (const juce::MouseEvent& e) override { const int h = (int) (e.position.x / ((float) getWidth() / (float) names.size())); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void setDim (bool d) { if (d != dim) { dim = d; repaint(); } }
    int getIndex() const { return index; }
    std::function<void (int)> onChange;

private:
    juce::StringArray names;
    int index = 0, hover = -1;
    bool dim = false;
    juce::ParameterAttachment att;
};

//==============================================================================
// 12 syllable pads: click = sing this syllable on every new note (Pad mode)
class PadGrid : public juce::Component, private juce::Timer
{
public:
    PadGrid (juce::AudioProcessorValueTreeState& s, std::function<const voice::BankSyl*()> sounding)
        : apvts (s), current (std::move (sounding)),
          padAtt (*s.getParameter ("phr_pad"), [this] (float) { repaint(); }, nullptr),
          modeAtt (*s.getParameter ("phr_mode"), [this] (float) { repaint(); }, nullptr)
    {
        startTimerHz (20);
    }
    void paint (juce::Graphics& g) override
    {
        const auto th = themeOf (*this);
        const int lang = (int) apvts.getRawParameterValue ("phr_lang")->load();
        const int mode = (int) apvts.getRawParameterValue ("phr_mode")->load();
        const int sel = (int) apvts.getRawParameterValue ("phr_pad")->load() - 1;
        const auto* cur = current ? current() : nullptr;
        for (int i = 0; i < voice::kNumPads; ++i)
        {
            auto r = cellBounds (i);
            const auto& pad = voice::phraseBank().pads[juce::jlimit (0, voice::PL_Count - 1, lang)][i];
            const bool selected = mode == voice::PM_Pad && i == sel;
            const bool singing = cur == &pad;
            g.setColour (selected ? th.accent : (i == hover ? th.control.brighter (0.1f) : th.control));
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (singing ? juce::Colours::white.withAlpha (0.9f) : (selected ? th.accent.brighter (0.4f) : th.border));
            g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, singing ? 2.0f : 1.0f);
            const auto label = utf8 (pad.label.c_str());
            g.setColour (selected ? juce::Colours::white : th.text.withAlpha (mode == voice::PM_Pad ? 0.9f : 0.7f));
            g.setFont (labelFont (std::min (21.0f, r.getHeight() * 0.48f), label));
            g.drawText (label, r.withTrimmedBottom (r.getHeight() * 0.18f), juce::Justification::centred, true);
            g.setColour (th.dim.withAlpha (0.8f));
            g.setFont (uiFont (10.0f));
            static const char* keys[] = { "C0", "C#0", "D0", "D#0", "E0", "F0", "F#0", "G0", "G#0", "A0", "A#0", "B0" };
            g.drawText (keys[i], r.reduced (5, 3), juce::Justification::bottomRight, false);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = cellAt (e.position);
        if (i < 0) return;
        modeAtt.setValueAsCompleteGesture ((float) voice::PM_Pad);
        padAtt.setValueAsCompleteGesture ((float) (i + 1));
    }
    void mouseMove (const juce::MouseEvent& e) override { const int h = cellAt (e.position); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

private:
    static constexpr int cols = 6;
    juce::Rectangle<float> cellBounds (int i) const
    {
        const float w = (float) getWidth() / cols, h = (float) getHeight() / 2.0f;
        return juce::Rectangle<float> (w * (float) (i % cols), h * (float) (i / cols), w, h).reduced (3.0f);
    }
    int cellAt (juce::Point<float> p) const { for (int i = 0; i < voice::kNumPads; ++i) if (cellBounds (i).contains (p)) return i; return -1; }
    void timerCallback() override
    {
        const auto* c = current ? current() : nullptr;
        const int lang = (int) apvts.getRawParameterValue ("phr_lang")->load();
        if (c != lastCur || lang != lastLang) { lastCur = c; lastLang = lang; repaint(); }
    }
    juce::AudioProcessorValueTreeState& apvts;
    std::function<const voice::BankSyl*()> current;
    juce::ParameterAttachment padAtt, modeAtt;
    const voice::BankSyl* lastCur = nullptr;
    int lastLang = -1, hover = -1;
};

//==============================================================================
// Mode / language / style + pads (or the lyrics editor in Lyrics mode)
class PhraseControls : public juce::Component
{
public:
    PhraseControls (juce::AudioProcessorValueTreeState& s, std::function<const voice::BankSyl*()> sounding, juce::Component& lyricsArea)
        : lyrics (lyricsArea),
          mode (s, "phr_mode", { "Talk", "Pad", "Lyrics" }),
          lang (s, "phr_lang", { utf8 ("日本語"), utf8 ("한국어"), "English" }),
          style (s, "phr_style", { "Lalapi", "Speech", "Soft Hum", "Scat" }),
          pads (s, std::move (sounding)),
          ks (s, "ks_on", "Keyswitch")
    {
        mode.setTooltip ("Talk: every new note sings the next syllable automatically, like singing / talking in the chosen language.\n"
                         "Pad: the selected syllable is sung on every new note until you pick another.\nLyrics: sing typed lyrics.");
        lang.setTooltip ("Language of the syllables for new notes (keyswitch E-1 / F-1 / G-1)");
        style.setTooltip ("Talk style: Lalapi = cute la-la-pi-pi runs, Speech = natural words, Soft Hum = humming, Scat = doo-ba scat");
        ks.setTooltip ("MIDI keyswitches (keys below C1 do not sound):\nC0-B0 = pads 1-12,  C-1 = Talk,  D-1 = Lyrics,\nE-1 = Japanese,  F-1 = Korean,  G-1 = English");
        for (auto* c : std::initializer_list<juce::Component*> { &mode, &lang, &style, &pads, &ks, &lyrics }) addAndMakeVisible (c);
        mode.onChange = [this] (int) { updateVisibility(); };
        updateVisibility();
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (28);
        mode.setBounds (top.removeFromLeft (top.getWidth() / 2 - 4));
        top.removeFromLeft (8);
        lang.setBounds (top);
        r.removeFromTop (6);
        auto row2 = r.removeFromTop (26);
        ks.setBounds (row2.removeFromRight (120).reduced (0, 1));
        row2.removeFromRight (8);
        style.setBounds (row2);
        r.removeFromTop (6);
        pads.setBounds (r);
        lyrics.setBounds (r);
    }
private:
    void updateVisibility()
    {
        const int m = mode.getIndex();
        style.setDim (m != voice::PM_Talk);
        pads.setVisible (m != voice::PM_Lyrics);
        lyrics.setVisible (m == voice::PM_Lyrics);
    }
    juce::Component& lyrics;
    Segmented mode, lang, style;
    PadGrid pads;
    Switch ks;
};
} // namespace mint::ui
