#include "PluginEditor.h"
#include "BinaryData.h"

//==============================================================================
namespace GGBreath
{
    float rateHz    = 0.22f;
    float lift      = 1.7f;
    float widen     = 0.008f;
    float bellyBias = 0.0f;
    float upperGain = 0.9f;
    float motionGain = 1.0f;
    float motionRate = 1.0f;
}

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

    // Breath cycle: quick inhale, slower exhale, short rest. A sine wave reads
    // as a mushy loop; lungs do not move like that.
    float breathCurve (double phase)
    {
        phase -= std::floor (phase);
        const float pi = juce::MathConstants<float>::pi;
        if (phase < 0.34)                      // inhale, fast then easing off
            return std::sin ((float) (phase / 0.34) * pi * 0.5f);
        if (phase < 0.88)                      // exhale, longer
            return 0.5f * (1.0f + std::cos ((float) ((phase - 0.34) / 0.54) * pi));
        return 0.0f;                           // rest
    }

    inline float gaussAt (float y, float centre, float width)
    {
        const float d = (y - centre) / width;
        return std::exp (-d * d);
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
                        const juce::Image& strip, int frameCount, int onFrame)
    : juce::Button (displayName), name (displayName), film (strip),
      frames (juce::jmax (1, frameCount)), onIdx (onFrame)
{
    setClickingTogglesState (true);
    if (film.isValid()) { fw = film.getWidth(); fh = film.getHeight() / frames; }
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, paramID, *this);
}

void FilmButton::paintButton (juce::Graphics& g, bool, bool)
{
    if (! film.isValid()) return;
    const int idx = getToggleState() ? onIdx : 0;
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
FilmStep::FilmStep (const juce::Image& strip, const juce::String& tip)
    : juce::Button (tip), film (strip)
{
    if (film.isValid()) { fw = film.getWidth(); fh = film.getHeight() / 2; }
}

void FilmStep::paintButton (juce::Graphics& g, bool over, bool down)
{
    if (! film.isValid()) return;
    const int idx = (down || over) ? 1 : 0;
    g.drawImage (film, 0, 0, getWidth(), getHeight(), 0, idx * fh, fw, fh, false);
}

//==============================================================================
void FilmLcd::paint (juce::Graphics& g)
{
    if (lcd.isValid())
        g.drawImage (lcd, getLocalBounds().toFloat(),
                     juce::RectanglePlacement::stretchToFit, false);
    else
    {
        g.setColour (juce::Colours::black);
        g.fillRect (getLocalBounds());
    }

    g.setColour (juce::Colour (0xff6bff7a));
    g.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold")));
    g.drawFittedText (label, getLocalBounds().reduced (5, 0),
                      juce::Justification::centredLeft, 1);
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
NeoStrip::NeoStrip (GlitchGirlAudioProcessor& p) : proc (p)
{
    knobGrey = loadPng (BinaryData::knob_grey_png, BinaryData::knob_grey_pngSize);
    ledRed   = loadPng (BinaryData::led_red_png,   BinaryData::led_red_pngSize);
    frameArt = loadPng (BinaryData::base_png,      BinaryData::base_pngSize);

    // row 1: buffer, trigger and output
    const float r1 = 46.0f, step1 = 68.0f, x1 = 46.0f;
    addKnob   (GGParam::bufferMode,  "BUFFER PLAYBACK MODE", "BUFFER MODE",   x1 + step1 * 0, r1);
    addKnob   (GGParam::trigSource,  "TRIGGER SOURCE",       "TRIGGER",       x1 + step1 * 1, r1);
    addKnob   (GGParam::trigThresh,  "TRIGGER THRESHOLD",    "HIT LEVEL",     x1 + step1 * 2, r1);
    addKnob   (GGParam::sliceSoft,   "SLICE EDGE SOFTNESS",  "EDGE SOFT",     x1 + step1 * 3, r1);
    addKnob   (GGParam::stereoOff,   "STEREO BUFFER OFFSET", "STEREO OFFSET", x1 + step1 * 4, r1);
    addSwitch (GGParam::limiter,     "OUTPUT LIMITER",       "LIMITER",       x1 + step1 * 5, r1);

    // row 2: retrig
    const float r2 = 106.0f, step2 = 58.67f, x2 = 40.0f;
    addSwitch (GGParam::retrig,       "RETRIG HOLD",         "RETRIG",        x2 + step2 * 0, r2);
    addKnob   (GGParam::retrigLen,    "RETRIG LOOP LENGTH",  "LENGTH",        x2 + step2 * 1, r2);
    addKnob   (GGParam::retrigBack,   "RETRIG LOOK-BACK",    "LOOK BACK",     x2 + step2 * 2, r2);
    addKnob   (GGParam::retrigChance, "RETRIG CHANCE",       "CHANCE",        x2 + step2 * 3, r2);
    addKnob   (GGParam::retrigRoll,   "RETRIG ROLL RATE",    "ROLL RATE",     x2 + step2 * 4, r2);
    addKnob   (GGParam::retrigCurve,  "RETRIG CHANCE CURVE", "CURVE",         x2 + step2 * 5, r2);
    addSwitch (GGParam::retrigSnap,   "RETRIG GRID SNAP",    "GRID SNAP",     x2 + step2 * 6, r2);
}

FilmKnob* NeoStrip::addKnob (const char* id, const juce::String& name, const juce::String& label, float cx, float cy)
{
    auto k = std::make_unique<FilmKnob> (proc.apvts, id, name, knobGrey, 34, 32, 37);
    auto* raw = k.get();
    raw->setBounds ((int) (cx - 15.0f), (int) (cy - 14.0f), 30, 28);
    raw->onHover = [this] (const juce::String& s) { status = s; repaint(); };
    addAndMakeVisible (*raw);
    knobs.push_back (std::move (k));
    labels.push_back ({ label, cx, cy });
    return raw;
}

FilmButton* NeoStrip::addSwitch (const char* id, const juce::String& name, const juce::String& label, float cx, float cy)
{
    auto b = std::make_unique<FilmButton> (proc.apvts, id, name, ledRed);
    auto* raw = b.get();
    raw->setBounds ((int) (cx - 15.0f), (int) (cy - 10.0f), 30, 21);
    raw->onHover = [this] (const juce::String& s) { status = s; repaint(); };
    addAndMakeVisible (*raw);
    switches.push_back (std::move (b));
    labels.push_back ({ label, cx, cy });
    return raw;
}

void NeoStrip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (12.0f, 0.0f).withTrimmedTop (2.0f).withTrimmedBottom (6.0f);

    // dark inside, then the same bevelled frame as the main panel, cut from its artwork
    g.fillAll (GGCol::ink);
    if (frameArt.isValid())
    {
        const int B = 12, W = getWidth(), H = getHeight(), aw = frameArt.getWidth(), ah = frameArt.getHeight();
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        {   // top: the panel's top rows carry the title art, so mirror the clean bottom edge
            juce::Graphics::ScopedSaveState ss (g);
            g.addTransform (juce::AffineTransform::verticalFlip ((float) B));
            g.drawImage (frameArt, 0, 0, W, B, 0, ah - B, aw, B, false);
        }
        g.drawImage (frameArt, 0, H - B, W, B,     0, ah - B, aw, B,      false);   // bottom (incl. corners)
        g.drawImage (frameArt, 0, B, B, H - 2 * B, 0, 300, B, 20,         false);   // left
        g.drawImage (frameArt, W - B, B, B, H - 2 * B, aw - B, 300, B, 20, false);  // right
    }
    r = r.reduced (4.0f, 0.0f);

    // header
    g.setFont (juce::Font (juce::FontOptions (9.5f).withStyle ("Bold")));
    g.setColour (GGCol::accent);
    g.drawText ("NEO X", juce::Rectangle<float> (r.getX() + 8.0f, r.getY() + 10.0f, 44.0f, 14.0f),
                juce::Justification::centredLeft);
    g.setColour (status.isEmpty() ? GGCol::dim : GGCol::accent2);
    g.drawText (status.isEmpty() ? juce::String ("EXTENDED CONTROLS  -  HOVER A CONTROL") : status,
                juce::Rectangle<float> (r.getX() + 50.0f, r.getY() + 10.0f, r.getWidth() - 58.0f, 14.0f),
                juce::Justification::centredLeft);

    // thin rule + section tag between the two rows
    g.setColour (GGCol::accent.withAlpha (0.25f));
    g.drawHorizontalLine (76, r.getX() + 8.0f, r.getRight() - 8.0f);

    // labels sit under each control
    g.setFont (juce::Font (juce::FontOptions (7.5f).withStyle ("Bold")));
    g.setColour (GGCol::text.withAlpha (0.85f));
    for (const auto& l : labels)
        g.drawText (l.text, juce::Rectangle<float> (l.cx - 31.0f, l.cy + 15.0f, 62.0f, 11.0f),
                    juce::Justification::centred);
}

//==============================================================================
GlitchGirlAudioProcessorEditor::Content::Content (GlitchGirlAudioProcessor& p)
    : proc (p), scope (p)
{
    baseArt  = loadPng (BinaryData::base_png,        BinaryData::base_pngSize);
    suitArt  = loadPng (BinaryData::suit_png,        BinaryData::suit_pngSize);
    knobBig  = loadPng (BinaryData::knob_big_png,    BinaryData::knob_big_pngSize);
    knobGreen= loadPng (BinaryData::knob_green_png,  BinaryData::knob_green_pngSize);
    knobGrey = loadPng (BinaryData::knob_grey_png,   BinaryData::knob_grey_pngSize);
    ledRed   = loadPng (BinaryData::led_red_png,     BinaryData::led_red_pngSize);
    ledGreen = loadPng (BinaryData::led_green_png,   BinaryData::led_green_pngSize);
    faderArt = loadPng (BinaryData::fader_png,       BinaryData::fader_pngSize);
    lcdArt   = loadPng (BinaryData::lcd_png,         BinaryData::lcd_pngSize);
    arrowL   = loadPng (BinaryData::arrow_l_png,     BinaryData::arrow_l_pngSize);
    arrowR   = loadPng (BinaryData::arrow_r_png,     BinaryData::arrow_r_pngSize);
    btnGreen = loadPng (BinaryData::btn_green_png,   BinaryData::btn_green_pngSize);
    rockerArt= loadPng (BinaryData::rocker_png,      BinaryData::rocker_pngSize);
    bodyAnim     = loadPng (BinaryData::body_anim_png,      BinaryData::body_anim_pngSize);
    bodyAnimBare = loadPng (BinaryData::body_anim_bare_png, BinaryData::body_anim_bare_pngSize);

    // the default skin: the bare panel with the bodysuit laid on. The easter
    // egg simply shows the panel without it.
    clothedArt = baseArt.createCopy();
    {
        juce::Graphics cg (clothedArt);
        cg.drawImageAt (suitArt, 155, 151);
    }

    auto& st = proc.apvts;

    // ---- BYPASS: the big 0..100 knob with the red LED beneath --------------
    addKnob (GGParam::wetDry, "WET/DRY MIX", 40, 48, knobBig, 46, 50, 36, 46, 50);
    addButton (GGParam::bypass, "INSTANT BYPASS", 41, 92);

    // ---- GLITCH TYPE: five green-pointer knobs -----------------------------
    addKnob (GGParam::formA,      "GLITCH FORM SELECTION A",     62, 148, knobGreen, 40, 40, 39, 32, 32);
    addKnob (GGParam::formB,      "GLITCH FORM SELECTION B",     96, 156, knobGrey,  34, 32, 37, 30, 28);
    addKnob (GGParam::speedA,     "GLITCH FORM A CYCLING SPEED", 48, 180, knobGreen, 40, 40, 39, 32, 32);
    addKnob (GGParam::speedB,     "GLITCH FORM B CYCLING SPEED", 80, 180, knobGrey,  34, 32, 37, 30, 28);
    addKnob (GGParam::formOffset, "GLITCH FORM A & B OFFSET",    70, 207, knobGrey,  34, 32, 37, 30, 28);

    // ---- GLITCH LEVELS: the 2x3 grid ---------------------------------------
    addKnob (GGParam::lLarge, "L LARGE GLITCH LEVEL", 314, 95, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::rLarge, "R LARGE GLITCH LEVEL", 343, 95, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::lMid,   "L MID GLITCH LEVEL",   314, 124, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::rMid,   "R MID GLITCH LEVEL",   343, 124, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::lMicro, "L MICRO GLITCH LEVEL", 314, 152, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::rMicro, "R MICRO GLITCH LEVEL", 344, 153, knobGrey, 34, 32, 37, 30, 28);

    // ---- GLITCH TRICKS: four knobs around the centre button ----------------
    addKnob (GGParam::lDice,  "L DICE POINT",  36, 297, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::rDice,  "R DICE POINT",  64, 297, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::lSlice, "L SLICE POINT", 36, 339, knobGrey, 34, 32, 37, 30, 28);
    addKnob (GGParam::rSlice, "R SLICE POINT", 65, 340, knobGrey, 34, 32, 37, 30, 28);
    addButton (GGParam::clicks, "RANDOM STEREO CLICKS ON/OFF", 50, 318);

    // ---- VOLUME: the chrome fader with the mute LED below ------------------
    volumeFader = std::make_unique<FilmFader> (st, GGParam::volume, "OVERALL VOLUME",
                                               faderArt, 96);
    volumeFader->setBounds (392, 28, 16, 92);
    volumeFader->onHover = [this] (const juce::String& s) { setStatus (s); };
    addAndMakeVisible (*volumeFader);
    addButton (GGParam::mute, "MUTE VOLUME", 400, 131);

    // ---- bottom bar, built from the original hardware ---------------------
    lcdDisplay = std::make_unique<FilmLcd> (lcdArt);
    {
        const int p = proc.getCurrentProgram();
        lcdDisplay->setText (juce::String (p + 1).paddedLeft ('0', 2) + "  "
                             + proc.getProgramName (p));
    }
    addAndMakeVisible (*lcdDisplay);

    auto stepPreset = [this] (int delta)
    {
        const int n = proc.getNumPrograms();
        if (n <= 0) return;
        int idx = (proc.getCurrentProgram() + delta) % n;
        if (idx < 0) idx += n;
        proc.setCurrentProgram (idx);
    };

    prevPreset = std::make_unique<FilmStep> (arrowL, "PREVIOUS PRESET");
    prevPreset->onClick = [stepPreset] { stepPreset (-1); };
    addAndMakeVisible (*prevPreset);

    nextPreset = std::make_unique<FilmStep> (arrowR, "NEXT PRESET");
    nextPreset->onClick = [stepPreset] { stepPreset (1); };
    addAndMakeVisible (*nextPreset);

    syncSwitch = std::make_unique<FilmButton> (st, GGParam::tempoSync, "TEMPO SYNC",
                                               btnGreen, 2, 1);
    syncSwitch->onHover = [this] (const juce::String& s) { setStatus (s); };
    addAndMakeVisible (*syncSwitch);

    // the rocker has three frames; frame 2 reads as "thrown"
    freezeSwitch = std::make_unique<FilmButton> (st, GGParam::freeze, "FREEZE HOLD",
                                                 rockerArt, 3, 2);
    freezeSwitch->onHover = [this] (const juce::String& s) { setStatus (s); };
    addAndMakeVisible (*freezeSwitch);

    divisionKnob = std::make_unique<FilmKnob> (st, GGParam::division, "SYNC DIVISION",
                                               knobGrey, 34, 32, 37);
    divisionKnob->onHover = [this] (const juce::String& s) { setStatus (s); };
    addAndMakeVisible (*divisionKnob);

    addAndMakeVisible (scope);

    artButton.setButtonText ("ART");
    artButton.onClick = [this] { setArtOnly (! artOnly); };
    addAndMakeVisible (artButton);

    // the drawer tab for the NEO X strip, at the right end of the status line
    neoTab.setButtonText ("NEO X +");
    neoTab.setColour (juce::TextButton::buttonColourId,  GGCol::accent);
    neoTab.setColour (juce::TextButton::textColourOffId, GGCol::text);
    neoTab.setColour (juce::TextButton::textColourOnId,  GGCol::text);
    neoTab.setTooltip ("SHOW / HIDE THE NEO X CONTROLS");
    neoTab.onClick = [this] { if (onNeoTab) onNeoTab(); };
    addAndMakeVisible (neoTab);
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
    if (lcdDisplay)   lcdDisplay->setVisible (! artOnly);
    if (prevPreset)   prevPreset->setVisible (! artOnly);
    if (nextPreset)   nextPreset->setVisible (! artOnly);
    if (syncSwitch)   syncSwitch->setVisible (! artOnly);
    if (freezeSwitch) freezeSwitch->setVisible (! artOnly);
    if (divisionKnob) divisionKnob->setVisible (! artOnly);
    scope.setVisible (! artOnly);
    neoTab.setVisible (! artOnly);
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

    sweepPhase += seconds * 0.17;
    if (sweepPhase > 1.0) sweepPhase -= 1.0;

    // the host (or a preset change from anywhere) can move the program under us
    if (lcdDisplay)
    {
        const int p = proc.getCurrentProgram();
        lcdDisplay->setText (juce::String (p + 1).paddedLeft ('0', 2) + "  "
                             + proc.getProgramName (p));
    }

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
    // Default is the clothed panel; the easter egg is the bare one.
    const juce::Image& skin = easterEgg ? baseArt : clothedArt;
    g.drawImage (skin, full.toFloat(), juce::RectanglePlacement::fillDestination);

    // ---- breathing ---------------------------------------------------------
    // Her animation, cut from the animator's frames (Tools/make_body_anim.py)
    // and laid over the untouched panel. Only the area that moves is in the
    // strip, so everything else stays exactly as drawn.
    auto playStrip = [&] (const juce::Image& strip, int cx, int cy, int cw, int ch,
                          int cols, int frames, double frameSeconds)
    {
        if (! strip.isValid()) return;
        const double perFrame = frameSeconds / juce::jmax (0.05f, GGBreath::motionRate);
        const int idx = (int) std::fmod (clock / perFrame, (double) frames);
        const auto cell = strip.getClippedImage ({ (idx % cols) * cw, (idx / cols) * ch, cw, ch });
        g.drawImage (cell, juce::Rectangle<float> ((float) cx * sx, (float) cy * sy,
                                                   (float) cw * sx, (float) ch * sy),
                     juce::RectanglePlacement::stretchToFit);
    };

    if (easterEgg)
        playStrip (bodyAnimBare, GGBodyAnimBare::x, GGBodyAnimBare::y, GGBodyAnimBare::w,
                   GGBodyAnimBare::h, GGBodyAnimBare::cols, GGBodyAnimBare::frames,
                   GGBodyAnimBare::frameSeconds);
    else
        playStrip (bodyAnim, GGBodyAnim::x, GGBodyAnim::y, GGBodyAnim::w,
                   GGBodyAnim::h, GGBodyAnim::cols, GGBodyAnim::frames,
                   GGBodyAnim::frameSeconds);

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
            g.drawImage (skin,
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

    // ---- machinery lamps, lit by glitch activity ---------------------------
    if (ledGreen.isValid())
    {
        const int lw = ledGreen.getWidth(), lh = ledGreen.getHeight() / 2;
        const int frame = (hitGlow > 0.25f) ? 1 : 0;
        const float d = 8.0f * juce::jmin (sx, sy);
        for (const auto& t : tubes())
        {
            if (t.pts.empty()) continue;
            for (auto p : { t.pts.front(), t.pts.back() })
            {
                const float cxp = p.x * sx, cyp = p.y * sy;
                g.setOpacity (frame ? 1.0f : 0.55f);
                g.drawImage (ledGreen,
                             (int) (cxp - d * 0.5f), (int) (cyp - d * 0.5f),
                             (int) d, (int) d,
                             0, frame * lh, lw, lh, false);
            }
        }
        g.setOpacity (1.0f);
    }

    // ---- CRT sweep ---------------------------------------------------------
    {
        const float band = 26.0f * sy;
        const float y = (float) ((sweepPhase * (full.getHeight() + band)) - band);
        juce::ColourGradient sweep (
            juce::Colours::white.withAlpha (0.0f),  0.0f, y,
            juce::Colours::white.withAlpha (0.0f),  0.0f, y + band, false);
        sweep.addColour (0.5, juce::Colours::white.withAlpha (0.085f));
        g.setGradientFill (sweep);
        g.fillRect (juce::Rectangle<float> (0.0f, y, (float) full.getWidth(), band));
    }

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
}

void GlitchGirlAudioProcessorEditor::Content::paintOverChildren (juce::Graphics& g)
{
    // "eXtended" tag tucked under the [NEO] title box
    {
        const juce::Rectangle<float> t (262.0f, 32.0f, 114.0f, 18.0f);
        g.setFont (juce::Font (juce::FontOptions (16.0f).withStyle ("Bold")));
        g.setColour (GGCol::ink);
        g.drawText ("eXtended", t.translated (1.0f, 1.0f), juce::Justification::centred);
        g.setColour (GGCol::accent);
        g.drawText ("eXtended", t, juce::Justification::centred);
    }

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
    // 2005-style transport strip: arrows step the LCD, green square is sync,
    // rocker is freeze, small knob picks the note division.
    if (prevPreset)   prevPreset->setBounds   (20, 446, 22, 22);
    if (lcdDisplay)   lcdDisplay->setBounds   (46, 444, 238, 26);
    if (nextPreset)   nextPreset->setBounds   (288, 446, 22, 22);
    if (syncSwitch)   syncSwitch->setBounds   (320, 447, 20, 20);
    if (divisionKnob) divisionKnob->setBounds (350, 443, 30, 28);
    if (freezeSwitch) freezeSwitch->setBounds (392, 447, 18, 20);

    scope.setBounds (16, 476, getWidth() - 32, 22);
    artButton.setBounds (getWidth() - 44, 7, 32, 15);
    neoTab.setBounds (getWidth() - 54, 508, 46, 15);
}

//==============================================================================
GlitchGirlAudioProcessorEditor::GlitchGirlAudioProcessorEditor (GlitchGirlAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), content (p), strip (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    addChildComponent (strip);
    content.setSize (designW, designH);
    content.onNeoTab = [this] { setStripOpen (! stripOpen); };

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

void GlitchGirlAudioProcessorEditor::setStripOpen (bool open)
{
    stripOpen = open;
    content.setNeoOpen (open);
    strip.setVisible (open);

    const int totalH = designH + (open ? GGNeoStripH : 0);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio ((double) designW / (double) totalH);
        c->setSizeLimits (designW, totalH, designW * 2, totalH * 2);
    }

    const float scale = (float) getWidth() / (float) designW;
    setSize (getWidth(), juce::roundToInt (scale * (float) totalH));
}

void GlitchGirlAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) designW;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, designW, designH);

    strip.setTransform (juce::AffineTransform::scale (scale));
    strip.setBounds (0, designH, designW, GGNeoStripH);   // the transform scales the position too
}
