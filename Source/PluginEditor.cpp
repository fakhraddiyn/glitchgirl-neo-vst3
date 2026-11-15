#include "PluginEditor.h"

#if GG_HAS_PANEL_ART
 #include "BinaryData.h"
#endif

//==============================================================================
const juce::Colour GlitchLookAndFeel::panel   { 0xff17181a };
const juce::Colour GlitchLookAndFeel::ink     { 0xff0b0c0d };
const juce::Colour GlitchLookAndFeel::accent  { 0xfff2621a };
const juce::Colour GlitchLookAndFeel::accent2 { 0xff43e04a };
const juce::Colour GlitchLookAndFeel::text    { 0xffe8e6e1 };
const juce::Colour GlitchLookAndFeel::dim     { 0xff7c7f85 };

GlitchLookAndFeel::GlitchLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, ink);
    setColour (juce::ComboBox::backgroundColourId,        ink);
    setColour (juce::ComboBox::textColourId,              text);
    setColour (juce::ComboBox::outlineColourId,           dim.withAlpha (0.6f));
    setColour (juce::ComboBox::arrowColourId,             accent);
    setColour (juce::PopupMenu::backgroundColourId,       ink);
    setColour (juce::PopupMenu::textColourId,             text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.8f));
    setColour (juce::PopupMenu::highlightedTextColourId,  ink);
    setColour (juce::Label::textColourId,                 text);
    setColour (juce::Slider::textBoxTextColourId,         text);
    setColour (juce::Slider::textBoxBackgroundColourId,   ink);
    setColour (juce::Slider::textBoxOutlineColourId,      juce::Colours::transparentBlack);
}

juce::Font GlitchLookAndFeel::getLabelFont (juce::Label&)
{
    return juce::Font (juce::FontOptions (12.0f));
}

void GlitchLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                          float sliderPos, float startAngle, float endAngle,
                                          juce::Slider& s)
{
    const auto area   = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const auto radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto centre = area.getCentre();
    const auto angle  = startAngle + sliderPos * (endAngle - startAngle);

    // body
    g.setColour (ink);
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

    g.setColour (dim.withAlpha (0.55f));
    g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 1.2f);

    // value arc
    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, radius - 2.0f, radius - 2.0f,
                       0.0f, startAngle, angle, true);
    g.setColour (s.isEnabled() ? accent : dim);
    g.strokePath (arc, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));

    // pointer
    juce::Path pointer;
    const float pw = 2.2f;
    pointer.addRoundedRectangle (-pw * 0.5f, -radius + 3.0f, pw, radius * 0.62f, 1.0f);
    g.setColour (text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));

    // hub
    g.setColour (accent.withAlpha (0.85f));
    g.fillEllipse (centre.x - 2.0f, centre.y - 2.0f, 4.0f, 4.0f);
}

void GlitchLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b,
                                          bool isHighlighted, bool isDown)
{
    auto area = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();

    g.setColour (on ? accent.withAlpha (0.92f) : ink);
    g.fillRoundedRectangle (area, 3.0f);

    g.setColour (on ? accent : (isHighlighted || isDown ? accent2.withAlpha (0.8f)
                                                        : dim.withAlpha (0.65f)));
    g.drawRoundedRectangle (area, 3.0f, 1.2f);

    g.setColour (on ? ink : text);
    g.setFont (juce::Font (juce::FontOptions (10.5f).withStyle ("Bold")));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0),
                      juce::Justification::centred, 2);
}

//==============================================================================
GGKnob::GGKnob (juce::AudioProcessorValueTreeState& state,
                const juce::String& paramID, const juce::String& caption)
    : captionText (caption)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 54, 13);
    slider.setPopupDisplayEnabled (true, true, getTopLevelComponent());
    addAndMakeVisible (slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, paramID, slider);
}

void GGKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (11);          // caption strip
    slider.setBounds (r);
}

void GGKnob::paint (juce::Graphics& g)
{
    g.setColour (GlitchLookAndFeel::text.withAlpha (0.92f));
    g.setFont (juce::Font (juce::FontOptions (9.5f).withStyle ("Bold")));
    g.drawFittedText (captionText, getLocalBounds().removeFromTop (11),
                      juce::Justification::centred, 1);
}

//==============================================================================
GlitchGirlAudioProcessorEditor::Content::Content (GlitchGirlAudioProcessor& p)
    : proc (p)
{
#if GG_HAS_PANEL_ART
    panelArt = juce::ImageCache::getFromMemory (BinaryData::panel_png,
                                                BinaryData::panel_pngSize);
#endif

    auto& state = proc.apvts;

    // ---- GLITCH TYPE -------------------------------------------------------
    formABox.addItemList ({ "SWEEP", "POP", "RANDOM", "STAIR", "PULSE", "CHAOS" }, 1);
    formBBox.addItemList ({ "SWEEP", "POP", "RANDOM", "STAIR", "PULSE", "CHAOS" }, 1);
    addAndMakeVisible (formABox);
    addAndMakeVisible (formBBox);
    formAAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        state, GGParam::formA, formABox);
    formBAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        state, GGParam::formB, formBBox);

    knob (GGParam::speedA,     "A SPEED");
    knob (GGParam::speedB,     "B SPEED");
    knob (GGParam::formOffset, "A/B OFFSET");

    // ---- GLITCH LEVELS -----------------------------------------------------
    knob (GGParam::lLarge, "L LARGE");
    knob (GGParam::rLarge, "R LARGE");
    knob (GGParam::lMid,   "L MID");
    knob (GGParam::rMid,   "R MID");
    knob (GGParam::lMicro, "L MICRO");
    knob (GGParam::rMicro, "R MICRO");

    // ---- GLITCH TRICKS -----------------------------------------------------
    knob (GGParam::lDice,  "L DICE");
    knob (GGParam::rDice,  "R DICE");
    knob (GGParam::lSlice, "L SLICE");
    knob (GGParam::rSlice, "R SLICE");

    addAndMakeVisible (clicksButton);
    clicksAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, GGParam::clicks, clicksButton);

    // ---- BYPASS ------------------------------------------------------------
    knob (GGParam::wetDry, "WET/DRY MIX");
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, GGParam::bypass, bypassButton);

    // ---- VOLUME ------------------------------------------------------------
    knob (GGParam::volume, "OVERALL VOLUME");
    addAndMakeVisible (muteButton);
    muteAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, GGParam::mute, muteButton);
}

GGKnob* GlitchGirlAudioProcessorEditor::Content::knob (const juce::String& id,
                                                       const juce::String& caption)
{
    auto k = std::make_unique<GGKnob> (proc.apvts, id, caption);
    auto* raw = k.get();
    addAndMakeVisible (*raw);
    knobs.push_back (std::move (k));
    return raw;
}

void GlitchGirlAudioProcessorEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (GlitchLookAndFeel::ink);

    if (panelArt.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (panelArt, getLocalBounds().toFloat(),
                     juce::RectanglePlacement::fillDestination);
        // Light veil only - enough to keep text legible, not enough to bury the art.
        g.setColour (GlitchLookAndFeel::ink.withAlpha (0.22f));
        g.fillRect (getLocalBounds());
    }
    else
    {
        // subtle scanline texture when there's no artwork
        g.setColour (GlitchLookAndFeel::panel);
        for (int y = 0; y < getHeight(); y += 4)
            g.fillRect (0, y, getWidth(), 2);
    }

    // ---- header ------------------------------------------------------------
    // The original panel art carries its own title bar and copyright strip, so
    // only draw ours when there's no artwork to collide with.
    const bool drawChrome = ! panelArt.isValid();

    auto header = getLocalBounds().removeFromTop (34).reduced (10, 6);

    if (drawChrome)
    {
    g.setColour (GlitchLookAndFeel::text);
    g.setFont (juce::Font (juce::FontOptions (19.0f).withStyle ("Bold")));
    g.drawText ("GLITCHGIRL", header.removeFromLeft (124),
                juce::Justification::centredLeft);

    auto badge = header.removeFromLeft (52).reduced (0, 1);
    g.setColour (GlitchLookAndFeel::accent);
    g.fillRoundedRectangle (badge.toFloat(), 2.5f);
    g.setColour (GlitchLookAndFeel::ink);
    g.setFont (juce::Font (juce::FontOptions (13.0f).withStyle ("Bold")));
    g.drawText ("[NEO]", badge, juce::Justification::centred);

    g.setColour (GlitchLookAndFeel::dim);
    g.setFont (juce::Font (juce::FontOptions (9.0f)));
    g.drawText ("DARKWARE", header, juce::Justification::centredRight);
    }

    // ---- cluster boxes -----------------------------------------------------
    // Opaque enough that captions stay readable, sheer enough that the panel
    // still shows through behind them.
    const float boxAlpha = panelArt.isValid() ? 0.74f : 0.88f;

    for (const auto& c : clusters)
    {
        auto b = c.bounds.toFloat();

        g.setColour (GlitchLookAndFeel::panel.withAlpha (boxAlpha));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (GlitchLookAndFeel::dim.withAlpha (0.45f));
        g.drawRoundedRectangle (b, 4.0f, 1.0f);

        auto titleArea = c.bounds;
        auto tab = titleArea.removeFromTop (15).removeFromLeft (
            juce::jmin (c.bounds.getWidth(), 11 + c.title.length() * 7));

        g.setColour (GlitchLookAndFeel::ink);
        g.fillRoundedRectangle (tab.toFloat().translated (4.0f, 3.0f), 2.5f);
        g.setColour (GlitchLookAndFeel::accent2);
        g.setFont (juce::Font (juce::FontOptions (9.5f).withStyle ("Bold")));
        g.drawText (c.title, tab.translated (4, 3), juce::Justification::centred);
    }

    // ---- footer ------------------------------------------------------------
    if (drawChrome)
    {
        auto footer = getLocalBounds().removeFromBottom (26).reduced (10, 4);
        g.setColour (GlitchLookAndFeel::ink.withAlpha (0.85f));
        g.fillRoundedRectangle (footer.toFloat(), 3.0f);
        g.setColour (GlitchLookAndFeel::dim);
        g.setFont (juce::Font (juce::FontOptions (9.0f)));
        g.drawText (juce::String::fromUTF8 ("(C) 2005 DARKWARE  \xe2\x80\xa2  VST3 REBUILD 2026"),
                    footer, juce::Justification::centred);
    }
}

void GlitchGirlAudioProcessorEditor::Content::addCluster (const juce::String& title,
                                                          juce::Rectangle<int> bounds)
{
    clusters.push_back ({ title, bounds });
}

void GlitchGirlAudioProcessorEditor::Content::resized()
{
    clusters.clear();

    auto layoutKnobGrid = [] (juce::Rectangle<int> area,
                              const std::vector<GGKnob*>& items,
                              int cols)
    {
        if (items.empty()) return;
        const int rows = (int) ((items.size() + (size_t) cols - 1) / (size_t) cols);
        const int cw = area.getWidth()  / cols;
        const int ch = area.getHeight() / juce::jmax (1, rows);

        for (size_t i = 0; i < items.size(); ++i)
        {
            const int r = (int) i / cols;
            const int c = (int) i % cols;
            items[i]->setBounds (juce::Rectangle<int> (area.getX() + c * cw,
                                                       area.getY() + r * ch,
                                                       cw, ch).reduced (3));
        }
    };

    // Index map follows construction order in the constructor.
    auto* kSpeedA = knobs[0].get();
    auto* kSpeedB = knobs[1].get();
    auto* kOffset = knobs[2].get();

    std::vector<GGKnob*> levels { knobs[3].get(), knobs[4].get(), knobs[5].get(),
                                  knobs[6].get(), knobs[7].get(), knobs[8].get() };

    std::vector<GGKnob*> tricks { knobs[9].get(),  knobs[10].get(),
                                  knobs[11].get(), knobs[12].get() };

    auto* kMix = knobs[13].get();
    auto* kVol = knobs[14].get();

    // ---- GLITCH TYPE (top-left) -------------------------------------------
    {
        juce::Rectangle<int> box (10, 42, 206, 206);
        addCluster ("GLITCH TYPE", box);
        auto inner = box.reduced (8); inner.removeFromTop (12);

        auto rowA = inner.removeFromTop (24);
        formABox.setBounds (rowA.reduced (2, 2));
        auto rowB = inner.removeFromTop (24);
        formBBox.setBounds (rowB.reduced (2, 2));

        inner.removeFromTop (4);
        layoutKnobGrid (inner, { kSpeedA, kSpeedB, kOffset }, 3);
    }

    // ---- GLITCH LEVELS (top-right) ----------------------------------------
    {
        juce::Rectangle<int> box (222, 42, 200, 206);
        addCluster ("GLITCH LEVELS", box);
        auto inner = box.reduced (8); inner.removeFromTop (12);
        layoutKnobGrid (inner, levels, 2);
    }

    // ---- GLITCH TRICKS (bottom-left) --------------------------------------
    {
        juce::Rectangle<int> box (10, 256, 206, 212);
        addCluster ("GLITCH TRICKS", box);
        auto inner = box.reduced (8); inner.removeFromTop (12);

        auto buttonRow = inner.removeFromBottom (24);
        clicksButton.setBounds (buttonRow.reduced (4, 2));

        layoutKnobGrid (inner, tricks, 2);
    }

    // ---- BYPASS (right, middle) -------------------------------------------
    {
        juce::Rectangle<int> box (222, 256, 200, 100);
        addCluster ("BYPASS", box);
        auto inner = box.reduced (8); inner.removeFromTop (12);

        kMix->setBounds (inner.removeFromLeft (96).reduced (3));
        bypassButton.setBounds (inner.reduced (4, 26));
    }

    // ---- VOLUME (right, lower) --------------------------------------------
    {
        juce::Rectangle<int> box (222, 364, 200, 104);
        addCluster ("VOLUME", box);
        auto inner = box.reduced (8); inner.removeFromTop (12);

        kVol->setBounds (inner.removeFromLeft (96).reduced (3));
        muteButton.setBounds (inner.reduced (4, 28));
    }
}

//==============================================================================
GlitchGirlAudioProcessorEditor::GlitchGirlAudioProcessorEditor (GlitchGirlAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), content (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.setSize (designW, designH);

    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio ((double) designW / (double) designH);
        c->setSizeLimits (designW, designH, designW * 2, designH * 2);
    }

    setSize (designW, designH);
}

GlitchGirlAudioProcessorEditor::~GlitchGirlAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void GlitchGirlAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (GlitchLookAndFeel::ink);
}

void GlitchGirlAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) designW;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, designW, designH);
}
