#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include <functional>

//==============================================================================
class GlitchLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GlitchLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override;

    static const juce::Colour ink, accent, accent2, text, dim;
};

//==============================================================================
// A rotary that sits straight on the artwork. No box, no caption, no text entry
// - it reports its name to a shared status line on hover instead.
//==============================================================================
class GGKnob : public juce::Slider
{
public:
    GGKnob (juce::AudioProcessorValueTreeState& state,
            const juce::String& paramID,
            const juce::String& displayName);

    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit  (const juce::MouseEvent&) override;

    std::function<void (const juce::String&)> onHover;

    juce::String readout() const;

private:
    juce::String name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GGKnob)
};

//==============================================================================
// Live waveform readout - a nod to the Scope2 module in the 2005 patch.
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

private:
    //==========================================================================
    class Content : public juce::Component
    {
    public:
        explicit Content (GlitchGirlAudioProcessor&);

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

        void tick();                       // called from the editor's timer

        void setArtOnly (bool shouldHide);
        bool isArtOnly() const { return artOnly; }

    private:
        GGKnob* addKnob (const juce::String& id, const juce::String& name,
                         int cx, int cy, int size);

        static juce::StringArray divisionNamesForUI();

        void setStatus (const juce::String& s);

        GlitchGirlAudioProcessor& proc;

        juce::Image panelNormal, panelEgg, mouthImg;
        bool easterEgg = false;
        int  mouthClicks = 0;
        juce::uint32 lastMouthClickMs = 0;

        bool artOnly = false;

        // reactive state
        float level = 0.0f;
        uint32_t lastHits = 0;
        int   flashFrames = 0;
        juce::Random flickerRng;

        juce::String status;
        juce::uint32 statusSetMs = 0;

        std::vector<std::unique_ptr<GGKnob>> knobs;

        juce::ComboBox formABox, formBBox, presetBox, divisionBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> formAAtt, formBAtt, divAtt;

        juce::ToggleButton bypassButton { "BYP" };
        juce::ToggleButton muteButton   { "MUTE" };
        juce::ToggleButton clicksButton { "CLICKS" };
        juce::ToggleButton syncButton   { "SYNC" };
        juce::ToggleButton freezeButton { "FREEZE" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
            bypassAtt, muteAtt, clicksAtt, syncAtt, freezeAtt;

        juce::TextButton artButton { "" };

        GGScope scope;

        friend class GlitchGirlAudioProcessorEditor;
    };

    void timerCallback() override;

    GlitchGirlAudioProcessor& processor;
    GlitchLookAndFeel lnf;
    Content content;

    static constexpr int designW = 432;
    static constexpr int designH = 532;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlitchGirlAudioProcessorEditor)
};
