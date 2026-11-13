// Mintleaf Audio - Nocturne Piano editor
#pragma once
#include "PianoPlugin.h"
#include "../common/ui/MintUI.h"

namespace pui
{
using namespace mint::ui;

// Large model selector display
class ModelDisplay : public juce::Component, private juce::Timer
{
public:
    explicit ModelDisplay (PianoProcessor& p) : proc (p)
    {
        addAndMakeVisible (prev); addAndMakeVisible (next);
        prev.onClick = [this] { step (-1); };
        next.onClick = [this] { step (1); };
        startTimerHz (15);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10);
        prev.setBounds (r.removeFromLeft (30).withSizeKeepingCentre (30, 30));
        next.setBounds (r.removeFromRight (30).withSizeKeepingCentre (30, 30));
        textArea = r.reduced (10, 0);
    }
    void paint (juce::Graphics& g) override
    {
        auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
        const auto th = laf ? laf->theme : Theme();
        auto r = getLocalBounds().toFloat();
        juce::ColourGradient bg (juce::Colour (0xff0c0d10), 0, 0, juce::Colour (0xff17140f), 0, r.getHeight(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (th.accent.withAlpha (0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

        const int m = model();
        const auto& M = mint::piano::models()[m];
        auto t = textArea;
        g.setColour (th.accent);
        g.setFont (uiFont (12.0f, true));
        g.drawText ("MODEL " + juce::String (m + 1) + " / " + juce::String (mint::piano::NumModels), t.removeFromTop (18).withTrimmedTop (5), juce::Justification::centred);
        g.setColour (th.text);
        g.setFont (uiFont (26.0f, true));
        g.drawText (M.name, t.removeFromTop (30), juce::Justification::centred);
        g.setColour (th.dim);
        g.setFont (uiFont (13.0f));
        g.drawFittedText (M.description, t.removeFromTop (30), juce::Justification::centredTop, 2);
        // status line
        auto st = t.removeFromBottom (18);
        g.setFont (uiFont (12.5f, true));
        g.setColour (proc.uiSustain.load() ? th.accent : th.dim.withAlpha (0.5f));
        g.drawText (proc.uiSustain.load() ? "SUSTAIN PEDAL DOWN" : "SUSTAIN PEDAL UP", st.removeFromLeft (st.getWidth() / 2), juce::Justification::centredLeft);
        g.setColour (th.dim);
        g.drawText ("VOICES " + juce::String (proc.engine.activeVoices.load()), st, juce::Justification::centredRight);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! textArea.contains (e.getPosition())) return;
        juce::PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        for (int i = 0; i < mint::piano::NumModels; ++i) menu.addItem (i + 1, mint::piano::models()[i].name, true, i == model());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int r) { if (r > 0) setModel (r - 1); });
    }
private:
    int model() const { return juce::jlimit (0, mint::piano::NumModels - 1, (int) proc.apvts.getRawParameterValue ("model")->load()); }
    void setModel (int m)
    {
        if (auto* prm = proc.apvts.getParameter ("model"))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) m));
            prm->endChangeGesture();
        }
    }
    void step (int d) { setModel ((model() + d + mint::piano::NumModels) % mint::piano::NumModels); }
    void timerCallback() override
    {
        const int m = model(); const bool s = proc.uiSustain.load(); const int v = proc.engine.activeVoices.load();
        if (m != lastM || s != lastS || v != lastV) { lastM = m; lastS = s; lastV = v; repaint(); }
    }
    PianoProcessor& proc;
    IconButton prev { IconButton::Left, "Previous model" }, next { IconButton::Right, "Next model" };
    juce::Rectangle<int> textArea;
    int lastM = -1, lastV = -1; bool lastS = false;
};

// Small effect card: title + power switch + controls
class FxCard : public Panel
{
public:
    FxCard (const juce::String& title, juce::AudioProcessorValueTreeState& s, const juce::String& power) : Panel (title, &s, power) {}
    void add (juce::Component* c) { comps.add (c); addAndMakeVisible (c); }
    void resized() override
    {
        Panel::resized();
        auto r = content().reduced (0, 2);
        std::vector<juce::Component*> side, knobs;
        for (auto* c : comps) (dynamic_cast<Knob*> (c) ? knobs : side).push_back (c);
        if (! side.empty())
        {
            auto top = r.removeFromTop (28);
            const int w = top.getWidth() / (int) side.size();
            for (auto* c : side) c->setBounds (top.removeFromLeft (w).reduced (2, 1));
            r.removeFromTop (4);
        }
        if (knobs.empty()) return;
        const int cols = std::min ((int) knobs.size(), 4);
        const int rows = ((int) knobs.size() + cols - 1) / cols;
        const int w = std::min (64, r.getWidth() / cols), h = std::min (74, r.getHeight() / rows);
        auto area = r.withSizeKeepingCentre (w * cols, h * rows);
        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (area.getX() + (int) (i % (size_t) cols) * w, area.getY() + (int) (i / (size_t) cols) * h, w, h);
    }
private:
    juce::OwnedArray<juce::Component> comps;
};
} // namespace pui

class PianoEditor : public mint::ui::MintEditor
{
public:
    explicit PianoEditor (PianoProcessor&);
    void layoutBody() override;

private:
    PianoProcessor& proc;
    pui::ModelDisplay display;
    mint::ui::Panel modelPanel { "Instrument" }, pianoPanel { "Piano Character" };
    juce::OwnedArray<juce::Component> owned;
    juce::OwnedArray<pui::FxCard> cards;
    std::vector<juce::Component*> pianoKnobs, outItems;
};
