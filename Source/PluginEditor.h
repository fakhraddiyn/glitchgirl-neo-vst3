#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
// Retro-industrial look: near-black panel, orange accent lifted from the
// original "[NEO]" badge, green secondary from the 2005 help sheet.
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

    juce::Font getLabelFont (juce::Label&) override;

    static const juce::Colour panel, ink, accent, accent2, text, dim;
};

//==============================================================================
// A rotary with its caption underneath.
//==============================================================================
class GGKnob : public juce::Component
{
public:
    GGKnob (juce::AudioProcessorValueTreeState& state,
            const juce::String& paramID, const juce::String& caption);

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    juce::Slider slider;
    juce::String captionText;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
class GlitchGirlAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit GlitchGirlAudioProcessorEditor (GlitchGirlAudioProcessor&);
    ~GlitchGirlAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    //==========================================================================
    // Fixed 432x532 design surface; the editor scales it.
    //==========================================================================
    class Content : public juce::Component
    {
    public:
        explicit Content (GlitchGirlAudioProcessor&);
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void addCluster (const juce::String& title, juce::Rectangle<int> bounds);

        GlitchGirlAudioProcessor& proc;

        juce::Image panelArt;

        std::vector<std::unique_ptr<GGKnob>> knobs;

        juce::ComboBox formABox, formBBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> formAAtt, formBAtt;

        juce::ToggleButton bypassButton { "INSTANT BYPASS" };
        juce::ToggleButton clicksButton { "RANDOM STEREO CLICKS" };
        juce::ToggleButton muteButton   { "MUTE" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt, clicksAtt, muteAtt;

        struct ClusterBox { juce::String title; juce::Rectangle<int> bounds; };
        std::vector<ClusterBox> clusters;

        GGKnob* knob (const juce::String& id, const juce::String& caption);
    };

    GlitchGirlAudioProcessor& processor;
    GlitchLookAndFeel lnf;
    Content content;

    static constexpr int designW = 432;
    static constexpr int designH = 532;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlitchGirlAudioProcessorEditor)
};
