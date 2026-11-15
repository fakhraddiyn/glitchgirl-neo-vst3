#include "PluginEditor.h"
#include "BinaryData.h"

//==============================================================================
namespace
{
    juce::Image loadPng (const char* data, int size)
    {
        return juce::ImageCache::getFromMemory (data, size);
    }

    // Tube/hose runs traced off the panel artwork, in 432x532 panel space.
    // Pulses of light travel along these.
    struct Tube { std::vector<juce::Point<float>> pts; float speed; float phase; };

    const std::vector<Tube>& tubes()
    {
        static const std::vector<Tube> t = {
            // left of her head, down past the shoulder
            { { {211,118},{188,133},{163,152},{140,176},{124,203},{116,228} }, 0.26f, 0.00f },
            // right of her head, out to the machinery
            { { {246,122},{268,132},{288,146},{303,163},{312,182} },          0.33f, 0.45f },
            // lower-left arm hose
            { { {118,243},{131,266},{146,286},{163,302} },                    0.22f, 0.70f },
            // right flank hose running down
            { { {352,196},{362,218},{368,243},{366,268} },                    0.29f, 0.20f },
            // collar feed
            { { {196,150},{206,160},{219,163},{232,158} },                    0.40f, 0.60f },
        };
        return t;
    }

    juce::Path tubePath (const Tube& t, float sx, float sy)
    {
        juce::Path p;
        if (t.pts.empty()) return p;
        p.startNewSubPath (t.pts[0].x * sx, t.pts[0].y * sy);
        for (size_t i = 1; i < t.pts.size(); ++i)
            p.lineTo (t.pts[i].x * sx, t.pts[i].y * sy);
        return p;
    }
}

//==============================================================================
FilmKnob::FilmKnob (juce::AudioProcessorValueTreeState& state,
                    const juce::String& paramID, const juce::String& displayName,
                    const juce::Image& strip, int frameW, int frameH, int numFrames)
    : name (displayName), film (strip), fw (frameW), fh (frameH), frames (juce::jmax (1, numFrames))
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, paramID, *this);
}

juce::String FilmKnob::readout()
{
    return name + "   " + getTextFromValue (getValue());
}

void FilmKnob::paint (juce::Graphics& g)
{
    if (! film.isValid()) return;

    const double prop = (getMaximum() > getMinimum())
        ? (getValue() - getMinimum()) / (getMaximum() - getMinimum()) : 0.0;

    const int idx = juce::jlimit (0, frames - 1,
                                  (int) std::round (prop * (double) (frames - 1)));

    // blit just the frame for this value out of the filmstrip
    g.drawImage (film,
                 0, 0, getWidth(), getHeight(),
                 0, idx * fh, fw, fh,
                 false);
}

void FilmKnob::mouseEnter (const juce::MouseEvent& e)
{
    juce::Slider::mouseEnter (e);
    if (onHover) onHover (readout());
}

void FilmKnob::mouseExit (const juce::MouseEvent& e)
{
    juce::Slider::mouseExit (e);
    if (onHover) onHover ({});
}

//==============================================================================
FilmButton::FilmButton (juce::AudioProcessorValueTreeState& state,
                        const juce::String& paramID, const juce::String& displayName,
                        const juce::Image& strip)
    : juce::Button (displayName), name (displayName), film (strip)
{
    setClickingTogglesState (true);
    if (film.isValid()) { fw = film.getWidth(); fh = film.getHeight() / 2; }
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, paramID, *this);
}

void FilmButton::paintButton (juce::Graphics& g, bool, bool)
{
    if (! film.isValid()) return;
    const int idx = getToggleState() ? 1 : 0;
    g.drawImage (film, 0, 0, getWidth(), getHeight(), 0, idx * fh, fw, fh, false);
}

void FilmButton::mouseEnter (const juce::MouseEvent& e)
{
    juce::Button::mouseEnter (e);
    if (onHover) onHover (name + (getToggleState() ? "   ON" : "   OFF"));
}

void FilmButton::mouseExit (const juce::MouseEvent& e)
{
    juce::Button::mouseExit (e);
    if (onHover) onHover ({});
}

//==============================================================================
FilmFader::FilmFader (juce::AudioProcessorValueTreeState& state,
                      const juce::String& paramID, const juce::String& displayName,
                      const juce::Image& asset, int trackH)
    : name (displayName)
{
    setSliderStyle (juce::Slider::LinearVertical);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);

    if (asset.isValid())
    {
        track = asset.getClippedImage ({ 0, 0, asset.getWidth(), trackH });
        thumb = asset.getClippedImage ({ 0, trackH, asset.getWidth(),
                                         asset.getHeight() - trackH });
    }

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, paramID, *this);
}

void FilmFader::paint (juce::Graphics& g)
{
    if (track.isValid())
        g.drawImage (track, getLocalBounds().toFloat(),
                     juce::RectanglePlacement::stretchToFit, false);

    if (thumb.isValid())
    {
        const double prop = (getMaximum() > getMinimum())
            ? (getValue() - getMinimum()) / (getMaximum() - getMinimum()) : 0.0;

        const int th = juce::jmax (6, getHeight() / 5);
        const int ty = (int) std::round ((1.0 - prop) * (getHeight() - th));
        g.drawImage (thumb, 0, ty, getWidth(), th,
                     0, 0, thumb.getWidth(), thumb.getHeight(), false);
    }
}

void FilmFader::mouseEnter (const juce::MouseEvent& e)
{
    juce::Slider::mouseEnter (e);
    if (onHover) onHover (name + "   " + getTextFromValue (getValue()));
}

void FilmFader::mouseExit (const juce::MouseEvent& e)
{
    juce::Slider::mouseExit (e);
    if (onHover) onHover ({});
}

//==============================================================================
void GGScope::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (GGCol::ink.withAlpha (0.72f));
    g.fillRoundedRectangle (r, 2.0f);
    g.setColour (GGCol::accent.withAlpha (0.35f));
    g.drawRoundedRectangle (r, 2.0f, 1.0f);

    const int n = GlitchGirlAudioProcessor::scopeSize;
    const int wp = proc.scopeWrite.load();
    const float midY = r.getCentreY(), amp = r.getHeight() * 0.44f;

    g.setColour (GGCol::accent2.withAlpha (0.22f));
    g.drawHorizontalLine ((int) midY, r.getX(), r.getRight());

    juce::Path p;
    for (int i = 0; i < n; ++i)
    {
        const float v = proc.scopeBuf[(size_t) ((wp + i) % n)];
        const float x = r.getX() + r.getWidth() * ((float) i / (float) (n - 1));
        const float y = midY - juce::jlimit (-1.0f, 1.0f, v) * amp;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (GGCol::accent2);
    g.strokePath (p, juce::PathStrokeType (1.0f));
}

//==============================================================================
GlitchGirlAudioProcessorEditor::Content::Content (GlitchGirlAudioProcessor& p)
    : proc (p), scope (p)
{
    baseArt  = loadPng (BinaryData::base_png,        BinaryData::base_pngSize);
    suitArt  = loadPng (BinaryData::suit_png,        BinaryData::suit_pngSize);
    mouthArt = loadPng (BinaryData::mouth_png,       BinaryData::mouth_pngSize);
    knobBig  = loadPng (BinaryData::knob_big_png,    BinaryData::knob_big_pngSize);
    knobGreen= loadPng (BinaryData::knob_green_png,  BinaryData::knob_green_pngSize);
    knobGrey = loadPng (BinaryData::knob_grey_png,   BinaryData::knob_grey_pngSize);
    ledRed   = loadPng (BinaryData::led_red_png,     BinaryData::led_red_pngSize);
    ledGreen = loadPng (BinaryData::led_green_png,   BinaryData::led_green_pngSize);
    faderArt = loadPng (BinaryData::fader_png,       BinaryData::fader_pngSize);

    auto& st = proc.apvts;

    // ---- BYPASS: the big 0..100 knob with the red LED beneath --------------
    addKnob (GGParam::wetDry, "WET/DRY MIX", 47, 47, knobBig, 46, 50, 36, 46, 50);
    addButton (GGParam::bypass, "INSTANT BYPASS", 46, 92);

    // ---- GLITCH TYPE: five green-pointer knobs -----------------------------
    addKnob (GGParam::formA,      "GLITCH FORM SELECTION A",     70, 150, knobGreen, 40, 40, 39, 31, 31);
    addKnob (GGParam::formB,      "GLITCH FORM SELECTION B",    108, 146, knobGreen, 40, 40, 39, 31, 31);
    addKnob (GGParam::formOffset, "GLITCH FORM A & B OFFSET",   145, 192, knobGreen, 40, 40, 39, 31, 31);
    addKnob (GGParam::speedA,     "GLITCH FORM A CYCLING SPEED", 70, 188, knobGreen, 40, 40, 39, 31, 31);
    addKnob (GGParam::speedB,     "GLITCH FORM B CYCLING SPEED",108, 190, knobGreen, 40, 40, 39, 31, 31);

    // ---- GLITCH LEVELS: the 2x3 grid ---------------------------------------
    addKnob (GGParam::lLarge, "L LARGE GLITCH LEVEL", 308,  98, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::rLarge, "R LARGE GLITCH LEVEL", 343,  98, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::lMid,   "L MID GLITCH LEVEL",   308, 128, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::rMid,   "R MID GLITCH LEVEL",   343, 128, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::lMicro, "L MICRO GLITCH LEVEL", 308, 158, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::rMicro, "R MICRO GLITCH LEVEL", 343, 158, knobGrey, 34, 32, 37, 30, 28);

    // ---- GLITCH TRICKS: four knobs around the centre button ----------------
    addKnob (GGParam::lDice,  "L DICE POINT",  45, 292, knobGreen, 40, 40, 39, 33, 33);
    addKnob (GGParam::rDice,  "R DICE POINT",  85, 292, knobGreen, 40, 40, 39, 33, 33);
    addKnob (GGParam::lSlice, "L SLICE POINT", 45, 345, knobGreen, 40, 40, 39, 33, 33);
    addKnob (GGParam::rSlice, "R SLICE POINT", 85, 345, knobGreen, 40, 40, 39, 33, 33);
    addButton (GGParam::clicks, "RANDOM STEREO CLICKS ON/OFF", 64, 318);

    // ---- VOLUME: the chrome fader with the mute LED below ------------------
    volumeFader = std::make_unique<FilmFader> (st, GGParam::volume, "OVERALL VOLUME",
                                               faderArt, 96);
    volumeFader->setBounds (392, 28, 16, 92);
    volumeFader->onHover = [this] (const juce::String& s) { setStatus (s); };
    addAndMakeVisible (*volumeFader);
    addButton (GGParam::mute, "MUTE VOLUME", 400, 131);

    // ---- bottom bar --------------------------------------------------------
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0) proc.setCurrentProgram (idx);
    };
    addAndMakeVisible (presetBox);

    for (int i = 0; i < kNumDivisions; ++i)
        divisionBox.addItem (kDivisions[i].name, i + 1);
    addAndMakeVisible (divisionBox);
    divAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        st, GGParam::division, divisionBox);

    syncButton.setColour (juce::ToggleButton::textColourId, GGCol::text);
    syncButton.setColour (juce::ToggleButton::tickColourId, GGCol::accent2);
    freezeButton.setColour (juce::ToggleButton::textColourId, GGCol::text);
    freezeButton.setColour (juce::ToggleButton::tickColourId, GGCol::accent2);
    presetBox.setColour (juce::ComboBox::backgroundColourId, GGCol::ink);
    presetBox.setColour (juce::ComboBox::textColourId, GGCol::text);
    divisionBox.setColour (juce::ComboBox::backgroundColourId, GGCol::ink);
    divisionBox.setColour (juce::ComboBox::textColourId, GGCol::text);
    addAndMakeVisible (syncButton);
    syncAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        st, GGParam::tempoSync, syncButton);
    addAndMakeVisible (freezeButton);
    freezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        st, GGParam::freeze, freezeButton);

    addAndMakeVisible (scope);

    artButton.setButtonText ("ART");
    artButton.onClick = [this] { setArtOnly (! artOnly); };
    addAndMakeVisible (artButton);
}

FilmKnob* GlitchGirlAudioProcessorEditor::Content::addKnob (
    const juce::String& id, const juce::String& name, int cx, int cy,
    const juce::Image& strip, int fw, int fh, int frames, int drawW, int drawH)
{
    auto k = std::make_unique<FilmKnob> (proc.apvts, id, name, strip, fw, fh, frames);
    auto* raw = k.get();
    raw->setBounds (cx - drawW / 2, cy - drawH / 2, drawW, drawH);
    raw->onHover = [this] (const juce::String& s) { setStatus (s); };
    addAndMakeVisible (*raw);
    knobs.push_back (std::move (k));
    return raw;
}

FilmButton* GlitchGirlAudioProcessorEditor::Content::addButton (
    const juce::String& id, const juce::String& name, int cx, int cy)
{
    auto b = std::make_unique<FilmButton> (proc.apvts, id, name, ledRed);
    auto* raw = b.get();
    raw->setBounds (cx - 15, cy - 10, 30, 21);
    raw->onHover = [this] (const juce::String& s) { setStatus (s); };
    addAndMakeVisible (*raw);
    buttons.push_back (std::move (b));
    return raw;
}

void GlitchGirlAudioProcessorEditor::Content::setStatus (const juce::String& s)
{
    status = s;
    repaint();
}

void GlitchGirlAudioProcessorEditor::Content::setArtOnly (bool shouldHide)
{
    artOnly = shouldHide;
    for (auto& k : knobs)   k->setVisible (! artOnly);
    for (auto& b : buttons) b->setVisible (! artOnly);
    if (volumeFader) volumeFader->setVisible (! artOnly);
    presetBox.setVisible (! artOnly);
    divisionBox.setVisible (! artOnly);
    syncButton.setVisible (! artOnly);
    freezeButton.setVisible (! artOnly);
    scope.setVisible (! artOnly);
    artButton.setButtonText (artOnly ? "UI" : "ART");
    repaint();
}

//==============================================================================
void GlitchGirlAudioProcessorEditor::Content::advance (double seconds)
{
    clock += seconds;

    const float newLevel = proc.uiLevel.load();
    level += (newLevel - level) * 0.35f;

    const uint32_t hits = proc.uiGlitchHits.load();
    if (hits != lastHits) { lastHits = hits; flashFrames = 3; hitGlow = 1.0f; }
    else if (flashFrames > 0) --flashFrames;

    hitGlow *= 0.86f;

    // the host (or a preset change from anywhere) can move the program under us
    const int want = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != want)
        presetBox.setSelectedId (want, juce::dontSendNotification);

    repaint();
}

void GlitchGirlAudioProcessorEditor::Content::drawTubes (juce::Graphics& g, float sx, float sy)
{
    for (const auto& t : tubes())
    {
        auto path = tubePath (t, sx, sy);
        juce::PathFlatteningIterator it (path);
        float len = 0.0f;
        while (it.next()) len += juce::Point<float> (it.x2 - it.x1, it.y2 - it.y1).getDistanceFromOrigin();
        if (len <= 1.0f) continue;

        // a pulse travels along the tube; extra pulses while glitching
        const int pulses = 1 + (hitGlow > 0.3f ? 1 : 0);
        for (int k = 0; k < pulses; ++k)
        {
            const float phase = std::fmod ((float) (clock * t.speed) + t.phase + 0.5f * (float) k, 1.0f);
            juce::Point<float> pos;
            juce::Path sub;
            // walk the path to the pulse position
            juce::PathFlatteningIterator it2 (path);
            float travelled = 0.0f, target = phase * len;
            bool found = false;
            while (it2.next())
            {
                const juce::Point<float> a (it2.x1, it2.y1), b (it2.x2, it2.y2);
                const float seg = a.getDistanceFrom (b);
                if (! found && travelled + seg >= target && seg > 0.0f)
                {
                    const float f = (target - travelled) / seg;
                    pos = a + (b - a) * f;
                    found = true;
                }
                travelled += seg;
            }
            if (! found) continue;

            const float r = (6.5f + 3.5f * hitGlow) * juce::jmin (sx, sy);
            juce::ColourGradient grad (
                GGCol::accent2.withAlpha (0.90f), pos.x, pos.y,
                GGCol::accent2.withAlpha (0.0f), pos.x + r, pos.y, true);
            g.setGradientFill (grad);
            g.fillEllipse (pos.x - r, pos.y - r, r * 2.0f, r * 2.0f);

            const float core = r * 0.34f;
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillEllipse (pos.x - core, pos.y - core, core * 2.0f, core * 2.0f);
        }
    }
}

void GlitchGirlAudioProcessorEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (GGCol::ink);
    if (! baseArt.isValid()) return;

    const auto full = getLocalBounds();
    const float sx = (float) full.getWidth()  / 432.0f;
    const float sy = (float) full.getHeight() / 532.0f;

    // ---- base artwork ------------------------------------------------------
    g.drawImage (baseArt, full.toFloat(), juce::RectanglePlacement::fillDestination);

    // ---- bodysuit overlay, breathing ---------------------------------------
    // Drawn as a separate layer so she can breathe; hiding it is the easter egg.
    if (! easterEgg && suitArt.isValid())
    {
        const float breathe = 1.0f + 0.013f * (float) std::sin (clock * 1.05);
        const float w = 147.0f * sx;
        const float h = 245.0f * sy * breathe;
        const float x = 155.0f * sx;
        const float y = (151.0f + 245.0f) * sy - h;   // anchored at the waist
        g.drawImage (suitArt, juce::Rectangle<float> (x, y, w, h),
                     juce::RectanglePlacement::stretchToFit);
    }

    // ---- glitch tear on hits ----------------------------------------------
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
            g.drawImage (baseArt,
                         juce::Rectangle<float> ((float) dx, 0.0f,
                                                 (float) full.getWidth(),
                                                 (float) full.getHeight()),
                         juce::RectanglePlacement::stretchToFit);
        }
        g.setColour (juce::Colour (0xffff2b2b).withAlpha (0.10f));
        g.fillRect (full.withTrimmedRight (3));
        g.setColour (juce::Colour (0xff2bffff).withAlpha (0.08f));
        g.fillRect (full.withTrimmedLeft (3));
    }

    // ---- energy pulses through the tubes -----------------------------------
    drawTubes (g, sx, sy);

    // ---- backing plate for the bottom bar ---------------------------------
    if (! artOnly)
    {
        auto bar = juce::Rectangle<float> (12.0f * sx, 424.0f * sy,
                                           408.0f * sx, 78.0f * sy);
        g.setColour (GGCol::ink.withAlpha (0.80f));
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (GGCol::accent.withAlpha (0.30f));
        g.drawRoundedRectangle (bar, 3.0f, 1.0f);
    }

    // ---- audio-reactive mouth ---------------------------------------------
    if (mouthArt.isValid())
    {
        const float open = juce::jlimit (0.0f, 1.0f, level);
        g.drawImage (mouthArt,
                     juce::Rectangle<float> (169.0f * sx, 106.0f * sy,
                                             62.0f * sx,
                                             37.0f * sy * (1.0f + open * 0.7f)),
                     juce::RectanglePlacement::stretchToFit);
    }
}

void GlitchGirlAudioProcessorEditor::Content::paintOverChildren (juce::Graphics& g)
{
    if (artOnly) return;

    auto strip = juce::Rectangle<int> (16, 430, getWidth() - 32, 15);
    g.setColour (GGCol::ink.withAlpha (0.74f));
    g.fillRoundedRectangle (strip.toFloat(), 2.0f);
    g.setFont (juce::Font (juce::FontOptions (9.5f).withStyle ("Bold")));
    g.setColour (status.isEmpty() ? GGCol::dim : GGCol::accent2);
    g.drawText (status.isEmpty() ? juce::String ("HOVER A CONTROL") : status,
                strip.reduced (6, 0), juce::Justification::centredLeft);
}

void GlitchGirlAudioProcessorEditor::Content::mouseDown (const juce::MouseEvent& e)
{
    const float sx = (float) getWidth() / 432.0f, sy = (float) getHeight() / 532.0f;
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
        }
    }
}

void GlitchGirlAudioProcessorEditor::Content::mouseDoubleClick (const juce::MouseEvent& e)
{
    for (auto& k : knobs)
        if (k->getBounds().contains (e.getPosition())) return;
    setArtOnly (! artOnly);
}

void GlitchGirlAudioProcessorEditor::Content::resized()
{
    auto row = juce::Rectangle<int> (16, 449, getWidth() - 32, 18);
    presetBox  .setBounds (row.removeFromLeft (140));
    row.removeFromLeft (4);
    syncButton .setBounds (row.removeFromLeft (58).reduced (0, 1));
    row.removeFromLeft (2);
    divisionBox.setBounds (row.removeFromLeft (58));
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
    lastTickMs = juce::Time::getMillisecondCounter();
    startTimerHz (30);
}

GlitchGirlAudioProcessorEditor::~GlitchGirlAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void GlitchGirlAudioProcessorEditor::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();
    const double dt = juce::jlimit (0.001, 0.2, (now - lastTickMs) / 1000.0);
    lastTickMs = now;
    content.advance (dt);
}

void GlitchGirlAudioProcessorEditor::demoSetArtOnly  (bool v) { content.setArtOnly (v); }
void GlitchGirlAudioProcessorEditor::demoSetEasterEgg (bool v) { content.setEasterEgg (v); }
void GlitchGirlAudioProcessorEditor::demoAdvance (double s)    { content.advance (s); }

void GlitchGirlAudioProcessorEditor::paint (juce::Graphics& g) { g.fillAll (GGCol::ink); }

void GlitchGirlAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) designW;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, designW, designH);
}
