// Mintleaf Audio - tabbed effects panel bound to FxRack parameters
#pragma once
#include "MintUI.h"
#include "../FxRack.h"

namespace mint::ui
{
class FxPanel : public Panel
{
public:
    FxPanel (juce::AudioProcessorValueTreeState& s, int modules, bool gridMode = false) : Panel ("Effects"), state (s), grid (gridMode)
    {
        auto add = [this] (const juce::String& name, const juce::String& power, std::vector<juce::Component*> comps) {
            Page pg;
            pg.name = name;
            pg.power = std::make_unique<Switch> (state, power, "");
            for (auto* c : comps) { pg.comps.emplace_back (c); addChildComponent (c); }
            addChildComponent (*pg.power);
            auto tab = std::make_unique<TabButton> (name, *this, (int) pages.size());
            addAndMakeVisible (*tab);
            pg.tab = std::move (tab);
            pages.push_back (std::move (pg));
        };
        if (modules & FxRack::EQ)
            add ("EQ", "eq_on", { new Knob (s, "eq_low", "Low", true), new Knob (s, "eq_mid", "Mid", true), new Knob (s, "eq_midf", "Mid Freq", true), new Knob (s, "eq_high", "High", true) });
        if (modules & FxRack::COMP)
            add ("Comp", "cmp_on", { new Knob (s, "cmp_thr", "Threshold", true), new Knob (s, "cmp_ratio", "Ratio", true), new Knob (s, "cmp_att", "Attack", true), new Knob (s, "cmp_rel", "Release", true), new Knob (s, "cmp_mk", "Makeup", true) });
        if (modules & FxRack::SAT)
            add ("Tape", "sat_on", { new Knob (s, "sat_drive", "Drive", true), new Knob (s, "sat_tone", "Tone", true), new Knob (s, "sat_mix", "Mix", true) });
        if (modules & FxRack::CHORUS)
            add ("Chorus", "cho_on", { new Knob (s, "cho_rate", "Rate", true), new Knob (s, "cho_depth", "Depth", true), new Knob (s, "cho_mix", "Mix", true) });
        if (modules & FxRack::PHASER)
            add ("Phaser", "pha_on", { new Knob (s, "pha_rate", "Rate", true), new Knob (s, "pha_depth", "Depth", true), new Knob (s, "pha_fb", "Feedback", true), new Knob (s, "pha_mix", "Mix", true) });
        if (modules & FxRack::TREM)
            add ("Tremolo", "trm_on", { new Knob (s, "trm_rate", "Rate", true), new Knob (s, "trm_depth", "Depth", true), new Switch (s, "trm_pan", "Auto-Pan") });
        if (modules & FxRack::DELAY)
        {
            auto* timeK = new Knob (s, "dly_time", "Time", true);
            auto* div = new Choice (s, "dly_div", "Division");
            add ("Delay", "dly_on", { new Switch (s, "dly_sync", "Sync"), div, timeK, new Knob (s, "dly_fb", "Feedback", true),
                                      new Knob (s, "dly_tone", "Tone", true), new Switch (s, "dly_pp", "Ping-Pong"), new Knob (s, "dly_mix", "Mix", true) });
            delayTime = timeK; delayDiv = div;
            syncParam = s.getRawParameterValue ("dly_sync");
        }
        if (modules & FxRack::REVERB)
            add ("Reverb", "rev_on", { new Choice (s, "rev_type", "Type"), new Knob (s, "rev_size", "Size", true), new Knob (s, "rev_decay", "Decay", true),
                                       new Knob (s, "rev_damp", "Damping", true), new Knob (s, "rev_pre", "Pre-Delay", true), new Knob (s, "rev_width", "Width", true), new Knob (s, "rev_mix", "Mix", true) });
        select ((int) pages.size() - 1);
        startSyncTimer();
    }

    void select (int idx)
    {
        current = juce::jlimit (0, (int) pages.size() - 1, idx);
        for (size_t i = 0; i < pages.size(); ++i)
        {
            const bool vis = (int) i == current;
            pages[i].power->setVisible (vis);
            for (auto& c : pages[i].comps) c->setVisible (vis);
            pages[i].tab->setToggleState (vis, juce::dontSendNotification);
        }
        updateSyncVisibility();
        resized();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.fillRoundedRectangle (tabTrack.toFloat(), 5.0f);
    }

    void resized() override
    {
        Panel::resized();
        auto r = content();
        auto tabs = r.removeFromTop (24);
        tabTrack = tabs.expanded (2, 1);
        const int tw = tabs.getWidth() / std::max (1, (int) pages.size());
        for (auto& p : pages) p.tab->setBounds (tabs.removeFromLeft (tw).reduced (2, 0));
        r.removeFromTop (6);
        if (pages.empty()) return;
        auto& pg = pages[(size_t) current];
        pg.power->setBounds (getWidth() - 46, 5, 36, 18);

        // switches / choices go in a left column, knobs fill the rest
        std::vector<juce::Component*> knobs, side;
        for (auto& c : pg.comps)
        {
            if (! c->isVisible()) continue;
            if (dynamic_cast<Knob*> (c.get())) knobs.push_back (c.get()); else side.push_back (c.get());
        }
        if (! side.empty())
        {
            auto col = r.removeFromLeft (std::min (130, r.getWidth() / 3));
            const int h = std::min (44, col.getHeight() / (int) side.size());
            for (auto* c : side) { c->setBounds (col.removeFromTop (h).reduced (2, 3)); }
            r.removeFromLeft (6);
        }
        if (! knobs.empty())
        {
            const int maxW = 74;
            const int cols = std::max (1, std::min ((int) knobs.size(), r.getWidth() / 60));
            const int rows = ((int) knobs.size() + cols - 1) / cols;
            const int w = std::min (maxW, r.getWidth() / cols);
            const int h = std::min (r.getHeight() / rows, 92);
            auto area = r.withSizeKeepingCentre (w * cols, h * rows).withY (r.getY());
            for (size_t i = 0; i < knobs.size(); ++i)
                knobs[i]->setBounds (area.getX() + (int) (i % (size_t) cols) * w, area.getY() + (int) (i / (size_t) cols) * h, w, h);
        }
    }

private:
    struct TabButton : juce::Button
    {
        TabButton (const juce::String& n, FxPanel& o, int i) : juce::Button (n), owner (o), index (i) { setClickingTogglesState (false); }
        void clicked() override { owner.select (index); }
        void paintButton (juce::Graphics& g, bool hi, bool) override
        {
            auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
            const auto th = laf ? laf->theme : Theme();
            auto r = getLocalBounds().toFloat();
            const bool on = getToggleState();
            const bool enabled = owner.isModuleOn (index);
            if (on || hi)
            {
                g.setColour (on ? th.accent.withAlpha (0.18f) : juce::Colours::white.withAlpha (0.04f));
                g.fillRoundedRectangle (r.reduced (1.0f), 4.0f);
                if (on) { g.setColour (th.accent.withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (1.5f), 4.0f, 1.0f); }
            }
            g.setColour (enabled ? th.accent : th.dim.withAlpha (0.4f));
            g.fillEllipse (juce::Rectangle<float> (5, 5).withCentre ({ 9.0f, getHeight() * 0.5f }));
            g.setColour (on ? th.accent.brighter (0.4f) : th.dim);
            g.setFont (uiFont (12.5f, true));
            g.drawText (getButtonText(), getLocalBounds().withTrimmedLeft (12), juce::Justification::centred);
        }
        FxPanel& owner; int index;
    };

    struct Page
    {
        juce::String name;
        std::unique_ptr<Switch> power;
        std::vector<std::unique_ptr<juce::Component>> comps;
        std::unique_ptr<TabButton> tab;
    };

    bool isModuleOn (int idx) const { return pages[(size_t) idx].power->getToggleState(); }

    void updateSyncVisibility()
    {
        if (delayTime == nullptr || syncParam == nullptr) return;
        const bool sync = syncParam->load() > 0.5f;
        const bool delayPage = current >= 0 && pages[(size_t) current].name == "Delay";
        delayTime->setVisible (delayPage && ! sync);
        delayDiv->setVisible (delayPage && sync);
    }

    void startSyncTimer() { timer.owner = this; timer.startTimerHz (8); }
    struct T : juce::Timer
    {
        FxPanel* owner = nullptr; float lastSync = -1;
        void timerCallback() override
        {
            if (owner->syncParam == nullptr) { for (auto& p : owner->pages) p.tab->repaint(); return; }
            const float s = owner->syncParam->load();
            if (s != lastSync) { lastSync = s; owner->updateSyncVisibility(); owner->resized(); }
            for (auto& p : owner->pages) p.tab->repaint();
        }
    } timer;

    juce::AudioProcessorValueTreeState& state;
    bool grid;
    std::vector<Page> pages;
    int current = 0;
    juce::Rectangle<int> tabTrack;
    juce::Component* delayTime = nullptr;
    juce::Component* delayDiv = nullptr;
    std::atomic<float>* syncParam = nullptr;
};
} // namespace mint::ui
