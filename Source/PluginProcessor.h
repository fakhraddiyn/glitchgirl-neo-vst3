#pragma once

#include <JuceHeader.h>
#include <vector>
#include <cmath>

//==============================================================================
// Parameter IDs. The visible names are the original GlitchGirl NEO control
// captions, recovered from the 2005 SynthEdit project data.
//==============================================================================
namespace GGParam
{
    static constexpr const char* formA      = "form_a";
    static constexpr const char* formB      = "form_b";
    static constexpr const char* speedA     = "speed_a";
    static constexpr const char* speedB     = "speed_b";
    static constexpr const char* formOffset = "form_offset";

    static constexpr const char* wetDry     = "wet_dry";
    static constexpr const char* bypass     = "instant_bypass";

    static constexpr const char* lLarge     = "l_large";
    static constexpr const char* rLarge     = "r_large";
    static constexpr const char* lMid       = "l_mid";
    static constexpr const char* rMid       = "r_mid";
    static constexpr const char* lMicro     = "l_micro";
    static constexpr const char* rMicro     = "r_micro";

    static constexpr const char* lDice      = "l_dice";
    static constexpr const char* rDice      = "r_dice";
    static constexpr const char* lSlice     = "l_slice";
    static constexpr const char* rSlice     = "r_slice";
    static constexpr const char* clicks     = "stereo_clicks";

    static constexpr const char* volume     = "overall_volume";
    static constexpr const char* mute       = "mute_volume";
}

//==============================================================================
// Glitch form oscillator.
//
// Stands in for the EVM LFO that drove the original's glitch character.
// "Sweeping, popping, random... whatever you want" - the original's own words.
//==============================================================================
class GlitchForm
{
public:
    enum Form { Sweep = 0, Pop, Random, Stair, Pulse, Chaos, numForms };

    void prepare (double sr)
    {
        sampleRate = sr;
        phase = 0.0;
        held = 0.0f;
        smoothed = 0.0f;
        rng.setSeedRandomly();
    }

    void setRateHz (float hz) noexcept
    {
        increment = (double) juce::jmax (0.0f, hz) / sampleRate;
    }

    // offsetPhase shifts this oscillator relative to its partner (the original's
    // "GLITCH FORM A & B OFFSET").
    float next (int form, float offsetPhase) noexcept
    {
        phase += increment;
        if (phase >= 1.0)
            phase -= std::floor (phase);

        double shifted = phase + (double) offsetPhase;
        shifted -= std::floor (shifted);
        const float p = (float) shifted;

        // Detect a wrap of the *shifted* phase so sample-and-hold forms step in
        // the right place regardless of offset.
        const bool wrapped = (p < lastShifted);
        lastShifted = p;

        float v = 0.0f;

        switch (form)
        {
            case Sweep:  v = 1.0f - std::abs (2.0f * p - 1.0f);           break;
            case Pop:    v = std::exp (-7.0f * p);                        break;
            case Random: if (wrapped) held = rng.nextFloat();  v = held;  break;
            case Stair:  v = std::floor (p * 8.0f) / 7.0f;                break;
            case Pulse:  v = (p < 0.5f ? 1.0f : 0.0f);                    break;
            case Chaos:
            {
                if (wrapped) held = rng.nextFloat();
                smoothed += (held - smoothed) * 0.0015f;
                v = smoothed;
                break;
            }
            default: break;
        }

        return juce::jlimit (0.0f, 1.0f, v);
    }

private:
    double sampleRate = 44100.0;
    double phase = 0.0, increment = 0.0;
    float  lastShifted = 0.0f, held = 0.0f, smoothed = 0.0f;
    juce::Random rng;
};

//==============================================================================
// Fractional-delay line with linear interpolation.
//==============================================================================
class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        size = juce::jmax (4, maxSamples);
        buffer.assign ((size_t) size, 0.0f);
        writePos = 0;
    }

    void reset() { std::fill (buffer.begin(), buffer.end(), 0.0f); writePos = 0; }

    inline float read (float delaySamples) const noexcept
    {
        float rp = (float) writePos - juce::jlimit (1.0f, (float) (size - 2), delaySamples);
        while (rp < 0.0f) rp += (float) size;

        const int   i0 = (int) rp;
        const float f  = rp - (float) i0;
        const int   i1 = (i0 + 1) % size;

        return buffer[(size_t) i0] + f * (buffer[(size_t) i1] - buffer[(size_t) i0]);
    }

    inline void push (float v) noexcept
    {
        buffer[(size_t) writePos] = v;
        writePos = (writePos + 1) % size;
    }

private:
    std::vector<float> buffer;
    int size = 0, writePos = 0;
};

//==============================================================================
// One channel of destruction: delay network, dice/slice engine, bit crusher.
//==============================================================================
class GlitchChannel
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;

        large.prepare ((int) (sr * 1.2));
        mid  .prepare ((int) (sr * 0.5));
        micro.prepare ((int) (sr * 0.05));

        historySize = (int) (sr * 1.5);
        history.assign ((size_t) historySize, 0.0f);
        historyWrite = 0;

        gateRemain = 0;
        sliceActive = false;
        sliceRemain = slicePos = sliceLen = sliceStart = 0;
        holdCounter = 0;
        holdValue = 0.0f;
        clickRemain = 0;
        clickAmp = 0.0f;
        gateGain = 1.0f;

        rng.setSeedRandomly();
    }

    void reset()
    {
        large.reset(); mid.reset(); micro.reset();
        std::fill (history.begin(), history.end(), 0.0f);
        historyWrite = 0;
        gateRemain = 0; sliceActive = false; clickRemain = 0;
        gateGain = 1.0f;
    }

    // Called on each clock tick from the processor.
    void onTick (float dicePoint, float slicePoint, int tickSamples,
                 bool clicksOn, float clickChance) noexcept
    {
        if (dicePoint > 0.0f && rng.nextFloat() < dicePoint)
            gateRemain = juce::jmax (16, (int) (tickSamples * (0.15f + rng.nextFloat() * 0.85f)));

        if (slicePoint > 0.0f && rng.nextFloat() < slicePoint)
        {
            sliceLen    = (int) (sampleRate * (0.012f + rng.nextFloat() * 0.13f));
            sliceLen    = juce::jlimit (32, historySize / 2, sliceLen);
            sliceStart  = historyWrite - sliceLen;
            while (sliceStart < 0) sliceStart += historySize;
            sliceRemain = sliceLen * (2 + rng.nextInt (5));
            slicePos    = 0;
            sliceActive = true;
        }

        if (clicksOn && rng.nextFloat() < clickChance)
        {
            clickRemain = (int) (sampleRate * 0.004);
            clickAmp    = 0.25f + rng.nextFloat() * 0.5f;
        }
    }

    inline float process (float dry,
                          float fbLarge, float fbMid, float fbMicro,
                          float largeSamples, float midSamples, float microSamples,
                          float crushAmount) noexcept
    {
        // --- rolling history for the slice engine -----------------------------
        history[(size_t) historyWrite] = dry;
        historyWrite = (historyWrite + 1) % historySize;

        // --- delay network ----------------------------------------------------
        const float tLarge = large.read (largeSamples);
        const float tMid   = mid  .read (midSamples);
        const float tMicro = micro.read (microSamples);

        large.push (softClip (dry + tLarge * (fbLarge * 0.92f)));
        mid  .push (softClip (dry + tMid   * (fbMid   * 0.92f)));
        micro.push (softClip (dry + tMicro * (fbMicro * 0.92f)));

        float x = dry
                + tLarge * fbLarge * 0.80f
                + tMid   * fbMid   * 0.70f
                + tMicro * fbMicro * 0.60f;

        // --- slice / stutter --------------------------------------------------
        if (sliceActive)
        {
            int idx = sliceStart + (slicePos % juce::jmax (1, sliceLen));
            idx %= historySize;
            x = history[(size_t) idx];

            ++slicePos;
            if (--sliceRemain <= 0)
                sliceActive = false;
        }

        // --- bit crush / downsample -------------------------------------------
        if (crushAmount > 0.001f)
        {
            const int factor = 1 + (int) (crushAmount * crushAmount * 42.0f);

            if (--holdCounter <= 0)
            {
                holdValue   = x;
                holdCounter = factor;
            }

            const float bits  = 16.0f - crushAmount * 13.0f;
            const float steps = std::pow (2.0f, bits);
            const float q     = std::round (holdValue * steps) / steps;

            x = x + (q - x) * crushAmount;
        }

        // --- dice gate (gapping / cutting) ------------------------------------
        const float gateTarget = (gateRemain > 0 ? 0.0f : 1.0f);
        if (gateRemain > 0) --gateRemain;
        gateGain += (gateTarget - gateGain) * 0.25f;   // short ramp, still clicky
        x *= gateGain;

        // --- stereo clicks ----------------------------------------------------
        if (clickRemain > 0)
        {
            const float env = (float) clickRemain / (sampleRate * 0.004f);
            x += (rng.nextFloat() * 2.0f - 1.0f) * clickAmp * env * env;
            --clickRemain;
        }

        return flush (x);
    }

private:
    static inline float softClip (float v) noexcept
    {
        return std::tanh (juce::jlimit (-8.0f, 8.0f, v));
    }

    // The original patch carried a "Denormal Cleaner" module. Same idea here.
    static inline float flush (float v) noexcept
    {
        if (! std::isfinite (v)) return 0.0f;
        if (std::abs (v) < 1.0e-20f) return 0.0f;
        return juce::jlimit (-4.0f, 4.0f, v);
    }

    double sampleRate = 44100.0;

    DelayLine large, mid, micro;

    std::vector<float> history;
    int historySize = 0, historyWrite = 0;

    int   gateRemain = 0;
    float gateGain = 1.0f;

    bool  sliceActive = false;
    int   sliceLen = 0, slicePos = 0, sliceRemain = 0, sliceStart = 0;

    int   holdCounter = 0;
    float holdValue = 0.0f;

    int   clickRemain = 0;
    float clickAmp = 0.0f;

    juce::Random rng;
};

//==============================================================================
class GlitchGirlAudioProcessor : public juce::AudioProcessor
{
public:
    GlitchGirlAudioProcessor();
    ~GlitchGirlAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "GlitchGirl NEO"; }
    bool acceptsMidi() const override   { return false; }
    bool producesMidi() const override  { return false; }
    bool isMidiEffect() const override  { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "ALL SYSTEMS GLITCHOMINAL"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

private:
    inline float param (const char* id) const noexcept
    {
        return apvts.getRawParameterValue (id)->load();
    }

    GlitchForm   formOscA, formOscB;
    GlitchChannel chanL, chanR;

    double sampleRate = 44100.0;

    int clockCounter = 0;
    int clockPeriod  = 4410;

    juce::SmoothedValue<float> smoothedMix  { 1.0f };
    juce::SmoothedValue<float> smoothedGain { 1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlitchGirlAudioProcessor)
};
