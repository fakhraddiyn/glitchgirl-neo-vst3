#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
namespace
{
    juce::StringArray glitchFormNames()
    {
        return { "SWEEP", "POP", "RANDOM", "STAIR", "PULSE", "CHAOS" };
    }

    juce::StringArray divisionNames()
    {
        juce::StringArray a;
        for (int i = 0; i < kNumDivisions; ++i)
            a.add (kDivisions[i].name);
        return a;
    }

    juce::StringArray triggerSourceNames()
    {
        return { "CLOCK", "TRANSIENT", "BOTH" };
    }

    juce::StringArray bufferModeNames()
    {
        return { "FORWARD", "REVERSE", "PING-PONG", "TAPE-STOP" };
    }

    juce::StringArray retrigRollNames()
    {
        return { "EVERY TICK", "EVERY BEAT", "EVERY 2 BEATS", "EVERY BAR" };
    }

    juce::StringArray retrigLengthNames()
    {
        juce::StringArray a;
        for (int i = 1; i <= 16; ++i) a.add (juce::String (i) + (i == 1 ? " STEP" : " STEPS"));
        return a;
    }

    juce::StringArray retrigLookBackNames()
    {
        juce::StringArray a;
        for (int i = 0; i <= 48; ++i) a.add (i == 0 ? juce::String ("NOW") : juce::String (i) + " STEPS BACK");
        return a;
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

    // ---- GLITCH LEVELS -----------------------------------------------------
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

    // ---- new in the rebuild ------------------------------------------------
    layout.add (std::make_unique<BoolParam> (
        juce::ParameterID { tempoSync, 1 }, "TEMPO SYNC", true));
    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { division, 1 }, "SYNC DIVISION", divisionNames(), 6));  // 1/16
    layout.add (std::make_unique<BoolParam> (
        juce::ParameterID { freeze, 1 }, "FREEZE HOLD", false));
    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { bufferMode, 2 }, "BUFFER PLAYBACK MODE", bufferModeNames(), 0));
    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { trigSource, 2 }, "TRIGGER SOURCE", triggerSourceNames(), 0));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { trigThresh, 2 }, "TRIGGER THRESHOLD", unit, 0.5f, pct()));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { sliceSoft, 2 }, "SLICE EDGE SOFTNESS", unit, 0.0f, pct()));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { stereoOff, 2 }, "STEREO BUFFER OFFSET",
        juce::NormalisableRange<float> { -1.0f, 1.0f }, 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            const int ms = juce::roundToInt (std::abs (v) * 150.0f);
            if (ms == 0) return juce::String ("OFF");
            return juce::String (v > 0.0f ? "R " : "L ") + juce::String (ms) + " ms back";
        })));
    layout.add (std::make_unique<BoolParam> (
        juce::ParameterID { limiter, 2 }, "OUTPUT LIMITER", false));
    layout.add (std::make_unique<BoolParam> (
        juce::ParameterID { retrig, 2 }, "RETRIG HOLD", false));
    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { retrigLen, 2 }, "RETRIG LOOP LENGTH", retrigLengthNames(), 3));   // 4 steps
    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { retrigBack, 2 }, "RETRIG LOOK-BACK", retrigLookBackNames(), 0));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { retrigChance, 2 }, "RETRIG CHANCE", unit, 0.0f, pct()));
    layout.add (std::make_unique<ChoiceParam> (
        juce::ParameterID { retrigRoll, 2 }, "RETRIG ROLL RATE", retrigRollNames(), 0));
    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { retrigCurve, 2 }, "RETRIG CHANCE CURVE", unit, 0.0f, pct()));
    layout.add (std::make_unique<BoolParam> (
        juce::ParameterID { retrigSnap, 2 }, "RETRIG GRID SNAP", false));

    return layout;
}

//==============================================================================
GlitchGirlAudioProcessor::GlitchGirlAudioProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GLITCHGIRL-NEO", createParameterLayout())
{
    buildPresets();
}

//==============================================================================
void GlitchGirlAudioProcessor::buildPresets()
{
    using namespace GGParam;

    auto P = [] (juce::String n, std::vector<std::pair<juce::String, float>> v)
    {
        return GGPreset { std::move (n), std::move (v) };
    };

    presets = {
        // Index 0 must match the plugin's own boot state exactly: hosts treat
        // "select program 0" as a no-op when already on 0, so the first slot
        // has to be the state the plugin already starts in.
        P ("GLITCHGIRL DEFAULT", {}),

        P ("CLEAN SLATE", {
            { lLarge, 0.0f }, { rLarge, 0.0f }, { lMid, 0.0f }, { rMid, 0.0f },
            { lMicro, 0.0f }, { rMicro, 0.0f }, { lDice, 0.0f }, { rDice, 0.0f },
            { lSlice, 0.0f }, { rSlice, 0.0f }, { clicks, 0.0f },
            { speedA, 0.1f }, { speedB, 0.1f }, { wetDry, 0.0f }, { volume, 0.8f },
            { freeze, 0.0f }, { bypass, 0.0f }, { mute, 0.0f } }),

        P ("COLD 'N' STUTTERIN'", {
            { formA, 0.0f }, { formB, 0.4f }, { speedA, 0.30f }, { speedB, 0.45f },
            { formOffset, 0.30f },
            { lLarge, 0.35f }, { rLarge, 0.40f }, { lMid, 0.30f }, { rMid, 0.25f },
            { lMicro, 0.10f }, { rMicro, 0.12f },
            { lDice, 0.30f }, { rDice, 0.26f }, { lSlice, 0.55f }, { rSlice, 0.60f },
            { clicks, 0.0f }, { wetDry, 0.85f }, { volume, 0.85f } }),

        P ("LAZER GLITCHES", {
            { formA, 0.8f }, { formB, 0.8f }, { speedA, 0.62f }, { speedB, 0.55f },
            { formOffset, 0.50f },
            { lLarge, 0.10f }, { rLarge, 0.12f }, { lMid, 0.20f }, { rMid, 0.18f },
            { lMicro, 0.80f }, { rMicro, 0.86f },
            { lDice, 0.22f }, { rDice, 0.18f }, { lSlice, 0.20f }, { rSlice, 0.24f },
            { clicks, 0.0f }, { wetDry, 0.90f }, { volume, 0.80f } }),

        P ("BITSLAPPED", {
            { formA, 0.2f }, { formB, 1.0f }, { speedA, 0.50f }, { speedB, 0.25f },
            { formOffset, 0.65f },
            { lLarge, 0.20f }, { rLarge, 0.22f }, { lMid, 0.45f }, { rMid, 0.40f },
            { lMicro, 0.35f }, { rMicro, 0.30f },
            { lDice, 0.55f }, { rDice, 0.48f }, { lSlice, 0.35f }, { rSlice, 0.40f },
            { clicks, 1.0f }, { wetDry, 1.0f }, { volume, 0.78f } }),

        P ("ELASTIK COPYCATZ", {
            { formA, 0.0f }, { formB, 0.6f }, { speedA, 0.18f }, { speedB, 0.30f },
            { formOffset, 0.40f },
            { lLarge, 0.78f }, { rLarge, 0.84f }, { lMid, 0.50f }, { rMid, 0.44f },
            { lMicro, 0.15f }, { rMicro, 0.18f },
            { lDice, 0.15f }, { rDice, 0.12f }, { lSlice, 0.45f }, { rSlice, 0.50f },
            { clicks, 0.0f }, { wetDry, 0.75f }, { volume, 0.82f } }),

        P ("BOOMERANG-ANG-ANG", {
            { formA, 0.0f }, { formB, 0.0f }, { speedA, 0.12f }, { speedB, 0.22f },
            { formOffset, 0.50f },
            { lLarge, 0.88f }, { rLarge, 0.80f }, { lMid, 0.62f }, { rMid, 0.70f },
            { lMicro, 0.05f }, { rMicro, 0.08f },
            { lDice, 0.08f }, { rDice, 0.10f }, { lSlice, 0.30f }, { rSlice, 0.26f },
            { clicks, 0.0f }, { wetDry, 0.70f }, { volume, 0.80f } }),

        P ("SLIPPY SLIMEY STYLE", {
            { formA, 1.0f }, { formB, 0.0f }, { speedA, 0.22f }, { speedB, 0.14f },
            { formOffset, 0.70f },
            { lLarge, 0.30f }, { rLarge, 0.34f }, { lMid, 0.55f }, { rMid, 0.50f },
            { lMicro, 0.55f }, { rMicro, 0.60f },
            { lDice, 0.18f }, { rDice, 0.22f }, { lSlice, 0.40f }, { rSlice, 0.36f },
            { clicks, 0.0f }, { wetDry, 0.88f }, { volume, 0.80f } }),

        P ("TADPOLE WALTZ", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.35f }, { speedB, 0.40f },
            { formOffset, 0.33f },
            { lLarge, 0.25f }, { rLarge, 0.45f }, { lMid, 0.35f }, { rMid, 0.20f },
            { lMicro, 0.30f }, { rMicro, 0.42f },
            { lDice, 0.35f }, { rDice, 0.20f }, { lSlice, 0.25f }, { rSlice, 0.45f },
            { clicks, 1.0f }, { wetDry, 0.80f }, { volume, 0.80f } }),

        P ("THE HARD PINK LIE", {
            { formA, 0.4f }, { formB, 1.0f }, { speedA, 0.78f }, { speedB, 0.60f },
            { formOffset, 0.85f },
            { lLarge, 0.45f }, { rLarge, 0.50f }, { lMid, 0.70f }, { rMid, 0.66f },
            { lMicro, 0.72f }, { rMicro, 0.78f },
            { lDice, 0.70f }, { rDice, 0.75f }, { lSlice, 0.65f }, { rSlice, 0.70f },
            { clicks, 1.0f }, { wetDry, 1.0f }, { volume, 0.72f } }),

        P ("ALL SYSTEMS GLITCHOMINAL", {
            { formA, 0.4f }, { formB, 0.4f }, { speedA, 1.0f }, { speedB, 0.9f },
            { formOffset, 0.5f },
            { lLarge, 1.0f }, { rLarge, 1.0f }, { lMid, 1.0f }, { rMid, 1.0f },
            { lMicro, 1.0f }, { rMicro, 1.0f },
            { lDice, 0.85f }, { rDice, 0.85f }, { lSlice, 0.85f }, { rSlice, 0.85f },
            { clicks, 1.0f }, { wetDry, 1.0f }, { volume, 0.65f } }),

        // ---- Extended presets (GlitchGirl NEO X): these use the new controls ------
        P ("STUTTERING STANLEY", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.10f }, { speedB, 0.30f },
            { formOffset, 0.40f },
            { lLarge, 0.30f }, { rLarge, 0.30f }, { lMid, 0.25f }, { rMid, 0.25f },
            { lMicro, 0.10f }, { rMicro, 0.10f },
            { lDice, 0.10f }, { rDice, 0.10f }, { lSlice, 0.20f }, { rSlice, 0.20f },
            { clicks, 0.0f }, { wetDry, 0.85f }, { volume, 0.80f },
            { retrigChance, 0.45f }, { retrigLen, 1.0f / 15.0f }, { retrigRoll, 1.0f / 3.0f },
            { retrigCurve, 0.30f }, { retrigSnap, 1.0f } }),

        P ("TAPPED AND TUCKED", {
            { formA, 0.6f }, { formB, 0.0f }, { speedA, 0.10f }, { speedB, 0.20f },
            { formOffset, 0.30f },
            { lLarge, 0.20f }, { rLarge, 0.20f }, { lMid, 0.15f }, { rMid, 0.15f },
            { lMicro, 0.05f }, { rMicro, 0.05f },
            { lDice, 0.05f }, { rDice, 0.05f }, { lSlice, 0.50f }, { rSlice, 0.50f },
            { clicks, 0.0f }, { wetDry, 0.90f }, { volume, 0.80f },
            { bufferMode, 1.0f }, { trigSource, 0.5f }, { trigThresh, 0.55f } }),

        P ("THAI PING PONG SHOW", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.10f }, { speedB, 0.25f },
            { formOffset, 0.50f },
            { lLarge, 0.35f }, { rLarge, 0.35f }, { lMid, 0.40f }, { rMid, 0.40f },
            { lMicro, 0.10f }, { rMicro, 0.10f },
            { lDice, 0.12f }, { rDice, 0.12f }, { lSlice, 0.45f }, { rSlice, 0.45f },
            { clicks, 0.0f }, { wetDry, 0.85f }, { volume, 0.80f },
            { bufferMode, 2.0f / 3.0f }, { stereoOff, 0.75f }, { sliceSoft, 0.35f },
            { retrigChance, 0.25f }, { retrigRoll, 1.0f }, { retrigLen, 3.0f / 15.0f } }),

        P ("BACKWARDS BOUNCER", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.10f }, { speedB, 0.35f },
            { formOffset, 0.45f },
            { lLarge, 0.25f }, { rLarge, 0.25f }, { lMid, 0.30f }, { rMid, 0.30f },
            { lMicro, 0.20f }, { rMicro, 0.20f },
            { lDice, 0.10f }, { rDice, 0.10f }, { lSlice, 0.60f }, { rSlice, 0.60f },
            { clicks, 0.0f }, { wetDry, 0.85f }, { volume, 0.80f },
            { bufferMode, 1.0f / 3.0f }, { trigSource, 1.0f }, { trigThresh, 0.40f },
            { retrigChance, 0.30f }, { retrigRoll, 2.0f / 3.0f }, { retrigBack, 4.0f / 48.0f },
            { retrigLen, 3.0f / 15.0f } }),

        P ("WIDE ASS", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.10f }, { speedB, 0.30f },
            { formOffset, 0.50f },
            { lLarge, 0.50f }, { rLarge, 0.50f }, { lMid, 0.50f }, { rMid, 0.50f },
            { lMicro, 0.30f }, { rMicro, 0.30f },
            { lDice, 0.15f }, { rDice, 0.15f }, { lSlice, 0.30f }, { rSlice, 0.30f },
            { clicks, 1.0f }, { wetDry, 0.85f }, { volume, 0.75f },
            { stereoOff, 0.10f }, { sliceSoft, 0.60f }, { limiter, 1.0f } }),

        P ("EXTENDED MAG", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.15f }, { speedB, 0.35f },
            { formOffset, 0.50f },
            { lLarge, 0.50f }, { rLarge, 0.50f }, { lMid, 0.45f }, { rMid, 0.45f },
            { lMicro, 0.20f }, { rMicro, 0.20f },
            { lDice, 0.15f }, { rDice, 0.15f }, { lSlice, 0.40f }, { rSlice, 0.40f },
            { clicks, 1.0f }, { wetDry, 0.90f }, { volume, 0.75f },
            { bufferMode, 2.0f / 3.0f }, { trigSource, 1.0f }, { trigThresh, 0.50f },
            { stereoOff, 0.65f }, { sliceSoft, 0.20f }, { limiter, 1.0f },
            { retrigChance, 0.50f }, { retrigCurve, 0.50f }, { retrigRoll, 1.0f / 3.0f },
            { retrigSnap, 1.0f }, { retrigLen, 7.0f / 15.0f }, { retrigBack, 8.0f / 48.0f } }),

        // ---- a mix of the old controls and the new ----------------------------------
        P ("BLUE BALLS BUFFER", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.10f }, { speedB, 0.25f }, { formOffset, 0.40f },
            { lLarge, 0.30f }, { rLarge, 0.30f }, { lMid, 0.20f }, { rMid, 0.20f }, { lMicro, 0.05f }, { rMicro, 0.05f },
            { lDice, 0.05f }, { rDice, 0.05f }, { lSlice, 0.15f }, { rSlice, 0.15f },
            { clicks, 0.0f }, { wetDry, 0.85f }, { volume, 0.80f },
            { retrigChance, 0.50f }, { retrigLen, 7.0f / 15.0f }, { retrigRoll, 1.0f },
            { retrigCurve, 0.60f }, { retrigSnap, 1.0f } }),

        P ("PREMATURE EJECT", {
            { formA, 0.6f }, { formB, 0.0f }, { speedA, 0.10f }, { speedB, 0.30f }, { formOffset, 0.30f },
            { lLarge, 0.15f }, { rLarge, 0.15f }, { lMid, 0.10f }, { rMid, 0.10f }, { lMicro, 0.05f }, { rMicro, 0.05f },
            { lDice, 0.10f }, { rDice, 0.10f }, { lSlice, 0.70f }, { rSlice, 0.70f },
            { clicks, 0.0f }, { wetDry, 0.90f }, { volume, 0.80f },
            { bufferMode, 1.0f }, { trigSource, 0.5f }, { trigThresh, 0.35f } }),

        P ("TWERK TEAM SIX", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.10f }, { speedB, 0.30f }, { formOffset, 0.50f },
            { lLarge, 0.25f }, { rLarge, 0.25f }, { lMid, 0.45f }, { rMid, 0.45f }, { lMicro, 0.25f }, { rMicro, 0.25f },
            { lDice, 0.20f }, { rDice, 0.20f }, { lSlice, 0.35f }, { rSlice, 0.35f },
            { clicks, 1.0f }, { wetDry, 0.85f }, { volume, 0.80f },
            { bufferMode, 2.0f / 3.0f }, { stereoOff, 0.85f },
            { retrigChance, 0.60f }, { retrigLen, 0.0f }, { retrigRoll, 1.0f / 3.0f },
            { retrigCurve, 0.20f }, { retrigSnap, 1.0f } }),

        P ("SPANK THE MONKEY", {
            { formA, 0.8f }, { formB, 0.6f }, { speedA, 0.50f }, { speedB, 0.55f }, { formOffset, 0.60f },
            { lLarge, 0.20f }, { rLarge, 0.20f }, { lMid, 0.30f }, { rMid, 0.30f }, { lMicro, 0.50f }, { rMicro, 0.50f },
            { lDice, 0.30f }, { rDice, 0.30f }, { lSlice, 0.80f }, { rSlice, 0.80f },
            { clicks, 1.0f }, { wetDry, 1.0f }, { volume, 0.70f },
            { trigSource, 1.0f }, { trigThresh, 0.60f }, { limiter, 1.0f } }),

        P ("DIRTY SANCHEZ DELAY", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.10f }, { speedB, 0.20f }, { formOffset, 0.50f },
            { lLarge, 0.90f }, { rLarge, 0.85f }, { lMid, 0.80f }, { rMid, 0.75f }, { lMicro, 0.30f }, { rMicro, 0.30f },
            { lDice, 0.10f }, { rDice, 0.10f }, { lSlice, 0.15f }, { rSlice, 0.15f },
            { clicks, 0.0f }, { wetDry, 0.80f }, { volume, 0.70f },
            { stereoOff, 0.80f }, { limiter, 1.0f } }),

        P ("NIPPLE CLAMP CLICKS", {
            { formA, 0.2f }, { formB, 0.0f }, { speedA, 0.60f }, { speedB, 0.50f }, { formOffset, 0.50f },
            { lLarge, 0.10f }, { rLarge, 0.10f }, { lMid, 0.20f }, { rMid, 0.20f }, { lMicro, 0.80f }, { rMicro, 0.80f },
            { lDice, 0.60f }, { rDice, 0.60f }, { lSlice, 0.30f }, { rSlice, 0.30f },
            { clicks, 1.0f }, { wetDry, 0.90f }, { volume, 0.70f } }),

        P ("BACKDOOR BOUNCE", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.10f }, { speedB, 0.30f }, { formOffset, 0.45f },
            { lLarge, 0.20f }, { rLarge, 0.20f }, { lMid, 0.35f }, { rMid, 0.35f }, { lMicro, 0.15f }, { rMicro, 0.15f },
            { lDice, 0.15f }, { rDice, 0.15f }, { lSlice, 0.50f }, { rSlice, 0.50f },
            { clicks, 0.0f }, { wetDry, 0.85f }, { volume, 0.80f },
            { bufferMode, 1.0f / 3.0f }, { stereoOff, 0.65f },
            { retrigChance, 0.40f }, { retrigLen, 1.0f / 15.0f }, { retrigRoll, 1.0f / 3.0f }, { retrigSnap, 1.0f } }),

        P ("LEATHER AND LASERS", {
            { formA, 0.0f }, { formB, 0.8f }, { speedA, 0.80f }, { speedB, 0.70f }, { formOffset, 0.55f },
            { lLarge, 0.20f }, { rLarge, 0.20f }, { lMid, 0.40f }, { rMid, 0.40f }, { lMicro, 0.70f }, { rMicro, 0.70f },
            { lDice, 0.25f }, { rDice, 0.25f }, { lSlice, 0.40f }, { rSlice, 0.40f },
            { clicks, 0.0f }, { wetDry, 0.95f }, { volume, 0.70f },
            { trigSource, 1.0f }, { trigThresh, 0.45f }, { sliceSoft, 0.15f } }),

        P ("BOUNCY CASTLE OF SIN", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.10f }, { speedB, 0.35f }, { formOffset, 0.50f },
            { lLarge, 0.40f }, { rLarge, 0.40f }, { lMid, 0.50f }, { rMid, 0.50f }, { lMicro, 0.20f }, { rMicro, 0.20f },
            { lDice, 0.20f }, { rDice, 0.20f }, { lSlice, 0.60f }, { rSlice, 0.60f },
            { clicks, 1.0f }, { wetDry, 0.85f }, { volume, 0.80f },
            { bufferMode, 2.0f / 3.0f }, { stereoOff, 0.15f }, { sliceSoft, 0.50f },
            { retrigChance, 0.35f }, { retrigLen, 0.0f }, { retrigCurve, 0.50f } }),

        P ("I LIKE IT WET AND SLOW", {
            { formA, 0.6f }, { formB, 0.0f }, { speedA, 0.05f }, { speedB, 0.10f }, { formOffset, 0.50f },
            { lLarge, 0.70f }, { rLarge, 0.70f }, { lMid, 0.50f }, { rMid, 0.50f }, { lMicro, 0.10f }, { rMicro, 0.10f },
            { lDice, 0.05f }, { rDice, 0.05f }, { lSlice, 0.20f }, { rSlice, 0.20f },
            { clicks, 0.0f }, { wetDry, 0.70f }, { volume, 0.80f },
            { bufferMode, 1.0f / 3.0f }, { sliceSoft, 1.0f }, { stereoOff, 0.75f },
            { retrigChance, 0.20f }, { retrigLen, 3.0f / 15.0f }, { retrigRoll, 1.0f }, { retrigCurve, 0.80f } }),

        P ("SAFE WORD IS SINE WAVE", {
            { formA, 1.0f }, { formB, 0.4f }, { speedA, 0.70f }, { speedB, 0.80f }, { formOffset, 0.70f },
            { lLarge, 0.80f }, { rLarge, 0.80f }, { lMid, 0.80f }, { rMid, 0.80f }, { lMicro, 0.80f }, { rMicro, 0.80f },
            { lDice, 0.50f }, { rDice, 0.50f }, { lSlice, 0.70f }, { rSlice, 0.70f },
            { clicks, 1.0f }, { wetDry, 1.0f }, { volume, 0.70f },
            { trigSource, 1.0f }, { trigThresh, 0.50f }, { limiter, 1.0f } }),

        P ("ORGY OF ECHOES", {
            { formA, 0.6f }, { formB, 0.2f }, { speedA, 0.15f }, { speedB, 0.40f }, { formOffset, 0.50f },
            { lLarge, 1.0f }, { rLarge, 1.0f }, { lMid, 1.0f }, { rMid, 1.0f }, { lMicro, 0.60f }, { rMicro, 0.60f },
            { lDice, 0.40f }, { rDice, 0.40f }, { lSlice, 0.50f }, { rSlice, 0.50f },
            { clicks, 1.0f }, { wetDry, 1.0f }, { volume, 0.65f },
            { bufferMode, 2.0f / 3.0f }, { stereoOff, 0.90f }, { trigSource, 1.0f }, { limiter, 1.0f },
            { retrigChance, 0.50f }, { retrigLen, 3.0f / 15.0f }, { retrigRoll, 1.0f / 3.0f },
            { retrigCurve, 0.30f }, { retrigSnap, 1.0f } })
    };
}

int GlitchGirlAudioProcessor::getNumPrograms()
{
    return juce::jmax (1, (int) presets.size());
}

const juce::String GlitchGirlAudioProcessor::getProgramName (int index)
{
    if (juce::isPositiveAndBelow (index, (int) presets.size()))
        return presets[(size_t) index].name;
    return {};
}

void GlitchGirlAudioProcessor::setCurrentProgram (int index)
{
    using namespace GGParam;

    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    currentProgram = index;

    // Reset every control to its default first, so a preset never inherits
    // leftovers from whatever was loaded before it.
    static const char* allIDs[] = {
        formA, formB, speedA, speedB, formOffset, wetDry, bypass,
        lLarge, rLarge, lMid, rMid, lMicro, rMicro,
        lDice, rDice, lSlice, rSlice, clicks,
        volume, mute, tempoSync, division, freeze, bufferMode, trigSource, trigThresh, sliceSoft, stereoOff, limiter, retrig, retrigLen, retrigBack, retrigChance, retrigRoll, retrigCurve, retrigSnap
    };

    for (auto* id : allIDs)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->getDefaultValue());

    for (const auto& [id, value] : presets[(size_t) index].values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (value);
}

//==============================================================================
void GlitchGirlAudioProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;

    formOscA.prepare (sr);
    formOscB.prepare (sr);
    chanL.prepare (sr);
    chanR.prepare (sr);
    detector.prepare (sr);
    outLimiter.prepare (sr);

    clockCounter = 0;
    rtWasBusy = rtAutoBurst = false; rtRestRemain = 0; rtRollPhase = 0; rtRollOpen = true; rtQuantHold = false; rtLastStep = -1;
    clockPeriod  = juce::jmax (16, (int) (sr / 12.0));

    smoothedMix .reset (sr, 0.02);
    smoothedGain.reset (sr, 0.02);
    smoothedMix .setCurrentAndTargetValue (param (GGParam::wetDry));
    smoothedGain.setCurrentAndTargetValue (param (GGParam::volume));

    scopeBuf.fill (0.0f);
    scopeWrite.store (0);
    levelFollower = 0.0f;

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
                                             juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numChannels == 0 || numSamples == 0)
        return;

    // ---- parameters --------------------------------------------------------
    const int   fA     = (int) param (GGParam::formA);
    const int   fB     = (int) param (GGParam::formB);
    const float spA    = param (GGParam::speedA);
    const float spB    = param (GGParam::speedB);
    const float offset = param (GGParam::formOffset);

    const bool  bypassed = param (GGParam::bypass) > 0.5f;
    const bool  muted    = param (GGParam::mute)   > 0.5f;
    const bool  clicksOn = param (GGParam::clicks) > 0.5f;
    const bool  syncOn   = param (GGParam::tempoSync) > 0.5f;
    const int   divIdx   = juce::jlimit (0, kNumDivisions - 1, (int) param (GGParam::division));

    const float fbLL = param (GGParam::lLarge), fbRL = param (GGParam::rLarge);
    const float fbLM = param (GGParam::lMid),   fbRM = param (GGParam::rMid);
    const float fbLu = param (GGParam::lMicro), fbRu = param (GGParam::rMicro);

    const float diceL  = param (GGParam::lDice),  diceR  = param (GGParam::rDice);
    const float sliceL = param (GGParam::lSlice), sliceR = param (GGParam::rSlice);

    smoothedMix .setTargetValue (param (GGParam::wetDry));
    smoothedGain.setTargetValue (muted ? 0.0f : param (GGParam::volume));

    formOscA.setRateHz (spA);
    formOscB.setRateHz (spB);

    const bool  limitOn = param (GGParam::limiter) > 0.5f;
    if (! limitOn) outLimiter.reset();

    const int   trigSrc = juce::jlimit (0, (int) tsNumSources - 1, (int) param (GGParam::trigSource));
    const float hitRatio = 1.15f + param (GGParam::trigThresh) * 2.5f;

    const int bMode = juce::jlimit (0, (int) bmNumModes - 1, (int) param (GGParam::bufferMode));
    chanL.setBufferMode (bMode);
    chanR.setBufferMode (bMode);
    chanL.setSliceSoftness (param (GGParam::sliceSoft));
    chanR.setSliceSoftness (param (GGParam::sliceSoft));

    // Stereo buffer offset: the chosen side takes its slices and freeze loop from
    // that much further back in time (up to 150 ms), the other side stays put.
    const float stereoOffset = param (GGParam::stereoOff);
    const int   maxOffset    = (int) (sampleRate * 0.150);
    chanL.setBufferOffset ((int) (juce::jmax (0.0f, -stereoOffset) * (float) maxOffset));
    chanR.setBufferOffset ((int) (juce::jmax (0.0f,  stereoOffset) * (float) maxOffset));

    // ---- MIDI triggering ---------------------------------------------------
    // C = dice hit, D = slice hit, E = freeze while held, F = retrig loop while held (any octave).
    bool midiDice = false, midiSlice = false;

    for (const auto meta : midiMessages)
    {
        const auto m = meta.getMessage();

        if (m.isNoteOn())
        {
            switch (m.getNoteNumber() % 12)
            {
                case 0: midiDice  = true; break;
                case 2: midiSlice = true; break;
                case 4: midiFreezeHeld = true; break;
                case 5: midiRetrigHeld = true; break;
                default: break;
            }
        }
        else if (m.isNoteOff() && (m.getNoteNumber() % 12) == 4)
        {
            midiFreezeHeld = false;
        }
        else if (m.isNoteOff() && (m.getNoteNumber() % 12) == 5)
        {
            midiRetrigHeld = false;
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            midiFreezeHeld = false;
            midiRetrigHeld = false;
        }
    }

    const bool freezeOn = (param (GGParam::freeze) > 0.5f) || midiFreezeHeld;
    chanL.setFreeze (freezeOn);
    chanR.setFreeze (freezeOn);

    // Retrig loops a number of sixteenth-note steps, so it needs a tempo: the host's,
    // or 120 BPM when there isn't one.
    double hostBpm = 120.0, hostPpq = 0.0;
    bool   hasPpq  = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())
                hostBpm = juce::jlimit (40.0, 300.0, *b);
            if (auto q = pos->getPpqPosition())
            {
                hostPpq = *q;
                hasPpq  = pos->getIsPlaying();
            }
        }

    // GRID SNAP: retrig starts on the host's next sixteenth-note step instead of the
    // instant it is triggered, so the loop it grabs and plays lines up with the beat.
    // Needs the host to be playing and to report its position.
    const bool snapOn = (param (GGParam::retrigSnap) > 0.5f) && hasPpq;
    if (! snapOn) rtLastStep = -1;

    const int rtStepSamples = (int) (sampleRate * 60.0 / hostBpm / 4.0);
    const int rtSteps       = 1 + juce::jlimit (0, 15, (int) param (GGParam::retrigLen));
    const int rtBack        = juce::jlimit (0, 48, (int) param (GGParam::retrigBack));
    const bool retrigOn     = (param (GGParam::retrig) > 0.5f) || midiRetrigHeld;
    // CURVE bends the chance knob so the low end gets rarer: 0 = straight, 100% = cubed.
    const float retrigChance = std::pow (param (GGParam::retrigChance),
                                         1.0f + 2.0f * param (GGParam::retrigCurve));
    static const int kRollBeats[] = { 0, 1, 2, 4 };
    const int rollInterval = kRollBeats[juce::jlimit (0, 3, (int) param (GGParam::retrigRoll))] * 4 * rtStepSamples;
    if (! snapOn)
    {
        rtQuantHold = false;
        chanL.setRetrig (retrigOn, rtStepSamples, rtSteps, rtBack);
        chanR.setRetrig (retrigOn, rtStepSamples, rtSteps, rtBack);
    }
    else if (! retrigOn && rtQuantHold)
    {
        rtQuantHold = false;
        chanL.setRetrig (false, rtStepSamples, rtSteps, rtBack);
        chanR.setRetrig (false, rtStepSamples, rtSteps, rtBack);
    }

    uint32_t hits = uiGlitchHits.load();

    if (midiDice)
    {
        chanL.triggerDice (clockPeriod);
        chanR.triggerDice (clockPeriod);
        ++hits;
    }
    if (midiSlice)
    {
        chanL.triggerSlice();
        chanR.triggerSlice();
        ++hits;
    }

    // ---- instant bypass ----------------------------------------------------
    if (bypassed)
    {
        if (muted) buffer.clear();
        uiGlitchHits.store (hits);
        return;
    }

    // ---- tempo sync --------------------------------------------------------
    double syncedPeriod = 0.0;
    if (syncOn)
    {
        double bpm = 120.0;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto b = pos->getBpm())
                    bpm = juce::jlimit (20.0, 300.0, *b);

        const double secondsPerTick = kDivisions[divIdx].beats * 60.0 / bpm;
        syncedPeriod = juce::jmax (16.0, secondsPerTick * sampleRate);
    }

    const float largeBase = (float) (sampleRate * 0.375);
    const float midBase   = (float) (sampleRate * 0.092);
    const float microBase = (float) (sampleRate * 0.0068);

    float* left  = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    int   localScopeWrite = scopeWrite.load();
    float crushForUI = 0.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        const float lfoA = formOscA.next (fA, 0.0f);
        const float lfoB = formOscB.next (fB, offset);
        crushForUI = lfoA;

        // Free-running: form B drives event density. Synced: the grid does.
        clockPeriod = syncOn
            ? (int) syncedPeriod
            : juce::jmax (16, (int) (sampleRate / (3.0 + (double) lfoB * 37.0)));

        // After a random retrig lets go there is a 50% chance it rests: no new random
        // retrig for 4-16 steps, so it can't string together a lucky streak.
        {
            const bool busyNow = chanL.retrigBusy();
            if (retrigOn) rtAutoBurst = false;
            if (rtWasBusy && ! busyNow && rtAutoBurst)
            {
                rtAutoBurst = false;
                if (rtRng.nextFloat() < 0.5f)
                    rtRestRemain = (4 + rtRng.nextInt (13)) * rtStepSamples;
            }
            rtWasBusy = busyNow;
            if (rtRestRemain > 0) --rtRestRemain;
        }

        // Roll windows: on the beat / bar grid, or every tick when ROLL RATE is EVERY TICK.
        if (rollInterval <= 0) rtRollOpen = true;
        else if (++rtRollPhase >= rollInterval) { rtRollPhase = 0; rtRollOpen = true; }

        // Host step grid (sixteenths), for GRID SNAP.
        bool stepBoundary = false;
        if (snapOn)
        {
            const double sp = hostPpq * 4.0 + (double) n * (hostBpm / 60.0 * 4.0 / sampleRate);
            const long long idx = (long long) std::floor (sp);
            if (idx != rtLastStep) { stepBoundary = (rtLastStep >= 0); rtLastStep = idx; }

            if (stepBoundary && retrigOn && ! rtQuantHold)
            {
                rtQuantHold = true;
                chanL.setRetrig (true, rtStepSamples, rtSteps, rtBack);
                chanR.setRetrig (true, rtStepSamples, rtSteps, rtBack);
            }
        }

        bool tick = false;
        if (--clockCounter <= 0)
        {
            clockCounter = clockPeriod;
            tick = (trigSrc != tsTransient);
        }

        // Hits in the incoming audio can fire the same events as the clock.
        if (trigSrc != tsClock)
        {
            const float lv = std::abs (left[n]);
            const float rv = (right != nullptr ? std::abs (right[n]) : lv);
            if (detector.process (juce::jmax (lv, rv), hitRatio))
                tick = true;
        }

        if (tick)
        {
            if (chanL.onTick (diceL, sliceL, clockPeriod, clicksOn, 0.30f)) ++hits;
            if (right != nullptr)
                if (chanR.onTick (diceR, sliceR, clockPeriod, clicksOn, 0.30f)) ++hits;
        }

        // Random retrig: both sides grab the same loop at the same moment, then let go
        // after a few passes. With GRID SNAP it rolls on the host's step grid.
        if (snapOn ? stepBoundary : tick)
        {
            const bool rolling = rtRollOpen;
            rtRollOpen = false;     // one roll per window, taken at the first roll point inside it

            if (rolling && retrigChance > 0.0f && rtRestRemain <= 0 && ! chanL.retrigBusy()
                && rtRng.nextFloat() < retrigChance)
            {
                const int reps = 2 + rtRng.nextInt (4);
                chanL.autoRetrig (rtStepSamples, rtSteps, rtBack, reps);
                if (right != nullptr) chanR.autoRetrig (rtStepSamples, rtSteps, rtBack, reps);
                rtAutoBurst = true;
                ++hits;
            }
        }

        const float microMod = microBase * (1.0f + lfoB * 1.8f);

        const float dryL = left[n];
        const float wetL = chanL.process (dryL, fbLL, fbLM, fbLu,
                                          largeBase, midBase, microMod, lfoA);

        const float mix  = smoothedMix.getNextValue();
        const float gain = smoothedGain.getNextValue();

        const float outL = (dryL + (wetL - dryL) * mix) * gain;
        left[n] = outL;

        float outR = outL;
        if (right != nullptr)
        {
            const float dryR = right[n];
            const float wetR = chanR.process (dryR, fbRL, fbRM, fbRu,
                                              largeBase * 1.07f, midBase * 0.94f,
                                              microMod * 1.11f, lfoA);
            outR = (dryR + (wetR - dryR) * mix) * gain;
            right[n] = outR;
        }

        // ---- output safety -------------------------------------------------
        if (limitOn)
        {
            float l = left[n];
            float r = (right != nullptr ? right[n] : l);
            outLimiter.process (l, r);
            left[n] = l;
            if (right != nullptr) right[n] = r;
        }

        // ---- UI telemetry --------------------------------------------------
        const float mono = 0.5f * (left[n] + (right != nullptr ? right[n] : left[n]));
        const float rect = std::abs (mono);
        levelFollower += (rect - levelFollower) * (rect > levelFollower ? 0.25f : 0.0025f);

        if (++scopeDecim >= 4)
        {
            scopeDecim = 0;
            scopeBuf[(size_t) localScopeWrite] = juce::jlimit (-1.0f, 1.0f, mono);
            localScopeWrite = (localScopeWrite + 1) % scopeSize;
        }
    }

    scopeWrite.store (localScopeWrite);
    uiLevel.store (juce::jlimit (0.0f, 1.0f, levelFollower * 2.2f));
    uiCrush.store (crushForUI);
    uiGlitchHits.store (hits);

    // Safety net - built to misbehave, not to blow up monitors.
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
