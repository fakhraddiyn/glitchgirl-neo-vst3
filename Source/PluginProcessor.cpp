#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
namespace
{
    juce::StringArray glitchFormNames()
    {
        return { "SWEEP", "POP", "RANDOM", "STAIR", "PULSE", "CHAOS" };
    }

    juce::AudioParameterFloatAttributes pct()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int)
            {
                return juce::String (juce::roundToInt (v * 100.0f)) + "%";
            });
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
GlitchGirlAudioProcessor::createParameterLayout()
{
    using namespace GGParam;
    using FloatParam  = juce::AudioParameterFloat;
    using ChoiceParam = juce::AudioParameterChoice;
    using BoolParam   = juce::AudioParameterBool;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const juce::NormalisableRange<float> unit { 0.0f, 1.0f };
    const juce::NormalisableRange<float> rate { 0.01f, 24.0f, 0.0f, 0.35f };

    // ---- GLITCH TYPE -------------------------------------------------------
    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { formA, 1 }, "GLITCH FORM SELECTION A", glitchFormNames(), 0));
    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { formB, 1 }, "GLITCH FORM SELECTION B", glitchFormNames(), 2));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { speedA, 1 }, "GLITCH FORM A CYCLING SPEED", rate, 1.2f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (v, 2) + " Hz"; })));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { speedB, 1 }, "GLITCH FORM B CYCLING SPEED", rate, 0.4f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (v, 2) + " Hz"; })));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { formOffset, 1 }, "GLITCH FORM A & B OFFSET", unit, 0.25f, pct()));

    // ---- BYPASS ------------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { wetDry, 1 }, "WET/DRY MIX", unit, 1.0f, pct()));
    layout.add (std::make_unique<BoolParam> (
        juce::ParameterID { bypass, 1 }, "INSTANT BYPASS", false));

    // ---- GLITCH LEVELS (delay feedback) ------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { lLarge, 1 }, "L LARGE GLITCH LEVEL", unit, 0.30f, pct()));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { rLarge, 1 }, "R LARGE GLITCH LEVEL", unit, 0.30f, pct()));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { lMid, 1 },   "L MID GLITCH LEVEL",   unit, 0.25f, pct()));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { rMid, 1 },   "R MID GLITCH LEVEL",   unit, 0.25f, pct()));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { lMicro, 1 }, "L MICRO GLITCH LEVEL", unit, 0.20f, pct()));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { rMicro, 1 }, "R MICRO GLITCH LEVEL", unit, 0.20f, pct()));

    // ---- GLITCH TRICKS -----------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { lDice, 1 },  "L DICE POINT",  unit, 0.20f, pct()));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { rDice, 1 },  "R DICE POINT",  unit, 0.20f, pct()));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { lSlice, 1 }, "L SLICE POINT", unit, 0.15f, pct()));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { rSlice, 1 }, "R SLICE POINT", unit, 0.15f, pct()));
    layout.add (std::make_unique<BoolParam> (
        juce::ParameterID { clicks, 1 }, "RANDOM STEREO CLICKS ON/OFF", false));

    // ---- VOLUME ------------------------------------------------------------
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { volume, 1 }, "OVERALL VOLUME", unit, 0.80f, pct()));
    layout.add (std::make_unique<BoolParam> (
        juce::ParameterID { mute, 1 },   "MUTE VOLUME", false));

    return layout;
}

//==============================================================================
GlitchGirlAudioProcessor::GlitchGirlAudioProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GLITCHGIRL-NEO", createParameterLayout())
{
}

//==============================================================================
void GlitchGirlAudioProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;

    formOscA.prepare (sr);
    formOscB.prepare (sr);
    chanL.prepare (sr);
    chanR.prepare (sr);

    clockCounter = 0;
    clockPeriod  = juce::jmax (16, (int) (sr / 12.0));

    smoothedMix .reset (sr, 0.02);
    smoothedGain.reset (sr, 0.02);
    smoothedMix .setCurrentAndTargetValue (param (GGParam::wetDry));
    smoothedGain.setCurrentAndTargetValue (param (GGParam::volume));

    juce::ignoreUnused (samplesPerBlock);
}

bool GlitchGirlAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    const auto& in  = layouts.getMainInputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return in == out;
}

//==============================================================================
void GlitchGirlAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                             juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numChannels == 0 || numSamples == 0)
        return;

    // ---- read parameters once per block -----------------------------------
    const int   fA       = (int) param (GGParam::formA);
    const int   fB       = (int) param (GGParam::formB);
    const float spA      = param (GGParam::speedA);
    const float spB      = param (GGParam::speedB);
    const float offset   = param (GGParam::formOffset);

    const bool  bypassed = param (GGParam::bypass) > 0.5f;
    const bool  muted    = param (GGParam::mute)   > 0.5f;
    const bool  clicksOn = param (GGParam::clicks) > 0.5f;

    const float fbLL = param (GGParam::lLarge), fbRL = param (GGParam::rLarge);
    const float fbLM = param (GGParam::lMid),   fbRM = param (GGParam::rMid);
    const float fbLu = param (GGParam::lMicro), fbRu = param (GGParam::rMicro);

    const float diceL = param (GGParam::lDice),  diceR = param (GGParam::rDice);
    const float sliceL= param (GGParam::lSlice), sliceR= param (GGParam::rSlice);

    smoothedMix .setTargetValue (param (GGParam::wetDry));
    smoothedGain.setTargetValue (muted ? 0.0f : param (GGParam::volume));

    formOscA.setRateHz (spA);
    formOscB.setRateHz (spB);

    // Instant bypass: hand the dry signal straight back, untouched.
    if (bypassed)
    {
        if (muted)
            buffer.clear();
        return;
    }

    // Base delay times. The micro line is wobbled by form B, which is where the
    // metallic comb movement in the original came from.
    const float largeBase = (float) (sampleRate * 0.375);
    const float midBase   = (float) (sampleRate * 0.092);
    const float microBase = (float) (sampleRate * 0.0068);

    float* left  = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int n = 0; n < numSamples; ++n)
    {
        const float lfoA = formOscA.next (fA, 0.0f);
        const float lfoB = formOscB.next (fB, offset);

        // Form B drives event density and the micro-delay wobble.
        const int targetPeriod = juce::jmax (
            16, (int) (sampleRate / (3.0 + (double) lfoB * 37.0)));
        clockPeriod = targetPeriod;

        bool tick = false;
        if (--clockCounter <= 0)
        {
            clockCounter = clockPeriod;
            tick = true;
        }

        if (tick)
        {
            chanL.onTick (diceL, sliceL, clockPeriod, clicksOn, 0.30f);
            if (right != nullptr)
                chanR.onTick (diceR, sliceR, clockPeriod, clicksOn, 0.30f);
        }

        const float microMod = microBase * (1.0f + lfoB * 1.8f);

        const float dryL = left[n];
        const float wetL = chanL.process (dryL, fbLL, fbLM, fbLu,
                                          largeBase, midBase, microMod, lfoA);

        const float mix  = smoothedMix.getNextValue();
        const float gain = smoothedGain.getNextValue();

        left[n] = (dryL + (wetL - dryL) * mix) * gain;

        if (right != nullptr)
        {
            const float dryR = right[n];
            const float wetR = chanR.process (dryR, fbRL, fbRM, fbRu,
                                              largeBase * 1.07f, midBase * 0.94f,
                                              microMod * 1.11f, lfoA);
            right[n] = (dryR + (wetR - dryR) * mix) * gain;
        }
    }

    // Final safety net - this plugin is built to misbehave, but not to blow
    // anyone's monitors up.
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        for (int n = 0; n < numSamples; ++n)
        {
            if (! std::isfinite (d[n])) d[n] = 0.0f;
            d[n] = juce::jlimit (-2.0f, 2.0f, d[n]);
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* GlitchGirlAudioProcessor::createEditor()
{
    return new GlitchGirlAudioProcessorEditor (*this);
}

void GlitchGirlAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto state = apvts.copyState(); state.isValid())
        if (auto xml = state.createXml())
            copyXmlToBinary (*xml, destData);
}

void GlitchGirlAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GlitchGirlAudioProcessor();
}
