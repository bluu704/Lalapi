// Mintleaf Audio - shared UI: look and feel, widgets, editor base
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../MintProcessor.h"

namespace mint::ui
{
struct Theme
{
    juce::Colour bg       { 0xff111317 };
    juce::Colour bgTop    { 0xff1a1d23 };
    juce::Colour panel    { 0xff1b1e24 };
    juce::Colour panelHi  { 0xff22262e };
    juce::Colour border   { 0xff2c313b };
    juce::Colour control  { 0xff2a2f38 };
    juce::Colour text     { 0xffe9ebef };
    juce::Colour dim      { 0xff8c94a3 };
    juce::Colour accent   { 0xffff5fa2 };
    juce::Colour accent2  { 0xff8f7bff };
};

juce::Font uiFont (float height, bool bold = false);
juce::Font jpFont (float height); // font that can show Japanese kana
juce::Font cjkFont (float height, const juce::String& text); // picks a Korean or Japanese capable font for the text
inline int textWidth (const juce::Font& f, const juce::String& s) { return (int) std::ceil (f.getStringWidthFloat (s)); }

//==============================================================================
class MintLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit MintLookAndFeel (Theme t);
    Theme theme;

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return uiFont (14.0f, true); }
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (14.0f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return uiFont (15.0f); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColour) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Font getAlertWindowTitleFont() override { return uiFont (18.0f, true); }
    juce::Font getAlertWindowMessageFont() override { return uiFont (15.0f); }
    juce::Font getAlertWindowFont() override { return uiFont (14.0f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }

private:
    juce::Typeface::Ptr regular, bold;
};

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& label, bool small = false);
    void paint (juce::Graphics&) override;
    void resized() override;
    // right-click: reset / type an exact value (the plain slider would start a drag)
    struct KnobSlider : juce::Slider
    {
        std::function<void()> onPopup;
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu() && onPopup) { onPopup(); return; } juce::Slider::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) return; juce::Slider::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) return; juce::Slider::mouseUp (e); }
    };
    KnobSlider slider;
    juce::Colour labelColour { juce::Colours::transparentBlack };

private:
    struct HoverSlider : juce::Slider
    {
        std::function<void()> onHover;
        void mouseEnter (const juce::MouseEvent& e) override { juce::Slider::mouseEnter (e); if (onHover) onHover(); }
        void mouseExit (const juce::MouseEvent& e) override { juce::Slider::mouseExit (e); if (onHover) onHover(); }
    };
    juce::String label;
    bool compact;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

// Pill toggle linked to a bool parameter
class Switch : public juce::ToggleButton
{
public:
    Switch (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& label);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

// Combo box linked to a choice parameter, with a caption
class Choice : public juce::Component
{
public:
    Choice (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& label);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::ComboBox box;
private:
    juce::String label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

// Rounded card with title and optional power switch
class Panel : public juce::Component
{
public:
    Panel (const juce::String& title, juce::AudioProcessorValueTreeState* s = nullptr, const juce::String& powerParam = {});
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Rectangle<int> content() const { return getLocalBounds().reduced (10, 6).withTrimmedTop (24); }
    // Lay out children in a single row
    void layoutRow (std::initializer_list<juce::Component*> comps, juce::Rectangle<int> area);
    // Lay out a grid
    void layoutGrid (const std::vector<juce::Component*>& comps, juce::Rectangle<int> area, int cols);
    juce::String title;
private:
    std::unique_ptr<juce::ToggleButton> power;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAtt;
};

class IconButton : public juce::Button
{
public:
    enum Icon { Left, Right, Save, Menu, Undo, Redo, Folder, Reset, Gear };
    IconButton (Icon i, const juce::String& tip) : juce::Button (tip), icon (i) { setTooltip (tip); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
private:
    Icon icon;
};

class LevelMeter : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit LevelMeter (MintProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    MintProcessor& proc;
    float l = -60, r = -60, hl = -60, hr = -60; int holdL = 0, holdR = 0;
};

class PresetBar : public juce::Component, private juce::ChangeListener
{
public:
    PresetBar (MintProcessor& p, const juce::String& productName, const juce::String& subtitle);
    ~PresetBar() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    void showPresetMenu();
    void showActionMenu();
    void saveAs();
    void importPreset();
    void exportPreset();
    MintProcessor& proc;
    juce::String product, sub;
    IconButton prevB { IconButton::Left, "Previous preset" }, nextB { IconButton::Right, "Next preset" },
               saveB { IconButton::Save, "Save preset" }, menuB { IconButton::Menu, "Preset menu (import / export / delete)" },
               undoB { IconButton::Undo, "Undo" }, redoB { IconButton::Redo, "Redo" },
               ioB { IconButton::Gear, "Audio / MIDI settings (audio device, inputs, outputs, sample rate, buffer, MIDI input)" };
    bool standalone = false;
    LevelMeter meter;
    juce::Rectangle<int> nameArea;
    std::unique_ptr<juce::FileChooser> chooser;
};

class StyledKeyboard : public juce::MidiKeyboardComponent
{
public:
    StyledKeyboard (juce::MidiKeyboardState& s, Theme t);
    void drawWhiteNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour, juce::Colour) override;
    void drawBlackNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour) override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0b0c0f)); juce::MidiKeyboardComponent::paint (g); }
private:
    Theme theme;
};

//==============================================================================
// Editor base: fixed design size, uniformly scaled when the window is resized.
class MintEditor : public juce::AudioProcessorEditor
{
public:
    MintEditor (MintProcessor& p, Theme t, const juce::String& productName, const juce::String& subtitle,
                int designW, int designH, bool showKeyboard, int kbLow = 36, int kbHigh = 96);
    ~MintEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

    // Content area (design coordinates) between header and keyboard
    juce::Component& body() { return root.body; }
    juce::Rectangle<int> bodyBounds() const { return root.body.getLocalBounds(); }
    MintLookAndFeel& lnf() { return laf; }
    const Theme& theme() const { return laf.theme; }

    virtual void layoutBody() = 0;

protected:
    struct Root : juce::Component
    {
        Theme* theme = nullptr;
        juce::Component body;
        juce::Image noise;
        void paint (juce::Graphics&) override;
    };
    MintProcessor& mproc;
    MintLookAndFeel laf;
    Root root;
    PresetBar header;
    std::unique_ptr<StyledKeyboard> keyboard;
    juce::TooltipWindow tooltips { nullptr, 600 };
    int dw, dh;
    bool hasKeyboard;
};
} // namespace mint::ui
