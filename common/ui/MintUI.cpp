#include "MintUI.h"
#include "BinaryData.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace mint::ui
{
//==============================================================================
static juce::Typeface::Ptr regularFace()
{
    static juce::Typeface::Ptr t = juce::Typeface::createSystemTypefaceFor (BinaryData::CarlitoRegular_ttf, BinaryData::CarlitoRegular_ttfSize);
    return t;
}
static juce::Typeface::Ptr boldFace()
{
    static juce::Typeface::Ptr t = juce::Typeface::createSystemTypefaceFor (BinaryData::CarlitoBold_ttf, BinaryData::CarlitoBold_ttfSize);
    return t;
}

juce::Font uiFont (float height, bool bold)
{
    juce::Font f (bold ? boldFace() : regularFace());
    return f.withHeight (height);
}

juce::Font jpFont (float height)
{
    static juce::String name = [] {
        const auto names = juce::Font::findAllTypefaceNames();
        for (auto* cand : { "Yu Gothic UI", "Meiryo UI", "Meiryo", "MS UI Gothic", "MS Gothic", "Noto Sans CJK JP",
                            "IPAGothic", "IPAexGothic", "TakaoGothic", "VL Gothic", "WenQuanYi Zen Hei" })
            if (names.contains (cand)) return juce::String (cand);
        return juce::Font::getDefaultSansSerifFontName();
    }();
    return juce::Font (name, height, juce::Font::plain);
}

static bool hasHangul (const juce::String& t)
{
    for (auto p = t.getCharPointer(); ! p.isEmpty(); ++p)
    {
        const auto c = *p;
        if ((c >= 0xAC00 && c <= 0xD7A3) || (c >= 0x3130 && c <= 0x318F) || (c >= 0x1100 && c <= 0x11FF)) return true;
    }
    return false;
}

juce::Font cjkFont (float height, const juce::String& text)
{
    if (! hasHangul (text)) return jpFont (height);
    static juce::String name = [] {
        const auto names = juce::Font::findAllTypefaceNames();
        for (auto* cand : { "Malgun Gothic", "Noto Sans KR", "Noto Sans CJK KR", "NanumGothic", "Apple SD Gothic Neo", "Gulim", "Dotum",
                            "UnDotum", "Baekmuk Gulim", "WenQuanYi Zen Hei", "Unifont" })
            if (names.contains (cand)) return juce::String (cand);
        for (auto& n : names) if (n.containsIgnoreCase ("Gothic") && n.containsIgnoreCase ("Malgun")) return n;
        return juce::Font::getDefaultSansSerifFontName();
    }();
    if (std::getenv ("MINT_FONTDEBUG")) std::fprintf (stderr, "cjkFont -> %s\n", name.toRawUTF8());
    return juce::Font (name, height, juce::Font::plain);
}

//==============================================================================
MintLookAndFeel::MintLookAndFeel (Theme t) : theme (t)
{
    regular = regularFace(); bold = boldFace();
    setColour (juce::ResizableWindow::backgroundColourId, theme.bg);
    setColour (juce::Label::textColourId, theme.text);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0e1013));
    setColour (juce::TextEditor::textColourId, theme.text);
    setColour (juce::TextEditor::outlineColourId, theme.border);
    setColour (juce::TextEditor::focusedOutlineColourId, theme.accent.withAlpha (0.8f));
    setColour (juce::TextEditor::highlightColourId, theme.accent.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, theme.accent);
    setColour (juce::ComboBox::textColourId, theme.text);
    setColour (juce::ComboBox::backgroundColourId, theme.control);
    setColour (juce::ComboBox::outlineColourId, theme.border);
    setColour (juce::ComboBox::arrowColourId, theme.dim);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1c1f25));
    setColour (juce::PopupMenu::textColourId, theme.text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme.accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::PopupMenu::headerTextColourId, theme.dim);
    setColour (juce::TextButton::buttonColourId, theme.control);
    setColour (juce::TextButton::buttonOnColourId, theme.accent);
    setColour (juce::TextButton::textColourOffId, theme.text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff1c1f25));
    setColour (juce::AlertWindow::textColourId, theme.text);
    setColour (juce::AlertWindow::outlineColourId, theme.border);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff23272f));
    setColour (juce::TooltipWindow::textColourId, theme.text);
    setColour (juce::ScrollBar::thumbColourId, theme.dim);
    setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0e1013));
    setColour (juce::ResizableWindow::backgroundColourId, theme.bg);
    setColour (juce::DocumentWindow::textColourId, theme.text);
}

juce::Typeface::Ptr MintLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return f.isBold() ? bold : regular;
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void MintLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float size = std::min (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float r = size * 0.5f;
    const float track = std::max (2.5f, r * 0.11f);
    const float arcR = r - track * 0.5f;
    const float angle = start + pos * (end - start);
    const bool hover = s.isMouseOverOrDragging();

    // track
    juce::Path bgArc;
    bgArc.addCentredArc (c.x, c.y, arcR, arcR, 0, start, end, true);
    g.setColour (juce::Colour (0xff0c0d10));
    g.strokePath (bgArc, juce::PathStrokeType (track + 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (theme.control.brighter (0.05f));
    g.strokePath (bgArc, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc (bipolar params start from the centre)
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? (start + end) * 0.5f : start;
    if (std::abs (angle - from) > 0.001f)
    {
        juce::Path valArc;
        valArc.addCentredArc (c.x, c.y, arcR, arcR, 0, std::min (from, angle), std::max (from, angle), true);
        auto col = s.isEnabled() ? theme.accent : theme.dim;
        g.setColour (col.withAlpha (0.25f));
        g.strokePath (valArc, juce::PathStrokeType (track + 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col);
        g.strokePath (valArc, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // body
    const float br = r * 0.70f;
    auto body = juce::Rectangle<float> (br * 2, br * 2).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (body.translated (0, 2.0f).expanded (1.0f));
    juce::ColourGradient grad (juce::Colour (0xff3d434f).brighter (hover ? 0.12f : 0.0f), c.x, body.getY(),
                               juce::Colour (0xff22262d), c.x, body.getBottom(), false);
    g.setGradientFill (grad);
    g.fillEllipse (body);
    g.setColour (juce::Colour (0xff4a515e).withAlpha (0.7f));
    g.drawEllipse (body.reduced (0.5f), 1.0f);
    g.setColour (juce::Colour (0xff0b0c0f));
    g.drawEllipse (body.expanded (0.5f), 1.0f);

    // pointer
    juce::Path p;
    const float pw = std::max (2.0f, br * 0.13f);
    p.addRoundedRectangle (-pw * 0.5f, -br * 0.86f, pw, br * 0.46f, pw * 0.5f);
    g.setColour (juce::Colours::white.withAlpha (s.isEnabled() ? 0.92f : 0.4f));
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void MintLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                        juce::Slider::SliderStyle style, juce::Slider& s)
{
    const bool vertical = style == juce::Slider::LinearVertical;
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float t = 4.0f;
    auto trackR = vertical ? r.withSizeKeepingCentre (t, r.getHeight()) : r.withSizeKeepingCentre (r.getWidth(), t);
    g.setColour (theme.control);
    g.fillRoundedRectangle (trackR, t * 0.5f);
    auto fill = vertical ? trackR.withTop (pos) : trackR.withRight (pos);
    g.setColour (theme.accent);
    g.fillRoundedRectangle (fill, t * 0.5f);
    const auto thumbC = vertical ? juce::Point<float> (r.getCentreX(), pos) : juce::Point<float> (pos, r.getCentreY());
    g.setColour (juce::Colours::white);
    g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre (thumbC));
    juce::ignoreUnused (s);
}

void MintLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat();
    const float h = std::min (16.0f, r.getHeight() - 2);
    const float w = h * 1.8f;
    auto pill = juce::Rectangle<float> (r.getX() + 1, r.getCentreY() - h * 0.5f, w, h);
    const bool on = b.getToggleState();
    g.setColour (on ? theme.accent : juce::Colour (0xff0d0f12));
    g.fillRoundedRectangle (pill, h * 0.5f);
    g.setColour (on ? theme.accent.brighter (0.3f) : theme.border.brighter (highlighted ? 0.3f : 0.0f));
    g.drawRoundedRectangle (pill.reduced (0.5f), h * 0.5f, 1.0f);
    const float d = h - 4;
    auto knob = juce::Rectangle<float> (d, d).withCentre ({ on ? pill.getRight() - h * 0.5f : pill.getX() + h * 0.5f, pill.getCentreY() });
    g.setColour (on ? juce::Colours::white : theme.dim);
    g.fillEllipse (knob);
    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (on ? theme.text : theme.dim);
        g.setFont (uiFont (13.5f));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (w + 7), juce::Justification::centredLeft, true);
    }
}

void MintLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto base = on ? theme.accent : theme.control;
    if (highlighted) base = base.brighter (0.12f);
    if (down) base = base.darker (0.15f);
    g.setColour (base);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? theme.accent.brighter (0.3f) : theme.border);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void MintLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const auto txt = b.getButtonText();
    const bool cjk = ! txt.containsOnly ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 .,-+_/!?()'&:*#%");
    g.setFont (cjk ? cjkFont (std::min (16.0f, b.getHeight() * 0.55f), txt) : uiFont (std::min (15.0f, b.getHeight() * 0.55f), true));
    g.setColour (b.getToggleState() ? juce::Colours::white : theme.text);
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, true);
}

void MintLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.isMouseOver (true) ? theme.control.brighter (0.08f) : theme.control);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (theme.border);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 4, ay - 2); arrow.lineTo (ax, ay + 2); arrow.lineTo (ax + 4, ay - 2);
    g.setColour (theme.dim);
    g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void MintLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 0, box.getWidth() - 24, box.getHeight());
    label.setFont (getComboBoxFont (box));
}

void MintLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
    g.setColour (theme.border);
    g.drawRect (0, 0, w, h, 1);
}

void MintLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                         bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                         const juce::String& shortcut, const juce::Drawable* icon, const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (theme.border);
        g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY()));
        return;
    }
    auto r = area.reduced (3, 1);
    if (isHighlighted && isActive)
    {
        g.setColour (theme.accent.withAlpha (0.22f));
        g.fillRoundedRectangle (r.toFloat(), 4.0f);
    }
    if (isTicked)
    {
        g.setColour (theme.accent);
        g.fillEllipse (juce::Rectangle<float> (6, 6).withCentre ({ (float) r.getX() + 10.0f, (float) r.getCentreY() }));
    }
    g.setColour (textColour != nullptr ? *textColour : (isActive ? theme.text : theme.dim.withAlpha (0.6f)));
    g.setFont (getPopupMenuFont());
    g.drawText (text, r.withTrimmedLeft (22).withTrimmedRight (24), juce::Justification::centredLeft, true);
    if (shortcut.isNotEmpty())
    {
        g.setColour (theme.dim);
        g.drawText (shortcut, r.withTrimmedRight (8), juce::Justification::centredRight, true);
    }
    if (hasSubMenu)
    {
        juce::Path a;
        const float ax = (float) r.getRight() - 12, ay = (float) r.getCentreY();
        a.startNewSubPath (ax - 2, ay - 4); a.lineTo (ax + 2, ay); a.lineTo (ax - 2, ay + 4);
        g.setColour (theme.dim);
        g.strokePath (a, juce::PathStrokeType (1.5f));
    }
    juce::ignoreUnused (icon);
}

void MintLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
    g.fillRoundedRectangle (0, 0, (float) w, (float) h, 4.0f);
    g.setColour (theme.border);
    g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1, (float) h - 1, 4.0f, 1.0f);
    g.setColour (theme.text);
    g.setFont (uiFont (14.0f));
    g.drawFittedText (text, juce::Rectangle<int> (w, h).reduced (6, 2), juce::Justification::centredLeft, 4);
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& l, bool small)
    : label (l), compact (small)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (180);
    slider.setVelocityBasedMode (false);
    addAndMakeVisible (slider);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, paramId, slider);
    if (auto* p = s.getParameter (paramId))
    {
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.setTooltip (p->getName (64) + "  (double-click: reset, Ctrl+drag: fine, right-click: type a value)");
        const auto def = p->convertFrom0to1 (p->getDefaultValue());
        const auto pname = p->getName (64);
        slider.onPopup = [this, def, pname] {
            juce::PopupMenu m;
            m.addSectionHeader (pname);
            m.addItem (1, "Enter value...");
            m.addItem (2, "Reset to default");
            juce::Component::SafePointer<Knob> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&slider), [safe, def, pname] (int r) {
                if (safe == nullptr) return;
                if (r == 2) safe->slider.setValue (def, juce::sendNotificationSync);
                if (r == 1)
                {
                    auto* aw = new juce::AlertWindow ("Enter value", pname, juce::MessageBoxIconType::NoIcon, safe.getComponent());
                    aw->addTextEditor ("v", safe->slider.getTextFromValue (safe->slider.getValue()));
                    aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
                    aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                    aw->enterModalState (true, juce::ModalCallbackFunction::create ([safe, aw] (int res) {
                        if (res == 1 && safe != nullptr)
                            safe->slider.setValue (safe->slider.getValueFromText (aw->getTextEditorContents ("v")), juce::sendNotificationSync);
                    }), true);
                }
            });
        };
    }
    slider.onValueChange = [this] { repaint(); };
    slider.onDragStart = [this] { repaint(); };
    slider.onDragEnd = [this] { repaint(); };
    slider.addMouseListener (this, false);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    const int textH = compact ? 15 : 31;
    auto knobArea = r.withTrimmedBottom (textH);
    const int sz = std::min ({ knobArea.getWidth() - 4, knobArea.getHeight(), compact ? 52 : 60 });
    slider.setBounds (knobArea.withSizeKeepingCentre (sz, sz).withY (knobArea.getBottom() - sz));
}

void Knob::paint (juce::Graphics& g)
{
    auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
    const auto th = laf ? laf->theme : Theme();
    const bool active = slider.isMouseOverOrDragging();
    const auto labelCol = labelColour.isTransparent() ? th.dim : labelColour;
    if (compact)
    {
        auto textArea = getLocalBounds().removeFromBottom (15);
        g.setFont (uiFont (12.5f, active));
        g.setColour (active ? th.accent.brighter (0.3f) : labelCol);
        g.drawFittedText (active ? slider.getTextFromValue (slider.getValue()) : label, textArea, juce::Justification::centred, 1, 0.8f);
        return;
    }
    auto textArea = getLocalBounds().removeFromBottom (31);
    auto nameR = textArea.removeFromTop (16);
    g.setFont (uiFont (13.0f, true));
    g.setColour (active ? th.text : labelCol.brighter (0.15f));
    g.drawFittedText (label, nameR, juce::Justification::centredBottom, 1, 0.8f);
    // value pill
    const auto val = slider.getTextFromValue (slider.getValue());
    const auto vf = uiFont (12.0f);
    const float vw = std::min ((float) textArea.getWidth() - 2.0f, (float) textWidth (vf, val) + 12.0f);
    auto pill = juce::Rectangle<float> (vw, 14.0f).withCentre ({ (float) textArea.getCentreX(), (float) textArea.getCentreY() + 1.0f });
    g.setColour (active ? th.accent.withAlpha (0.22f) : juce::Colours::black.withAlpha (0.28f));
    g.fillRoundedRectangle (pill, 7.0f);
    g.setColour (active ? th.accent.brighter (0.4f) : th.text.withAlpha (0.62f));
    g.setFont (vf);
    g.drawFittedText (val, pill.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

//==============================================================================
Switch::Switch (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& label)
{
    setButtonText (label);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, paramId, *this);
    if (auto* p = s.getParameter (paramId)) setTooltip (p->getName (64));
}

Choice::Choice (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, const juce::String& l) : label (l)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (paramId)))
        box.addItemList (p->choices, 1);
    addAndMakeVisible (box);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, paramId, box);
}

void Choice::resized()
{
    auto r = getLocalBounds();
    if (label.isNotEmpty()) r.removeFromTop (16);
    box.setBounds (r.withSizeKeepingCentre (r.getWidth(), std::min (r.getHeight(), 26)));
}

void Choice::paint (juce::Graphics& g)
{
    if (label.isEmpty()) return;
    auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
    g.setColour (laf ? laf->theme.dim : juce::Colours::grey);
    g.setFont (uiFont (12.5f));
    g.drawText (label, getLocalBounds().removeFromTop (16), juce::Justification::centredLeft);
}

//==============================================================================
Panel::Panel (const juce::String& t, juce::AudioProcessorValueTreeState* s, const juce::String& powerParam) : title (t)
{
    if (s != nullptr && powerParam.isNotEmpty())
    {
        power = std::make_unique<juce::ToggleButton>();
        power->setTooltip ("Enable " + t);
        addAndMakeVisible (*power);
        powerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (*s, powerParam, *power);
        power->onStateChange = [this] { repaint(); };
    }
}

void Panel::resized()
{
    if (power) power->setBounds (getWidth() - 40, 5, 34, 18);
}

void Panel::paint (juce::Graphics& g)
{
    auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
    const auto th = laf ? laf->theme : Theme();
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    juce::ColourGradient grad (th.panelHi, 0, 0, th.panel, 0, r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 8.0f);
    // drop shadow + border
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawRoundedRectangle (r.translated (0, 1.5f), 8.0f, 1.5f);
    g.setColour (th.border);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
    // header strip
    const bool on = power == nullptr || power->getToggleState();
    auto head = r.reduced (1.0f).removeFromTop (27.0f);
    juce::Path hp; hp.addRoundedRectangle (head.getX(), head.getY(), head.getWidth(), head.getHeight(), 7.0f, 7.0f, true, true, false, false);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.045f), 0, head.getY(), juce::Colours::white.withAlpha (0.01f), 0, head.getBottom(), false));
    g.fillPath (hp);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRect (head.withY (head.getBottom()).withHeight (1.0f).reduced (8.0f, 0));
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRect (r.reduced (10.0f, 0).withHeight (1.0f).translated (0, 1.0f));
    // title with accent dot
    g.setColour (on ? th.accent : th.dim.withAlpha (0.5f));
    if (on) { g.setColour (th.accent.withAlpha (0.3f)); g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre ({ 16.0f, 15.0f })); g.setColour (th.accent); }
    g.fillEllipse (juce::Rectangle<float> (6, 6).withCentre ({ 16.0f, 15.0f }));
    g.setColour (on ? th.text : th.dim);
    g.setFont (uiFont (12.5f, true).withExtraKerningFactor (0.08f));
    g.drawText (title.toUpperCase(), juce::Rectangle<int> (27, 4, getWidth() - 80, 22), juce::Justification::centredLeft);
}

void Panel::layoutRow (std::initializer_list<juce::Component*> comps, juce::Rectangle<int> area)
{
    if (comps.size() == 0) return;
    const int w = area.getWidth() / (int) comps.size();
    for (auto* c : comps) c->setBounds (area.removeFromLeft (w));
}

void Panel::layoutGrid (const std::vector<juce::Component*>& comps, juce::Rectangle<int> area, int cols)
{
    if (comps.empty()) return;
    const int rows = ((int) comps.size() + cols - 1) / cols;
    const int w = area.getWidth() / cols, h = area.getHeight() / rows;
    for (size_t i = 0; i < comps.size(); ++i)
        comps[i]->setBounds (area.getX() + (int) (i % (size_t) cols) * w, area.getY() + (int) (i / (size_t) cols) * h, w, h);
}

//==============================================================================
void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
    const auto th = laf ? laf->theme : Theme();
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (highlighted ? th.control.brighter (0.15f) : th.control);
    if (down) g.setColour (th.control.darker (0.2f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (th.border);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    const auto c = r.getCentre();
    const float s = std::min (r.getWidth(), r.getHeight()) * 0.26f;
    juce::Path p;
    juce::PathStrokeType stroke (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (isEnabled() ? (highlighted ? juce::Colours::white : th.text) : th.dim.withAlpha (0.4f));
    switch (icon)
    {
        case Left:  p.startNewSubPath (c.x + s * 0.5f, c.y - s); p.lineTo (c.x - s * 0.5f, c.y); p.lineTo (c.x + s * 0.5f, c.y + s); g.strokePath (p, stroke); break;
        case Right: p.startNewSubPath (c.x - s * 0.5f, c.y - s); p.lineTo (c.x + s * 0.5f, c.y); p.lineTo (c.x - s * 0.5f, c.y + s); g.strokePath (p, stroke); break;
        case Save:
        {
            auto b = juce::Rectangle<float> (s * 2.2f, s * 2.2f).withCentre (c);
            p.addRoundedRectangle (b, 1.5f);
            g.strokePath (p, stroke);
            g.fillRect (juce::Rectangle<float> (b.getWidth() * 0.5f, b.getHeight() * 0.28f).withCentre ({ c.x, b.getY() + b.getHeight() * 0.22f }));
            g.drawRect (juce::Rectangle<float> (b.getWidth() * 0.6f, b.getHeight() * 0.32f).withCentre ({ c.x, b.getBottom() - b.getHeight() * 0.25f }), 1.2f);
            break;
        }
        case Menu:
            for (int i = -1; i <= 1; ++i) g.fillEllipse (juce::Rectangle<float> (3.2f, 3.2f).withCentre ({ c.x + (float) i * s * 0.9f, c.y }));
            break;
        case Undo:
        case Redo:
        {
            const float dir = icon == Undo ? 1.0f : -1.0f;
            p.addCentredArc (c.x, c.y + s * 0.15f, s, s * 0.9f, 0, dir * juce::MathConstants<float>::pi * 0.65f, -dir * juce::MathConstants<float>::pi * 0.55f, true);
            g.strokePath (p, stroke);
            juce::Path a;
            const float ax = c.x - dir * s * 0.95f, ay = c.y - s * 0.35f;
            a.startNewSubPath (ax - dir * 0.2f * s, ay - s * 0.6f); a.lineTo (ax, ay + s * 0.1f); a.lineTo (ax + dir * s * 0.7f, ay - s * 0.2f);
            g.strokePath (a, stroke);
            break;
        }
        case Folder:
        {
            auto b = juce::Rectangle<float> (s * 2.4f, s * 1.8f).withCentre (c);
            p.startNewSubPath (b.getX(), b.getY()); p.lineTo (b.getX() + b.getWidth() * 0.4f, b.getY());
            p.lineTo (b.getX() + b.getWidth() * 0.5f, b.getY() + s * 0.3f); p.lineTo (b.getRight(), b.getY() + s * 0.3f);
            p.lineTo (b.getRight(), b.getBottom()); p.lineTo (b.getX(), b.getBottom()); p.closeSubPath();
            g.strokePath (p, stroke);
            break;
        }
        case Gear:
        {
            const int teeth = 8;
            for (int i = 0; i < teeth; ++i)
            {
                const float a = juce::MathConstants<float>::twoPi * (float) i / (float) teeth;
                g.drawLine (c.x + std::cos (a) * s * 0.85f, c.y + std::sin (a) * s * 0.85f, c.x + std::cos (a) * s * 1.35f, c.y + std::sin (a) * s * 1.35f, 2.4f);
            }
            g.drawEllipse (juce::Rectangle<float> (s * 1.8f, s * 1.8f).withCentre (c), 1.7f);
            g.fillEllipse (juce::Rectangle<float> (s * 0.6f, s * 0.6f).withCentre (c));
            break;
        }
        case Reset:
            p.addCentredArc (c.x, c.y, s, s, 0, 0.6f, juce::MathConstants<float>::twoPi - 0.2f, true);
            g.strokePath (p, stroke);
            g.fillEllipse (juce::Rectangle<float> (3.5f, 3.5f).withCentre ({ c.x + s * 0.55f, c.y - s * 0.85f }));
            break;
    }
}

//==============================================================================
void LevelMeter::timerCallback()
{
    auto upd = [] (float& v, float& h, int& hold, float in) {
        const float db = juce::jlimit (-60.0f, 6.0f, juce::Decibels::gainToDecibels (in, -60.0f));
        v = std::max (db, v - 1.6f);
        if (db >= h) { h = db; hold = 30; } else if (--hold < 0) h = std::max (-60.0f, h - 0.8f);
    };
    upd (l, hl, holdL, proc.peakHoldL.exchange (0.0f));
    upd (r, hr, holdR, proc.peakHoldR.exchange (0.0f));
    repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
    const auto th = laf ? laf->theme : Theme();
    auto r = getLocalBounds().toFloat();
    auto bar = [&] (juce::Rectangle<float> b, float v, float h) {
        g.setColour (juce::Colour (0xff0b0c0f));
        g.fillRoundedRectangle (b, 2.0f);
        const float norm = (v + 60.0f) / 66.0f;
        auto fill = b.withWidth (b.getWidth() * juce::jlimit (0.0f, 1.0f, norm));
        juce::ColourGradient grad (th.accent.withAlpha (0.8f), b.getX(), 0, juce::Colour (0xffffc04d), b.getX() + b.getWidth() * 0.85f, 0, false);
        grad.addColour (0.97, juce::Colour (0xffff4040));
        g.setGradientFill (grad);
        g.fillRoundedRectangle (fill, 2.0f);
        const float hx = b.getX() + b.getWidth() * juce::jlimit (0.0f, 1.0f, (h + 60.0f) / 66.0f);
        g.setColour (h > -0.1f ? juce::Colours::red : juce::Colours::white.withAlpha (0.7f));
        g.fillRect (hx - 1.0f, b.getY(), 2.0f, b.getHeight());
    };
    const float bh = (r.getHeight() - 3) * 0.5f;
    bar (r.withHeight (bh), l, hl);
    bar (r.withTrimmedTop (bh + 3), this->r, hr);
}

//==============================================================================
#if JucePlugin_Build_Standalone
// Standalone audio / MIDI setup, laid out like a DAW's: driver type (ASIO / Windows Audio / DirectSound),
// output + input device, sample rate, buffer size, active channels, the driver's own control panel,
// MIDI inputs, input mute (feedback guard) and a live status line with the resulting latency.
class AudioSettingsPanel : public juce::Component, private juce::Timer
{
public:
    AudioSettingsPanel (juce::StandalonePluginHolder& h, Theme th, int maxIns, int maxOuts)
        : holder (h), laf (th),
          selector (h.deviceManager, 0, maxIns, 1, std::max (2, maxOuts), true, false, true, false)
    {
        setLookAndFeel (&laf);
        laf.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0d0f12));
        laf.setColour (juce::ComboBox::backgroundColourId, th.control);
        laf.setColour (juce::TextButton::buttonColourId, th.control);
        addAndMakeVisible (selector);
        if (maxIns > 0)
        {
            muteInput.setButtonText ("Mute audio input  (turn on only if you hear feedback from a microphone)");
            muteInput.setClickingTogglesState (true);
            muteInput.getToggleStateValue().referTo (h.getMuteInputValue());
            addAndMakeVisible (muteInput);
        }
        status.setJustificationType (juce::Justification::centredLeft);
        status.setColour (juce::Label::textColourId, th.text);
        status.setFont (uiFont (13.5f, true));
        addAndMakeVisible (status);
        hint.setJustificationType (juce::Justification::topLeft);
        hint.setColour (juce::Label::textColourId, th.dim);
        hint.setFont (uiFont (12.5f));
        hint.setText ("Lowest latency: choose the ASIO driver of your audio interface and a 64-256 sample buffer. "
                      "Use \"Control Panel\" for the interface's own ASIO settings.", juce::dontSendNotification);
        addAndMakeVisible (hint);
        startTimerHz (4);
        timerCallback();
        setSize (620, 640);
    }
    ~AudioSettingsPanel() override
    {
        holder.saveAudioDeviceState();
        selector.setLookAndFeel (nullptr);
        setLookAndFeel (nullptr);
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (laf.theme.bg);
        auto r = getLocalBounds().removeFromTop (40);
        g.setColour (laf.theme.panelHi);
        g.fillRect (r);
        g.setColour (laf.theme.accent);
        g.fillRect (r.removeFromBottom (2).withWidth (120).translated (16, 0));
        g.setColour (laf.theme.text);
        g.setFont (uiFont (17.0f, true));
        g.drawText ("Audio / MIDI Settings", getLocalBounds().removeFromTop (38).reduced (16, 0), juce::Justification::centredLeft);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        r.removeFromTop (46);
        auto bottom = r.removeFromBottom (92).reduced (16, 6);
        status.setBounds (bottom.removeFromTop (24));
        if (muteInput.isVisible()) muteInput.setBounds (bottom.removeFromTop (26));
        hint.setBounds (bottom);
        selector.setBounds (r.reduced (6, 0));
    }

private:
    void timerCallback() override
    {
        juce::String t;
        if (auto* dev = holder.deviceManager.getCurrentAudioDevice())
        {
            const double sr = dev->getCurrentSampleRate();
            const int bs = dev->getCurrentBufferSizeSamples();
            const double lat = sr > 0 ? 1000.0 * (dev->getOutputLatencyInSamples() + dev->getInputLatencyInSamples() + bs) / sr : 0.0;
            t << dev->getTypeName() << "  |  " << juce::String (sr / 1000.0, 1) << " kHz  |  buffer " << bs
              << " (" << juce::String (sr > 0 ? 1000.0 * bs / sr : 0.0, 1) << " ms)  |  round-trip ~" << juce::String (lat, 1) << " ms";
        }
        else t = "No audio device open - choose a driver and an output device above.";
        if (t != status.getText()) status.setText (t, juce::dontSendNotification);
    }

    juce::StandalonePluginHolder& holder;
    MintLookAndFeel laf;
    juce::AudioDeviceSelectorComponent selector;
    juce::ToggleButton muteInput;
    juce::Label status, hint;
};

static void showAudioSettings (juce::Component& from, MintProcessor& proc)
{
    auto* h = juce::StandalonePluginHolder::getInstance();
    if (h == nullptr) return;
    auto* laf = dynamic_cast<MintLookAndFeel*> (&from.getLookAndFeel());
    int ins = 0, outs = 2;
    if (auto* bus = proc.getBus (true, 0)) ins = bus->getDefaultLayout().size();
    if (auto* bus = proc.getBus (false, 0)) outs = bus->getDefaultLayout().size();
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new AudioSettingsPanel (*h, laf ? laf->theme : Theme(), ins, outs));
    o.dialogTitle = "Audio / MIDI Settings";
    o.dialogBackgroundColour = laf ? laf->theme.bg : juce::Colour (0xff111317);
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;
    o.componentToCentreAround = &from;
    if (auto* dw = o.launchAsync())
    {
        dw->setAlwaysOnTop (true);   // never hidden behind the instrument window
        dw->toFront (true);
    }
}
#endif

//==============================================================================
PresetBar::PresetBar (MintProcessor& p, const juce::String& productName, const juce::String& subtitle)
    : proc (p), product (productName), sub (subtitle), meter (p)
{
    for (auto* b : { &prevB, &nextB, &saveB, &menuB, &undoB, &redoB }) addAndMakeVisible (b);
    addAndMakeVisible (meter);
    prevB.onClick = [this] { proc.presets->prev(); };
    nextB.onClick = [this] { proc.presets->next(); };
    saveB.onClick = [this] {
        if (proc.presets->currentIsUser()) proc.presets->saveUser (proc.presets->getCurrentName());
        else saveAs();
    };
    menuB.onClick = [this] { showActionMenu(); };
    undoB.onClick = [this] { proc.undoManager.undo(); };
    redoB.onClick = [this] { proc.undoManager.redo(); };
    // Standalone only: audio device / channel / MIDI input settings (a plugin host handles these itself)
    standalone = proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone || std::getenv ("MINT_UI_STANDALONE") != nullptr;
    if (standalone)
    {
        addAndMakeVisible (ioB);
        ioB.onClick = [this] {
           #if JucePlugin_Build_Standalone
            showAudioSettings (*getTopLevelComponent(), proc);
           #endif
        };
    }
    proc.presets->addChangeListener (this);
    meter.setTooltip ("Output level");
}

PresetBar::~PresetBar() { proc.presets->removeChangeListener (this); }

void PresetBar::resized()
{
    auto r = getLocalBounds().reduced (12, 10);
    meter.setBounds (r.removeFromRight (120).withSizeKeepingCentre (120, 14));
    r.removeFromRight (14);
    redoB.setBounds (r.removeFromRight (30));
    r.removeFromRight (4);
    undoB.setBounds (r.removeFromRight (30));
    if (standalone) { r.removeFromRight (10); ioB.setBounds (r.removeFromRight (30)); }
    const int centreW = 420;
    auto centre = getLocalBounds().withSizeKeepingCentre (centreW, getHeight()).reduced (0, 10);
    prevB.setBounds (centre.removeFromLeft (30));
    centre.removeFromLeft (4);
    menuB.setBounds (centre.removeFromRight (30));
    centre.removeFromRight (4);
    saveB.setBounds (centre.removeFromRight (30));
    centre.removeFromRight (4);
    nextB.setBounds (centre.removeFromRight (30));
    centre.removeFromRight (4);
    nameArea = centre;
}

void PresetBar::paint (juce::Graphics& g)
{
    auto* laf = dynamic_cast<MintLookAndFeel*> (&getLookAndFeel());
    const auto th = laf ? laf->theme : Theme();
    auto r = getLocalBounds();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1e2128), 0, 0, juce::Colour (0xff15171c), 0, (float) r.getHeight(), false));
    g.fillRect (r);
    g.setColour (juce::Colour (0xff08090b));
    g.fillRect (r.removeFromBottom (1));

    // logo
    auto logo = getLocalBounds().reduced (14, 8).withWidth (300);
    auto badge = juce::Rectangle<float> (34, 34).withCentre ({ (float) logo.getX() + 17.0f, (float) logo.getCentreY() });
    g.setGradientFill (juce::ColourGradient (th.accent.brighter (0.25f), badge.getX(), badge.getY(), th.accent2.darker (0.2f), badge.getRight(), badge.getBottom(), false));
    g.fillRoundedRectangle (badge, 9.0f);
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawRoundedRectangle (badge.reduced (0.5f), 9.0f, 1.0f);
    {
        // leaf mark
        juce::Path leaf;
        const auto c = badge.getCentre();
        leaf.startNewSubPath (c.x - 8, c.y + 8);
        leaf.cubicTo (c.x - 9, c.y - 4, c.x - 1, c.y - 10, c.x + 9, c.y - 9);
        leaf.cubicTo (c.x + 9, c.y + 1, c.x + 2, c.y + 9, c.x - 8, c.y + 8);
        leaf.closeSubPath();
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        g.fillPath (leaf);
        g.setColour (th.accent.darker (0.3f));
        g.drawLine (c.x - 7, c.y + 7, c.x + 6, c.y - 6, 1.4f);
    }
    auto txt = logo.withTrimmedLeft (44);
    g.setColour (th.text);
    g.setFont (uiFont (21.0f, true));
    g.drawText (product, txt.withTrimmedBottom (14), juce::Justification::bottomLeft);
    g.setColour (th.dim);
    g.setFont (uiFont (10.5f, true).withExtraKerningFactor (0.06f));
    g.drawText (sub.toUpperCase(), txt.removeFromBottom (14), juce::Justification::bottomLeft);

    // preset display
    auto n = nameArea.toFloat();
    g.setColour (juce::Colour (0xff0d0f12));
    g.fillRoundedRectangle (n, 5.0f);
    g.setColour (th.border);
    g.drawRoundedRectangle (n.reduced (0.5f), 5.0f, 1.0f);
    juce::String cat;
    const int idx = proc.presets->getCurrentIndex();
    if (juce::isPositiveAndBelow (idx, proc.presets->getEntries().size()))
        cat = proc.presets->getEntries()[idx].category;
    auto inner = nameArea.reduced (10, 0);
    if (cat.isNotEmpty())
    {
        g.setColour (th.accent);
        g.setFont (uiFont (11.5f, true));
        const int cw = mint::ui::textWidth (uiFont (11.5f, true), cat.toUpperCase()) + 10;
        g.drawText (cat.toUpperCase(), inner.removeFromLeft (cw), juce::Justification::centredLeft);
    }
    {
        juce::Path a;
        const float ax = (float) nameArea.getRight() - 16.0f, ay = (float) nameArea.getCentreY();
        a.startNewSubPath (ax - 4, ay - 2); a.lineTo (ax, ay + 2); a.lineTo (ax + 4, ay - 2);
        g.setColour (th.dim);
        g.strokePath (a, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        inner.removeFromRight (22);
    }
    g.setColour (th.text);
    g.setFont (uiFont (16.0f, true));
    g.drawText (proc.presets->getCurrentName(), inner, juce::Justification::centredLeft, true);
    if (proc.presets->isDirty())
    {
        g.setColour (th.accent);
        g.setFont (uiFont (11.0f, true));
        g.drawText ("EDITED", inner, juce::Justification::centredRight);
    }
}

void PresetBar::mouseUp (const juce::MouseEvent& e)
{
    if (nameArea.contains (e.getPosition())) showPresetMenu();
}

void PresetBar::showPresetMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    const auto& entries = proc.presets->getEntries();
    std::map<juce::String, juce::PopupMenu> cats;
    juce::StringArray order;
    juce::PopupMenu user;
    for (int i = 0; i < entries.size(); ++i)
    {
        const auto& e = entries.getReference (i);
        const bool ticked = i == proc.presets->getCurrentIndex();
        if (e.factory)
        {
            if (! order.contains (e.category)) order.add (e.category);
            cats[e.category].addItem (i + 1, e.name, true, ticked);
        }
        else user.addItem (i + 1, e.name, true, ticked);
    }
    m.addSectionHeader ("FACTORY");
    for (auto& c : order) m.addSubMenu (c, cats[c]);
    m.addSeparator();
    m.addSectionHeader ("USER");
    if (user.getNumItems() == 0) m.addItem (-1, "(no user presets yet)", false);
    else m.addSubMenu ("User Presets", user);
    m.addSeparator();
    m.addItem (10000, "Init (default sound)");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (nameArea)),
                     [this] (int r) {
                         if (r == 10000) proc.presets->loadInit();
                         else if (r > 0) proc.presets->loadEntry (r - 1);
                     });
}

void PresetBar::showActionMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    m.addItem (1, "Save As...");
    m.addItem (2, "Import Preset...");
    m.addItem (3, "Export Preset...");
    m.addSeparator();
    m.addItem (4, "Delete Preset", proc.presets->currentIsUser());
    m.addItem (5, "Init (default sound)");
    m.addSeparator();
    m.addItem (6, "Open Preset Folder");
    m.addItem (7, "Rescan Presets");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuB), [this] (int r) {
        switch (r)
        {
            case 1: saveAs(); break;
            case 2: importPreset(); break;
            case 3: exportPreset(); break;
            case 4:
                juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete Preset",
                    "Delete \"" + proc.presets->getCurrentName() + "\"?", "Delete", "Cancel", this,
                    juce::ModalCallbackFunction::create ([this] (int ok) { if (ok) proc.presets->deleteCurrentUser(); }));
                break;
            case 5: proc.presets->loadInit(); break;
            case 6: proc.presets->userFolder().startAsProcess(); break;
            case 7: proc.presets->refresh(); break;
            default: break;
        }
    });
}

void PresetBar::saveAs()
{
    auto* w = new juce::AlertWindow ("Save Preset", "Enter a name for the preset:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&getLookAndFeel());
    const auto cur = proc.presets->getCurrentName();
    w->addTextEditor ("name", cur == "Init" ? juce::String ("My Preset") : cur);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r) {
        if (r == 1)
        {
            const auto name = w->getTextEditorContents ("name");
            if (! proc.presets->saveUser (name))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save Preset", "Could not save the preset.");
        }
    }), true);
}

void PresetBar::importPreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Import Preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                   juce::String ("*") + PresetManager::extension);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        const auto err = proc.presets->importFile (f);
        if (err.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Import Preset", err);
    });
}

void PresetBar::exportPreset()
{
    const auto start = juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
                           .getChildFile (juce::File::createLegalFileName (proc.presets->getCurrentName()) + PresetManager::extension);
    chooser = std::make_unique<juce::FileChooser> ("Export Preset", start, juce::String ("*") + PresetManager::extension);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc) {
                              const auto f = fc.getResult();
                              if (f == juce::File()) return;
                              if (! proc.presets->exportTo (f))
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Export Preset", "Could not write the file.");
                          });
}

//==============================================================================
StyledKeyboard::StyledKeyboard (juce::MidiKeyboardState& s, Theme t)
    : juce::MidiKeyboardComponent (s, juce::MidiKeyboardComponent::horizontalKeyboard), theme (t)
{
    setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff1a1a1a));
    setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, juce::Colour (0xff1b1e24));
    setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, t.dim);
    setScrollButtonsVisible (false);
    setOctaveForMiddleC (4);
}

void StyledKeyboard::drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour, juce::Colour)
{
    auto r = area.reduced (0.6f, 0).withTrimmedBottom (1.0f);
    juce::ColourGradient grad (juce::Colour (0xffdfe1e6), 0, r.getY(), juce::Colour (0xfff7f7f9), 0, r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 2.5f);
    if (isDown)
    {
        g.setColour (theme.accent.withAlpha (0.85f));
        g.fillRoundedRectangle (r, 2.5f);
    }
    else if (isOver)
    {
        g.setColour (theme.accent.withAlpha (0.15f));
        g.fillRoundedRectangle (r, 2.5f);
    }
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillRect (r.withHeight (3.0f));
    if (note % 12 == 0 && r.getWidth() > 9)
    {
        g.setColour (isDown ? juce::Colours::white : juce::Colour (0xff8a8f99));
        g.setFont (uiFont (std::min (11.0f, r.getWidth() * 0.8f)));
        g.drawText ("C" + juce::String (note / 12 - 1), r.withTrimmedBottom (3).removeFromBottom (14), juce::Justification::centred);
    }
}

void StyledKeyboard::drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour)
{
    auto r = area.withTrimmedBottom (1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (r.translated (1.0f, 1.0f), 2.0f);
    juce::ColourGradient grad (juce::Colour (0xff15161a), 0, r.getY(), juce::Colour (0xff2f323a), 0, r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 2.0f);
    if (isDown) { g.setColour (theme.accent); g.fillRoundedRectangle (r.reduced (1.0f), 2.0f); }
    else if (isOver) { g.setColour (theme.accent.withAlpha (0.25f)); g.fillRoundedRectangle (r, 2.0f); }
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRoundedRectangle (r.reduced (r.getWidth() * 0.18f, 0).withTrimmedTop (r.getHeight() * 0.72f).withTrimmedBottom (3), 1.5f);
}

//==============================================================================
void MintEditor::Root::paint (juce::Graphics& g)
{
    const auto th = theme ? *theme : Theme();
    g.setGradientFill (juce::ColourGradient (th.bgTop, 0, 0, th.bg, 0, (float) getHeight(), false));
    g.fillAll();
    juce::ColourGradient glow (th.accent.withAlpha (0.07f), (float) getWidth() * 0.5f, 40.0f,
                               juce::Colours::transparentBlack, (float) getWidth() * 0.5f, (float) getHeight() * 0.75f, true);
    g.setGradientFill (glow);
    g.fillAll();
    if (noise.isNull() || noise.getWidth() != getWidth())
    {
        noise = juce::Image (juce::Image::ARGB, getWidth(), getHeight(), true);
        juce::Random rnd (7);
        for (int y = 0; y < getHeight(); y += 2)
            for (int x = 0; x < getWidth(); x += 2)
                noise.setPixelAt (x, y, juce::Colours::white.withAlpha ((float) rnd.nextInt (8) / 255.0f));
    }
    g.drawImageAt (noise, 0, 0);
}

MintEditor::MintEditor (MintProcessor& p, Theme t, const juce::String& productName, const juce::String& subtitle,
                        int designW, int designH, bool showKeyboard, int kbLow, int kbHigh)
    : juce::AudioProcessorEditor (p), mproc (p), laf (t), header (p, productName, subtitle), dw (designW), dh (designH),
      hasKeyboard (showKeyboard)
{
    setLookAndFeel (&laf);
    tooltips.setLookAndFeel (&laf);
    root.theme = &laf.theme;
    addAndMakeVisible (root);
    root.addAndMakeVisible (header);
    root.addAndMakeVisible (root.body);
    if (hasKeyboard)
    {
        keyboard = std::make_unique<StyledKeyboard> (p.keyboardState, t);
        keyboard->setAvailableRange (kbLow, kbHigh);
        root.addAndMakeVisible (*keyboard);
    }
    root.setBounds (0, 0, dw, dh);
    header.setBounds (0, 0, dw, 54);
    const int kbH = hasKeyboard ? 74 : 0;
    root.body.setBounds (0, 54, dw, dh - 54 - kbH);
    if (keyboard)
    {
        keyboard->setBounds (8, dh - kbH + 2, dw - 16, kbH - 8);
        const int numWhite = [&] { int n = 0; for (int k = kbLow; k <= kbHigh; ++k) if (! juce::MidiMessage::isMidiNoteBlack (k)) ++n; return n; }();
        keyboard->setKeyWidth ((float) (dw - 16) / (float) numWhite);
    }

    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio ((double) dw / (double) dh);
        c->setSizeLimits (dw * 6 / 10, dh * 6 / 10, dw * 2, dh * 2);
    }
    setSize (dw, dh);
}

MintEditor::~MintEditor()
{
    tooltips.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void MintEditor::resized()
{
    const float s = (float) getWidth() / (float) dw;
    root.setTransform (juce::AffineTransform::scale (s));
}
} // namespace mint::ui
