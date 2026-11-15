#include "PluginEditor.h"
#include "BinaryData.h"

//==============================================================================
const juce::Colour GlitchLookAndFeel::ink     { 0xff0b0c0d };
const juce::Colour GlitchLookAndFeel::accent  { 0xfff2621a };
const juce::Colour GlitchLookAndFeel::accent2 { 0xff43e04a };
const juce::Colour GlitchLookAndFeel::text    { 0xfff2f0ec };
const juce::Colour GlitchLookAndFeel::dim     { 0xff9aa0a6 };

GlitchLookAndFeel::GlitchLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId,  ink.withAlpha (0.82f));
    setColour (juce::ComboBox::textColourId,        text);
    setColour (juce::ComboBox::outlineColourId,     accent.withAlpha (0.55f));
    setColour (juce::ComboBox::arrowColourId,       accent);
    setColour (juce::PopupMenu::backgroundColourId, ink);
    setColour (juce::PopupMenu::textColourId,       text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
    setColour (juce::PopupMenu::highlightedTextColourId,       ink);
    setColour (juce::TextButton::buttonColourId,    ink.withAlpha (0.7f));
    setColour (juce::TextButton::textColourOffId,   text);
}

juce::Font GlitchLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (juce::FontOptions (10.0f).withStyle ("Bold"));
}

void GlitchLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                      int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    g.setColour (ink.withAlpha (0.80f));
    g.fillRoundedRectangle (r, 2.5f);
    g.setColour (box.isMouseOver() ? accent : accent.withAlpha (0.45f));
    g.drawRoundedRectangle (r, 2.5f, 1.0f);

    juce::Path tri;
    const float cx = (float) width - 9.0f, cy = (float) height * 0.5f;
    tri.addTriangle (cx - 3.5f, cy - 2.0f, cx + 3.5f, cy - 2.0f, cx, cy + 2.5f);
    g.setColour (accent);
    g.fillPath (tri);
}

void GlitchLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                          float sliderPos, float startAngle, float endAngle,
                                          juce::Slider& s)
{
    const auto area   = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (1.5f);
    const auto radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto centre = area.getCentre();
    const auto angle  = startAngle + sliderPos * (endAngle - startAngle);
    const bool hot    = s.isMouseOverOrDragging();

    // socket
    g.setColour (ink.withAlpha (0.88f));
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

    // value arc
    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, radius - 1.5f, radius - 1.5f,
                       0.0f, startAngle, angle, true);
    g.setColour (hot ? accent2 : accent);
    g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));

    g.setColour ((hot ? accent2 : accent).withAlpha (0.55f));
    g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 1.0f);

    // pointer
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.1f, -radius + 2.5f, 2.2f, radius * 0.6f, 1.0f);
    g.setColour (text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void GlitchLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b,
                                          bool isHighlighted, bool)
{
    auto area = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();

    g.setColour (on ? accent.withAlpha (0.92f) : ink.withAlpha (0.78f));
    g.fillRoundedRectangle (area, 2.5f);
    g.setColour (on ? accent : (isHighlighted ? accent2 : accent.withAlpha (0.42f)));
    g.drawRoundedRectangle (area, 2.5f, 1.0f);

    g.setColour (on ? ink : text);
    g.setFont (juce::Font (juce::FontOptions (9.0f).withStyle ("Bold")));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, 1);
}

//==============================================================================
GGKnob::GGKnob (juce::AudioProcessorValueTreeState& state,
                const juce::String& paramID, const juce::String& displayName)
    : name (displayName)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                         juce::MathConstants<float>::pi * 2.8f, true);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, paramID, *this);
}

juce::String GGKnob::readout() const
{
    return name + "   " + juce::String (juce::roundToInt (getValue() * 100.0)) + "%";
}

void GGKnob::mouseEnter (const juce::MouseEvent& e)
{
    juce::Slider::mouseEnter (e);
    if (onHover) onHover (readout());
}

void GGKnob::mouseExit (const juce::MouseEvent& e)
{
    juce::Slider::mouseExit (e);
    if (onHover) onHover ({});
}

//==============================================================================
void GGScope::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();

    g.setColour (GlitchLookAndFeel::ink.withAlpha (0.72f));
    g.fillRoundedRectangle (r, 2.0f);
    g.setColour (GlitchLookAndFeel::accent.withAlpha (0.35f));
    g.drawRoundedRectangle (r, 2.0f, 1.0f);

    const int   n   = GlitchGirlAudioProcessor::scopeSize;
    const int   wp  = proc.scopeWrite.load();
    const float midY = r.getCentreY();
    const float amp  = r.getHeight() * 0.44f;

    g.setColour (GlitchLookAndFeel::accent2.withAlpha (0.22f));
    g.drawHorizontalLine ((int) midY, r.getX(), r.getRight());

    juce::Path p;
    bool started = false;
    for (int i = 0; i < n; ++i)
    {
        const int   idx = (wp + i) % n;
        const float v   = proc.scopeBuf[(size_t) idx];
        const float x   = r.getX() + r.getWidth() * ((float) i / (float) (n - 1));
        const float y   = midY - juce::jlimit (-1.0f, 1.0f, v) * amp;
        if (! started) { p.startNewSubPath (x, y); started = true; }
        else            p.lineTo (x, y);
    }

    g.setColour (GlitchLookAndFeel::accent2);
    g.strokePath (p, juce::PathStrokeType (1.0f));
}

//==============================================================================
GlitchGirlAudioProcessorEditor::Content::Content (GlitchGirlAudioProcessor& p)
    : proc (p), scope (p)
{
    panelNormal = juce::ImageCache::getFromMemory (BinaryData::panel_png,     BinaryData::panel_pngSize);
    panelEgg    = juce::ImageCache::getFromMemory (BinaryData::panel_egg_png, BinaryData::panel_egg_pngSize);
    mouthImg    = juce::ImageCache::getFromMemory (BinaryData::mouth_png,     BinaryData::mouth_pngSize);

    auto& st = proc.apvts;
    auto hover = [this] (const juce::String& s) { setStatus (s); };

    // ---- GLITCH TYPE (left, under the painted label) -----------------------
    formABox.addItemList ({ "SWEEP", "POP", "RANDOM", "STAIR", "PULSE", "CHAOS" }, 1);
    formBBox.addItemList ({ "SWEEP", "POP", "RANDOM", "STAIR", "PULSE", "CHAOS" }, 1);
    addAndMakeVisible (formABox);
    addAndMakeVisible (formBBox);
    formAAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        st, GGParam::formA, formABox);
    formBAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        st, GGParam::formB, formBBox);

    addKnob (GGParam::speedA,     "GLITCH FORM A CYCLING SPEED", 48,  243, 32);
    addKnob (GGParam::speedB,     "GLITCH FORM B CYCLING SPEED", 90,  243, 32);
    addKnob (GGParam::formOffset, "GLITCH FORM A & B OFFSET",    132, 243, 32);

    // ---- GLITCH LEVELS (right, under the painted label) --------------------
    addKnob (GGParam::lLarge, "L LARGE GLITCH LEVEL", 277, 172, 32);
    addKnob (GGParam::rLarge, "R LARGE GLITCH LEVEL", 332, 172, 32);
    addKnob (GGParam::lMid,   "L MID GLITCH LEVEL",   277, 219, 32);
    addKnob (GGParam::rMid,   "R MID GLITCH LEVEL",   332, 219, 32);
    addKnob (GGParam::lMicro, "L MICRO GLITCH LEVEL", 277, 266, 32);
    addKnob (GGParam::rMicro, "R MICRO GLITCH LEVEL", 332, 266, 32);

    // ---- GLITCH TRICKS (lower left, above the painted label) ---------------
    addKnob (GGParam::lDice,  "L DICE POINT",  48,  320, 32);
    addKnob (GGParam::rDice,  "R DICE POINT",  97,  320, 32);
    addKnob (GGParam::lSlice, "L SLICE POINT", 48,  366, 32);
    addKnob (GGParam::rSlice, "R SLICE POINT", 97,  366, 32);

    addAndMakeVisible (clicksButton);
    clicksAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        st, GGParam::clicks, clicksButton);

    // ---- BYPASS / VOLUME / MUTE (edges, by their painted labels) -----------
    addKnob (GGParam::wetDry, "WET/DRY MIX",    104, 62, 34);
    addKnob (GGParam::volume, "OVERALL VOLUME", 325, 62, 34);

    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        st, GGParam::bypass, bypassButton);
    addAndMakeVisible (muteButton);
    muteAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        st, GGParam::mute, muteButton);

    // ---- bottom bar: presets, sync, freeze ---------------------------------
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0) proc.setCurrentProgram (idx);
    };
    addAndMakeVisible (presetBox);

    divisionBox.addItemList (divisionNamesForUI(), 1);
    addAndMakeVisible (divisionBox);
    divAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        st, GGParam::division, divisionBox);

    addAndMakeVisible (syncButton);
    syncAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        st, GGParam::tempoSync, syncButton);

    addAndMakeVisible (freezeButton);
    freezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        st, GGParam::freeze, freezeButton);

    addAndMakeVisible (scope);

    // ---- art-only toggle ---------------------------------------------------
    artButton.setButtonText ("ART");
    artButton.onClick = [this] { setArtOnly (! artOnly); };
    addAndMakeVisible (artButton);

    for (auto& k : knobs)
        k->onHover = hover;
}

juce::StringArray GlitchGirlAudioProcessorEditor::Content::divisionNamesForUI()
{
    juce::StringArray a;
    for (int i = 0; i < kNumDivisions; ++i)
        a.add (kDivisions[i].name);
    return a;
}

GGKnob* GlitchGirlAudioProcessorEditor::Content::addKnob (const juce::String& id,
                                                          const juce::String& name,
                                                          int cx, int cy, int size)
{
    auto k = std::make_unique<GGKnob> (proc.apvts, id, name);
    auto* raw = k.get();
    raw->setBounds (cx - size / 2, cy - size / 2, size, size);
    addAndMakeVisible (*raw);
    knobs.push_back (std::move (k));
    return raw;
}

void GlitchGirlAudioProcessorEditor::Content::setStatus (const juce::String& s)
{
    status = s;
    statusSetMs = juce::Time::getMillisecondCounter();
    repaint();
}

void GlitchGirlAudioProcessorEditor::Content::setArtOnly (bool shouldHide)
{
    artOnly = shouldHide;

    for (auto& k : knobs) k->setVisible (! artOnly);
    formABox.setVisible (! artOnly);
    formBBox.setVisible (! artOnly);
    presetBox.setVisible (! artOnly);
    divisionBox.setVisible (! artOnly);
    bypassButton.setVisible (! artOnly);
    muteButton.setVisible (! artOnly);
    clicksButton.setVisible (! artOnly);
    syncButton.setVisible (! artOnly);
    freezeButton.setVisible (! artOnly);
    scope.setVisible (! artOnly);

    artButton.setButtonText (artOnly ? "UI" : "ART");
    repaint();
}

//==============================================================================
void GlitchGirlAudioProcessorEditor::Content::tick()
{
    const float newLevel = proc.uiLevel.load();
    level += (newLevel - level) * 0.35f;

    const uint32_t hits = proc.uiGlitchHits.load();
    if (hits != lastHits)
    {
        lastHits = hits;
        flashFrames = 3;
    }
    else if (flashFrames > 0)
    {
        --flashFrames;
    }

    repaint();
}

void GlitchGirlAudioProcessorEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (GlitchLookAndFeel::ink);

    const juce::Image& panel = easterEgg ? panelEgg : panelNormal;
    const auto full = getLocalBounds();

    if (panel.isValid())
    {
        g.drawImage (panel, full.toFloat(), juce::RectanglePlacement::fillDestination);

        // ---- glitch flicker on hits ---------------------------------------
        if (flashFrames > 0)
        {
            const int bands = 2 + flickerRng.nextInt (3);
            for (int i = 0; i < bands; ++i)
            {
                const int by = flickerRng.nextInt (juce::jmax (1, full.getHeight() - 24));
                const int bh = 4 + flickerRng.nextInt (18);
                const int dx = flickerRng.nextInt (17) - 8;

                juce::Graphics::ScopedSaveState ss (g);
                g.reduceClipRegion (0, by, full.getWidth(), bh);
                g.drawImage (panel,
                             juce::Rectangle<float> ((float) dx, (float) 0,
                                                     (float) full.getWidth(),
                                                     (float) full.getHeight()),
                             juce::RectanglePlacement::stretchToFit);
            }

            // red/cyan fringe
            g.setColour (juce::Colour (0xffff2b2b).withAlpha (0.10f));
            g.fillRect (full.withTrimmedRight (3));
            g.setColour (juce::Colour (0xff2bffff).withAlpha (0.08f));
            g.fillRect (full.withTrimmedLeft (3));
        }

        // ---- audio-reactive mouth -----------------------------------------
        if (mouthImg.isValid())
        {
            const float open = juce::jlimit (0.0f, 1.0f, level);
            const float sx = (float) full.getWidth()  / 432.0f;
            const float sy = (float) full.getHeight() / 532.0f;

            const float mw = 62.0f * sx;
            const float mh = 37.0f * sy * (1.0f + open * 0.75f);
            const float mx = 169.0f * sx;
            const float my = 106.0f * sy;

            g.drawImage (mouthImg, juce::Rectangle<float> (mx, my, mw, mh),
                         juce::RectanglePlacement::stretchToFit);
        }
    }
}

void GlitchGirlAudioProcessorEditor::Content::paintOverChildren (juce::Graphics& g)
{
    if (artOnly)
        return;

    // ---- status line: shows the hovered control's full original name -------
    auto strip = juce::Rectangle<int> (16, 430, getWidth() - 32, 15);

    g.setColour (GlitchLookAndFeel::ink.withAlpha (0.74f));
    g.fillRoundedRectangle (strip.toFloat(), 2.0f);

    g.setFont (juce::Font (juce::FontOptions (9.5f).withStyle ("Bold")));
    g.setColour (status.isEmpty() ? GlitchLookAndFeel::dim : GlitchLookAndFeel::accent2);
    g.drawText (status.isEmpty() ? juce::String ("HOVER A CONTROL") : status,
                strip.reduced (6, 0), juce::Justification::centredLeft);
}

void GlitchGirlAudioProcessorEditor::Content::mouseDown (const juce::MouseEvent& e)
{
    // Easter egg: three clicks on her mouth. "If you find the easter egg,
    // good on you..." - the 2005 build's own words.
    const float sx = (float) getWidth()  / 432.0f;
    const float sy = (float) getHeight() / 532.0f;
    const juce::Rectangle<float> mouthZone (169.0f * sx, 106.0f * sy, 62.0f * sx, 37.0f * sy);

    if (mouthZone.contains (e.position))
    {
        const auto now = juce::Time::getMillisecondCounter();
        mouthClicks = (now - lastMouthClickMs < 900) ? mouthClicks + 1 : 1;
        lastMouthClickMs = now;

        if (mouthClicks >= 3)
        {
            mouthClicks = 0;
            easterEgg = ! easterEgg;
            setStatus (easterEgg ? "GLITCH IS DEAD, DIDN'T THEY TELL YOU?"
                                 : "YES, TIS GLITCHGIRL, NEO-FIED.");
            repaint();
        }
    }
}

void GlitchGirlAudioProcessorEditor::Content::mouseDoubleClick (const juce::MouseEvent& e)
{
    // Double-click bare artwork to toggle the clean view.
    for (auto& k : knobs)
        if (k->getBounds().contains (e.getPosition()))
            return;

    setArtOnly (! artOnly);
}

void GlitchGirlAudioProcessorEditor::Content::resized()
{
    // ---- GLITCH TYPE selectors --------------------------------------------
    formABox.setBounds (28, 186, 104, 17);
    formBBox.setBounds (28, 206, 104, 17);

    // ---- GLITCH TRICKS toggle (clear of the painted label at x<70) --------
    clicksButton.setBounds (80, 399, 104, 16);

    // ---- edge buttons ------------------------------------------------------
    bypassButton.setBounds (86, 88, 42, 16);
    muteButton  .setBounds (306, 88, 42, 16);

    // ---- bottom bar --------------------------------------------------------
    // The painted copyright strip runs from roughly y=503 down, so everything
    // here stays above it.
    auto row = juce::Rectangle<int> (16, 449, getWidth() - 32, 18);
    presetBox  .setBounds (row.removeFromLeft (148));
    row.removeFromLeft (5);
    syncButton .setBounds (row.removeFromLeft (40).reduced (0, 1));
    row.removeFromLeft (4);
    divisionBox.setBounds (row.removeFromLeft (56));
    row.removeFromLeft (4);
    freezeButton.setBounds (row.reduced (0, 1));

    scope.setBounds (16, 472, getWidth() - 32, 25);

    artButton.setBounds (getWidth() - 44, 7, 32, 15);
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
    startTimerHz (30);
}

GlitchGirlAudioProcessorEditor::~GlitchGirlAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void GlitchGirlAudioProcessorEditor::timerCallback()
{
    content.tick();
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
