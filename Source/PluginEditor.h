#pragma once
#include <iostream>

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <functional>

//==============================================================================
// Breathing tuning. Exposed so variants can be rendered without a rebuild.
//==============================================================================
namespace GGBreath
{
    extern float rateHz;      // breath cycles per second
    extern float lift;        // peak vertical displacement, panel pixels
    extern float widen;       // peak horizontal expansion, fraction
    extern float bellyBias;   // 0 = chest led, 1 = belly led
    extern float upperGain;   // extra motion in the upper chest, 0 = as captured
    extern float motionGain;  // overall scale on the transferred field
    extern float motionRate;  // loop speed multiplier
}

#include "GGBodyAnim.h"       // where the breathing cycle sits in the panel, and its timing
#include "GGBodyAnimBare.h"   // the same for the easter egg skin

//==============================================================================
// Shared palette.
//==============================================================================
namespace GGCol
{
    static const juce::Colour ink     { 0xff0b0c0d };
    static const juce::Colour accent  { 0xfff2621a };
    static const juce::Colour accent2 { 0xff43e04a };
    static const juce::Colour text    { 0xfff2f0ec };
    static const juce::Colour dim     { 0xff9aa0a6 };
}

//==============================================================================
// A rotary drawn from one of the original 2005 filmstrips: a single column of
// frames, picked by parameter value.
//==============================================================================
class FilmKnob : public juce::Slider
{
public:
    FilmKnob (juce::AudioProcessorValueTreeState& state,
              const juce::String& paramID,
              const juce::String& displayName,
              const juce::Image& strip, int frameW, int frameH, int numFrames);

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit  (const juce::MouseEvent&) override;

    std::function<void (const juce::String&)> onHover;
    juce::String readout();

private:
    juce::String name;
    juce::Image  film;
    int fw = 0, fh = 0, frames = 1;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilmKnob)
};

//==============================================================================
// Two-frame toggle drawn from an original strip (the red LED buttons).
//==============================================================================
class FilmButton : public juce::Button
{
public:
    FilmButton (juce::AudioProcessorValueTreeState& state,
                const juce::String& paramID,
                const juce::String& displayName,
                const juce::Image& strip,
                int frameCount = 2, int onFrame = 1);

    void paintButton (juce::Graphics&, bool, bool) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit  (const juce::MouseEvent&) override;

    std::function<void (const juce::String&)> onHover;

private:
    juce::String name;
    juce::Image  film;
    int fw = 0, fh = 0, frames = 2, onIdx = 1;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilmButton)
};

//==============================================================================
// Vertical fader using the original chrome rail (track above, thumb below).
//==============================================================================
class FilmFader : public juce::Slider
{
public:
    FilmFader (juce::AudioProcessorValueTreeState& state,
               const juce::String& paramID,
               const juce::String& displayName,
               const juce::Image& asset, int trackH);

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit  (const juce::MouseEvent&) override;

    std::function<void (const juce::String&)> onHover;

private:
    juce::String name;
    juce::Image  track, thumb;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilmFader)
};

//==============================================================================
// Momentary button drawn from a 2-frame strip (the blue arrows).
//==============================================================================
class FilmStep : public juce::Button
{
public:
    FilmStep (const juce::Image& strip, const juce::String& tip);
    void paintButton (juce::Graphics&, bool, bool) override;
private:
    juce::Image film;
    int fw = 0, fh = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilmStep)
};

//==============================================================================
// The black LCD plate, stretched, with text drawn over it.
//==============================================================================
class FilmLcd : public juce::Component
{
public:
    FilmLcd (const juce::Image& plate) : lcd (plate) {}
    void paint (juce::Graphics&) override;
    void setText (const juce::String& t) { label = t; repaint(); }
private:
    juce::Image lcd;
    juce::String label;
};

//==============================================================================
// The NEO X strip: every control added in the eXtended version, kept off the
// original 2005 panel. It slides out under the panel from the NEO X tab.
//==============================================================================
constexpr int GGNeoStripH = 150;

class NeoStrip : public juce::Component
{
public:
    explicit NeoStrip (GlitchGirlAudioProcessor&);

    void paint (juce::Graphics&) override;

private:
    struct Label { juce::String text; float cx, cy; };

    FilmKnob*   addKnob   (const char* id, const juce::String& name, const juce::String& label, float cx, float cy);
    FilmButton* addSwitch (const char* id, const juce::String& name, const juce::String& label, float cx, float cy);

    GlitchGirlAudioProcessor& proc;
    juce::Image knobGrey, ledRed, frameArt;
    std::vector<std::unique_ptr<FilmKnob>>   knobs;
    std::vector<std::unique_ptr<FilmButton>> switches;
    std::vector<Label> labels;
    juce::String status;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeoStrip)
};

//==============================================================================
class GGScope : public juce::Component
{
public:
    explicit GGScope (GlitchGirlAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    GlitchGirlAudioProcessor& proc;
};

//==============================================================================
class GlitchGirlAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit GlitchGirlAudioProcessorEditor (GlitchGirlAudioProcessor&);
    ~GlitchGirlAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Hooks used by the offline film renderer.
    void demoSetArtOnly (bool);
    void demoSetEasterEgg (bool);
    void demoAdvance (double seconds);
    void demoSetStrip (bool open) { setStripOpen (open); }
    void demoDump() { std::cerr << "strip vis=" << strip.isVisible() << " b=" << strip.getBounds().toString() << " ed=" << getBounds().toString() << "\n"; }

private:
    class Content : public juce::Component
    {
    public:
        explicit Content (GlitchGirlAudioProcessor&);

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

        void advance (double seconds);

        std::function<void()> onNeoTab;
        void setNeoOpen (bool open) { neoTab.setButtonText (open ? "NEO X -" : "NEO X +"); }

        void setArtOnly (bool);
        void setEasterEgg (bool e) { easterEgg = e; repaint(); }
        bool isArtOnly() const { return artOnly; }

    private:
        FilmKnob* addKnob (const juce::String& id, const juce::String& name,
                           int cx, int cy, const juce::Image& strip,
                           int fw, int fh, int frames, int drawW, int drawH);
        FilmButton* addButton (const juce::String& id, const juce::String& name,
                               int cx, int cy);
        void setStatus (const juce::String&);
        void drawTubes (juce::Graphics&, float sx, float sy);

        GlitchGirlAudioProcessor& proc;

        juce::Image baseArt, suitArt, clothedArt, bodyAnim, bodyAnimBare;
        juce::Image knobBig, knobGreen, knobGrey, ledRed, ledGreen, faderArt;

        bool easterEgg = false;
        int  mouthClicks = 0;
        juce::uint32 lastMouthClickMs = 0;
        bool artOnly = false;

        double clock = 0.0;          // seconds, drives idle animation
        float  level = 0.0f;
        uint32_t lastHits = 0;
        int    flashFrames = 0;
        float  hitGlow = 0.0f;
        juce::Random flickerRng;

        juce::String status;

        std::vector<std::unique_ptr<FilmKnob>>   knobs;
        std::vector<std::unique_ptr<FilmButton>> buttons;
        std::unique_ptr<FilmFader> volumeFader;

        std::unique_ptr<FilmLcd>    lcdDisplay;
        std::unique_ptr<FilmStep>   prevPreset, nextPreset;
        std::unique_ptr<FilmButton> syncSwitch, freezeSwitch;
        std::unique_ptr<FilmKnob>   divisionKnob;
        juce::TextButton artButton, neoTab;

        juce::Image lcdArt, arrowL, arrowR, btnGreen, rockerArt;

        double sweepPhase = 0.0;     // CRT sweep position

        GGScope scope;

        friend class GlitchGirlAudioProcessorEditor;
    };

    void timerCallback() override;
    void setStripOpen (bool open);

    GlitchGirlAudioProcessor& processor;
    juce::LookAndFeel_V4 lnf;
    Content content;
    NeoStrip strip;
    bool stripOpen = false;
    juce::uint32 lastTickMs = 0;

    static constexpr int designW = 432;
    static constexpr int designH = 532;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlitchGirlAudioProcessorEditor)
};
