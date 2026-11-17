#pragma once

#include <JuceHeader.h>
#include <vector>
#include <array>
#include <atomic>
#include <cmath>

//==============================================================================
// Parameter IDs. The visible names are the original GlitchGirl NEO control
// captions, recovered from the 2005 SynthEdit project data. Everything below
// the divider is new in the 2026 rebuild.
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

    // ---- new in the rebuild ------------------------------------------------
    static constexpr const char* tempoSync  = "tempo_sync";
    static constexpr const char* division   = "sync_division";
    static constexpr const char* freeze     = "freeze_hold";
    static constexpr const char* bufferMode = "buffer_mode";
    static constexpr const char* trigSource = "trigger_source";
    static constexpr const char* trigThresh = "trigger_threshold";
    static constexpr const char* sliceSoft  = "slice_edge_softness";
    static constexpr const char* stereoOff  = "stereo_buffer_offset";
    static constexpr const char* limiter    = "output_limiter";
    static constexpr const char* retrig     = "retrig_hold";
    static constexpr const char* retrigLen  = "retrig_length";
    static constexpr const char* retrigBack = "retrig_lookback";
    static constexpr const char* retrigChance = "retrig_chance";
    static constexpr const char* retrigRoll   = "retrig_roll_rate";
    static constexpr const char* retrigCurve  = "retrig_chance_curve";
    static constexpr const char* retrigSnap   = "retrig_grid_snap";
}

//==============================================================================
// Note divisions for tempo sync, in beats (1 beat = quarter note).
//==============================================================================
struct SyncDivision
{
    const char* name;
    double beats;
};

static const SyncDivision kDivisions[] =
{
    { "1/1",   4.0        },
    { "1/2",   2.0        },
    { "1/4",   1.0        },
    { "1/4T",  2.0 / 3.0  },
    { "1/8",   0.5        },
    { "1/8T",  1.0 / 3.0  },
    { "1/16",  0.25       },
    { "1/16T", 1.0 / 6.0  },
    { "1/32",  0.125      }
};
static constexpr int kNumDivisions = (int) (sizeof (kDivisions) / sizeof (kDivisions[0]));

//==============================================================================
// How slices and the freeze loop are read back out of the capture buffer.
// TapeStop is different: a slice trigger spins the "tape" down to a halt and
// ends in a crushed thump instead of looping.
//==============================================================================
enum BufferMode { bmForward = 0, bmReverse, bmPingPong, bmTapeStop, bmNumModes };

//==============================================================================
// What fires the glitch events: the tempo/free-running clock, hits in the
// incoming audio, or both.
//==============================================================================
enum TriggerSource { tsClock = 0, tsTransient, tsBoth, tsNumSources };

//==============================================================================
// Glitch form oscillator - stands in for the EVM LFO that drove the original's
// glitch character. "Sweeping, popping, random... whatever you want."
//==============================================================================
class GlitchForm
{
public:
    enum Form { Sweep = 0, Pop, Random, Stair, Pulse, Chaos, numForms };

    void prepare (double sr)
    {
        sampleRate = sr;
        phase = 0.0; held = 0.0f; smoothed = 0.0f; lastShifted = 0.0f;
        rng.setSeedRandomly();
    }

    void setRateHz (float hz) noexcept
    {
        increment = (double) juce::jmax (0.0f, hz) / sampleRate;
    }

    float next (int form, float offsetPhase) noexcept
    {
        phase += increment;
        if (phase >= 1.0)
            phase -= std::floor (phase);

        double shifted = phase + (double) offsetPhase;
        shifted -= std::floor (shifted);
        const float p = (float) shifted;

        const bool wrapped = (p < lastShifted);
        lastShifted = p;

        float v = 0.0f;
        switch (form)
        {
            case Sweep:  v = 1.0f - std::abs (2.0f * p - 1.0f);          break;
            case Pop:    v = std::exp (-7.0f * p);                       break;
            case Random: if (wrapped) held = rng.nextFloat(); v = held;  break;
            case Stair:  v = std::floor (p * 8.0f) / 7.0f;               break;
            case Pulse:  v = (p < 0.5f ? 1.0f : 0.0f);                   break;
            case Chaos:
                if (wrapped) held = rng.nextFloat();
                smoothed += (held - smoothed) * 0.0015f;
                v = smoothed;
                break;
            default: break;
        }
        return juce::jlimit (0.0f, 1.0f, v);
    }

private:
    double sampleRate = 44100.0, phase = 0.0, increment = 0.0;
    float  lastShifted = 0.0f, held = 0.0f, smoothed = 0.0f;
    juce::Random rng;
};

//==============================================================================
// Finds hits in the incoming audio. A fast envelope is compared with a slow one,
// so it reacts to a rise in level (a drum hit) rather than to loudness itself,
// and keeps working on dense, already-loud material. It re-arms once the hit has
// died back, and a short hold-off stops one hit from firing twice.
//==============================================================================
class TransientDetector
{
public:
    void prepare (double sr)
    {
        auto coeff = [sr] (double seconds) { return (float) (1.0 - std::exp (-1.0 / (seconds * sr))); };
        fastAttack  = coeff (0.0003);  fastRelease = coeff (0.025);
        slowAttack  = coeff (0.020);   slowRelease = coeff (0.150);
        holdoffLen  = juce::jmax (1, (int) (0.07 * sr));
        reset();
    }

    void reset() noexcept { fast = slow = 0.0f; holdoff = 0; armed = true; }

    // level: the absolute input level. ratio: how far the fast envelope must
    // jump over the slow one to count as a hit (bigger = only the big hits).
    bool process (float level, float ratio) noexcept
    {
        fast += (level - fast) * (level > fast ? fastAttack : fastRelease);
        slow += (level - slow) * (level > slow ? slowAttack : slowRelease);

        if (holdoff > 0) --holdoff;
        if (! armed && fast < slow * (1.0f + (ratio - 1.0f) * 0.5f)) armed = true;

        if (armed && holdoff == 0 && fast > 0.02f && fast > slow * ratio)
        {
            holdoff = holdoffLen;
            armed = false;
            return true;
        }
        return false;
    }

private:
    float fastAttack = 0.1f, fastRelease = 0.001f, slowAttack = 0.001f, slowRelease = 0.0001f;
    float fast = 0.0f, slow = 0.0f;
    int   holdoffLen = 1, holdoff = 0;
    bool  armed = true;
};

//==============================================================================
// Output safety: a zero-latency limiter followed by a soft clipper, held at
// -0.5 dBFS. Below that it does nothing at all - the signal passes untouched.
// The limiter pulls the gain down fast when a peak crosses the ceiling and lets
// it back up over ~60 ms; the clipper rounds off whatever slips through in the
// first fraction of a millisecond. No lookahead, so no latency to report.
//==============================================================================
class OutputLimiter
{
public:
    void prepare (double sr)
    {
        attack  = (float) (1.0 - std::exp (-1.0 / (0.0002 * sr)));
        release = (float) (1.0 - std::exp (-1.0 / (0.060  * sr)));
        reset();
    }

    void reset() noexcept { gain = 1.0f; }

    inline void process (float& l, float& r) noexcept
    {
        const float peak   = juce::jmax (std::abs (l), std::abs (r));
        const float target = (peak > ceiling ? ceiling / peak : 1.0f);
        gain += (target - gain) * (target < gain ? attack : release);

        l = clip (l * gain);
        r = clip (r * gain);
    }

private:
    static constexpr float ceiling = 0.944f;           // -0.5 dBFS
    static constexpr float knee    = ceiling * 0.9f;   // the clipper only acts above this

    static inline float clip (float x) noexcept
    {
        const float a = std::abs (x);
        if (a <= knee) return x;

        const float y = knee + (ceiling - knee) * std::tanh ((a - knee) / (ceiling - knee));
        return x < 0.0f ? -y : y;
    }

    float attack = 0.2f, release = 0.0003f, gain = 1.0f;
};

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
// One channel of destruction.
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

        freezeBuf.assign ((size_t) (sr * 0.5), 0.0f);

        // Retrig keeps 64 sixteenth-note steps (4 bars) of audio, down to 40 BPM.
        longSize  = (int) (sr * 25.0);
        longHist.assign ((size_t) longSize, 0.0f);
        longWrite = 0;
        rtBuf.assign ((size_t) (sr * 6.5), 0.0f);
        rtLen = rtPos = rtTail = rtFade = rtFadeLeft = rtAutoRemain = 0; rtActive = rtStarting = rtManual = false;
        freezeLen = 0; freezePos = 0; frozen = false;

        gateRemain = 0; gateGain = 1.0f;
        sliceActive = false; sliceRemain = slicePos = sliceLen = sliceStart = 0;
        holdCounter = 0; holdValue = 0.0f;
        clickRemain = 0; clickAmp = 0.0f;
        resetTape();
        rng.setSeedRandomly();
    }

    void reset()
    {
        large.reset(); mid.reset(); micro.reset();
        std::fill (history.begin(), history.end(), 0.0f);
        std::fill (longHist.begin(), longHist.end(), 0.0f);
        longWrite = 0; rtActive = false; rtTail = 0; rtManual = false; rtAutoRemain = 0;
        historyWrite = 0; gateRemain = 0; sliceActive = false;
        clickRemain = 0; gateGain = 1.0f; frozen = false;
        resetTape();
    }

    // Returns true if an audible glitch event fired (used to flash the GUI).
    bool onTick (float dicePoint, float slicePoint, int tickSamples,
                 bool clicksOn, float clickChance) noexcept
    {
        bool fired = false;

        if (dicePoint > 0.0f && rng.nextFloat() < dicePoint)
        {
            triggerDice (tickSamples);
            fired = true;
        }

        if (slicePoint > 0.0f && rng.nextFloat() < slicePoint)
        {
            triggerSlice();
            fired = true;
        }

        if (clicksOn && rng.nextFloat() < clickChance)
        {
            clickRemain = (int) (sampleRate * 0.004);
            clickAmp    = 0.25f + rng.nextFloat() * 0.5f;
            fired = true;
        }

        return fired;
    }

    void triggerDice (int tickSamples) noexcept
    {
        gateRemain = juce::jmax (16, (int) (tickSamples * (0.15f + rng.nextFloat() * 0.85f)));
    }

    // 0 = hard edges exactly as the original slicer had them (clicks and all),
    // 1 = full ~2.5 ms crossfades at the slice start, loop wraps and end.
    void setSliceSoftness (float amount) noexcept
    {
        sliceSoftness = juce::jlimit (0.0f, 1.0f, amount);
    }

    // How far back (in samples) this channel's slices and freeze loop are taken
    // from the capture buffer. Different values on left and right widen the image.
    void setBufferOffset (int samples) noexcept
    {
        bufferOffset = juce::jlimit (0, (int) (sampleRate * 0.3), samples);
    }

    void setBufferMode (int mode) noexcept
    {
        bufferMode = juce::jlimit (0, (int) bmNumModes - 1, mode);
    }

    void triggerSlice() noexcept
    {
        if (bufferMode == bmTapeStop) { startTapeStop(); return; }

        sliceLen    = (int) (sampleRate * (0.012f + rng.nextFloat() * 0.13f));
        sliceLen    = juce::jlimit (32, historySize / 2, sliceLen);
        sliceStart  = historyWrite - sliceLen - bufferOffset;
        while (sliceStart < 0) sliceStart += historySize;
        sliceRemain = sliceLen * (2 + rng.nextInt (5));
        sliceFade   = juce::jmin ((int) (sampleRate * 0.0025 * (double) sliceSoftness + 0.5), sliceLen / 4);
        slicePos    = 0;

        // A new slice landing on one that is still playing fades from where the old
        // one was, instead of jumping.
        carryActive = sliceActive;
        carryValue  = lastSliceOut;

        sliceActive = true;
    }

    // Retrig: while held, loops the last `steps` sixteenth-note steps, optionally taken
    // from further back (up to 4 bars of history in total). Grabbed on press.
    void setRetrig (bool on, int stepSamples, int steps, int lookBackSteps) noexcept
    {
        if (on && ! rtManual)
        {
            rtManual = true;
            rtAutoRemain = 0;                       // a held retrig takes over from a random one
            if (! rtActive) engageRetrig (stepSamples, steps, lookBackSteps);
        }
        else if (! on && rtManual)
        {
            rtManual = false;
            if (rtActive && rtAutoRemain <= 0) releaseRetrig();
        }
    }

    // A random retrig: loops `steps` steps for `repeats` passes, then lets go by itself.
    void autoRetrig (int stepSamples, int steps, int lookBackSteps, int repeats) noexcept
    {
        if (rtActive || rtTail > 0 || frozen) return;
        engageRetrig (stepSamples, steps, lookBackSteps);
        rtAutoRemain = rtLen * juce::jmax (1, repeats);
    }

    bool retrigBusy() const noexcept { return rtActive || rtTail > 0; }

    // Freeze latches the most recent slice of audio and loops it until released.
    void setFreeze (bool shouldFreeze) noexcept
    {
        if (shouldFreeze && ! frozen)
        {
            resetTape();
            freezeLen = juce::jlimit (64, (int) freezeBuf.size(),
                                      (int) (sampleRate * 0.09));
            int start = historyWrite - freezeLen - bufferOffset;
            while (start < 0) start += historySize;
            for (int i = 0; i < freezeLen; ++i)
                freezeBuf[(size_t) i] = history[(size_t) ((start + i) % historySize)];
            freezePos = 0;
            frozen = true;
        }
        else if (! shouldFreeze)
        {
            frozen = false;
        }
    }

    void engageRetrig (int stepSamples, int steps, int lookBackSteps) noexcept
    {
        resetTape();
        sliceActive = false; carryActive = false;

        stepSamples = juce::jmax (8, stepSamples);
        rtLen = juce::jlimit (64, (int) rtBuf.size() - 1, steps * stepSamples);

        int start = longWrite - (lookBackSteps + steps) * stepSamples - bufferOffset;
        start %= longSize; if (start < 0) start += longSize;
        for (int i = 0; i < rtLen; ++i)
            rtBuf[(size_t) i] = longHist[(size_t) ((start + i) % longSize)];

        rtFade     = juce::jmin ((int) (sampleRate * 0.0025 * (double) sliceSoftness + 0.5), rtLen / 4);
        rtFadeLeft = 0;
        rtPos      = 0;
        rtTail     = 0;
        rtStarting = true;
        rtActive   = true;
    }

    void releaseRetrig() noexcept
    {
        rtActive = false;
        rtTail   = rtFade;
    }

    inline float process (float dry,
                          float fbLarge, float fbMid, float fbMicro,
                          float largeSamples, float midSamples, float microSamples,
                          float crushAmount) noexcept
    {
        history[(size_t) historyWrite] = dry;
        historyWrite = (historyWrite + 1) % historySize;
        longHist[(size_t) longWrite] = dry;
        longWrite = (longWrite + 1) % longSize;

        // ---- freeze short-circuits the whole chain --------------------------
        if (frozen && freezeLen > 0)
        {
            const int span = (bufferMode == bmPingPong ? freezeLen * 2 : freezeLen);
            freezePos %= span;

            int fi = freezePos;
            if (bufferMode == bmReverse)
                fi = freezeLen - 1 - freezePos;
            else if (bufferMode == bmPingPong)
                fi = (freezePos < freezeLen ? freezePos : span - 1 - freezePos);

            const float f = freezeBuf[(size_t) fi];
            freezePos = (freezePos + 1) % span;
            return flush (f);
        }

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

        if (sliceActive)
        {
            const int len = juce::jmax (1, sliceLen);
            const int pos = slicePos % len;
            int off = pos;

            if (bufferMode == bmReverse)
                off = len - 1 - pos;
            else if (bufferMode == bmPingPong)
            {
                const int q = slicePos % (len * 2);
                off = (q < len ? q : len * 2 - 1 - q);
            }

            auto at = [this] (int i) noexcept
            {
                return history[(size_t) (((i % historySize) + historySize) % historySize)];
            };

            float s = at (sliceStart + off);

            // Loop seam: over the last few samples of each pass, blend toward the audio
            // that would come next in the same direction, so the wrap lands without a
            // click. Forward blends toward what sits just before the slice; reverse
            // (reading downward) toward what was recorded just after it. Ping-pong turns
            // around smoothly on its own and needs nothing.
            if (bufferMode == bmReverse)
            {
                if (off < sliceFade)
                    s += (at (sliceStart + len + off) - s) * ((float) (sliceFade - off) / (float) sliceFade);
            }
            else if (bufferMode != bmPingPong)
            {
                if (pos >= len - sliceFade)
                    s += (at (sliceStart - (len - pos)) - s)
                         * ((float) (pos - (len - sliceFade) + 1) / (float) sliceFade);
            }

            // Slice edges: fade in from the live signal, fade back out at the end.
            float w = 1.0f;
            if (slicePos < sliceFade)
                w = (float) (slicePos + 1) / (float) (sliceFade + 1);
            if (sliceRemain <= sliceFade)
                w = juce::jmin (w, (float) sliceRemain / (float) (sliceFade + 1));

            if (slicePos >= sliceFade) carryActive = false;
            const float base = (carryActive ? carryValue : x);
            x = base + (s - base) * w;
            lastSliceOut = x;
            ++slicePos;
            if (--sliceRemain <= 0) sliceActive = false;
        }

        // ---- retrig loop: replaces the signal while held ---------------------
        if (rtActive || rtTail > 0)
        {
            const int span = (bufferMode == bmPingPong ? rtLen * 2 : rtLen);
            rtPos %= span;

            int ri = rtPos;
            if (bufferMode == bmReverse)
                ri = rtLen - 1 - rtPos;
            else if (bufferMode == bmPingPong)
                ri = (rtPos < rtLen ? rtPos : span - 1 - rtPos);

            float s = rtBuf[(size_t) ri];

            if (rtStarting) { rtCarry = x; rtFadeLeft = rtFade; rtStarting = false; }
            if (rtFadeLeft > 0)
            {
                s += (rtCarry - s) * ((float) rtFadeLeft / (float) (rtFade + 1));
                --rtFadeLeft;
            }
            rtLast = s;

            if (++rtPos >= span)
            {
                rtPos = 0;
                if (bufferMode != bmPingPong && rtFade > 0) { rtCarry = rtLast; rtFadeLeft = rtFade; }
            }

            if (rtActive && rtAutoRemain > 0 && --rtAutoRemain == 0 && ! rtManual)
                releaseRetrig();

            if (rtActive) x = s;
            else { x += (s - x) * ((float) rtTail / (float) (rtFade + 1)); --rtTail; }
        }

        // ---- tape stop: the read head starts on the live signal and slows to
        // a halt, dimming as the "motor" dies, then the crash lands -----------
        if (tapeActive)
        {
            const double t    = (double) tapeElapsed / (double) tapeTotal;
            const double rate = std::pow (1.0 - t, 1.5);

            int i0 = (int) tapeRead;
            const float fr = (float) (tapeRead - (double) i0);
            i0 = ((i0 % historySize) + historySize) % historySize;
            const int i1 = (i0 + 1) % historySize;
            const float s = history[(size_t) i0] + fr * (history[(size_t) i1] - history[(size_t) i0]);

            tapePeak = juce::jmax (tapePeak, std::abs (s));
            x = s * (float) std::sqrt (rate);

            tapeRead += rate;
            if (tapeRead >= (double) historySize) tapeRead -= (double) historySize;
            if (++tapeElapsed >= tapeTotal) { tapeActive = false; startCrash(); }
        }
        else if (crashRemain > 0)
        {
            x = 0.0f;   // dead air under the thump
        }

        if (resumeRamp > 0)
        {
            x *= 1.0f - (float) resumeRamp / (float) resumeTotal;
            --resumeRamp;
        }

        if (crushAmount > 0.001f)
        {
            const int factor = 1 + (int) (crushAmount * crushAmount * 42.0f);
            if (--holdCounter <= 0) { holdValue = x; holdCounter = factor; }
            const float bits  = 16.0f - crushAmount * 13.0f;
            const float steps = std::pow (2.0f, bits);
            const float q     = std::round (holdValue * steps) / steps;
            x = x + (q - x) * crushAmount;
        }

        const float gateTarget = (gateRemain > 0 ? 0.0f : 1.0f);
        if (gateRemain > 0) --gateRemain;
        gateGain += (gateTarget - gateGain) * 0.25f;
        x *= gateGain;

        if (crashRemain > 0)
        {
            const double t = (double) (crashLen - crashRemain) / sampleRate;
            const double f = 42.0 + 110.0 * std::exp (-34.0 * t);
            crashPhase += f / sampleRate;
            if (crashPhase >= 1.0) crashPhase -= 1.0;

            const float env = (float) juce::jmin (1.0, t / 0.0008) * (float) std::exp (-15.0 * t);
            float th = (float) std::sin (crashPhase * juce::MathConstants<double>::twoPi) * env;
            th += (rng.nextFloat() * 2.0f - 1.0f) * 0.7f * (float) std::exp (-420.0 * t);

            // crushed: sample-and-hold every 3rd sample, 5 bit
            if (--crashHold <= 0) { crashHeld = th; crashHold = 3; }
            x += std::round (crashHeld * 32.0f) / 32.0f * crashAmp * 0.6f;

            if (--crashRemain <= 0)
            {
                resumeTotal = juce::jmax (1, (int) (sampleRate * 0.006));
                resumeRamp  = resumeTotal;
            }
        }

        if (clickRemain > 0)
        {
            const float env = (float) clickRemain / (float) (sampleRate * 0.004);
            x += (rng.nextFloat() * 2.0f - 1.0f) * clickAmp * env * env;
            --clickRemain;
        }

        return flush (x);
    }

private:
    void resetTape() noexcept
    {
        tapeActive = false; tapeRead = 0.0; tapeTotal = 1; tapeElapsed = 0; tapePeak = 0.0f;
        crashLen = 0; crashRemain = 0; crashHold = 0; crashAmp = 0.0f; crashHeld = 0.0f;
        crashPhase = 0.0; resumeRamp = 0; resumeTotal = 1;
    }

    void startTapeStop() noexcept
    {
        if (tapeActive || crashRemain > 0)
            return;

        tapeTotal   = juce::jmax (256, (int) (sampleRate * (0.18 + 0.45 * (double) rng.nextFloat())));
        tapeElapsed = 0;
        tapeRead    = (double) ((historyWrite - 1 + historySize) % historySize);
        tapePeak    = 0.0f;
        tapeActive  = true;
    }

    void startCrash() noexcept
    {
        crashLen    = (int) (sampleRate * 0.17);
        crashRemain = crashLen;
        crashAmp    = juce::jlimit (0.3f, 0.9f, 0.3f + tapePeak * 0.8f);
        crashPhase  = 0.0;
        crashHold   = 0;
        crashHeld   = 0.0f;
    }

    static inline float softClip (float v) noexcept
    {
        return std::tanh (juce::jlimit (-8.0f, 8.0f, v));
    }

    // The original patch carried a "Denormal Cleaner" module. Same idea.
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

    std::vector<float> longHist, rtBuf;
    int   longSize = 0, longWrite = 0;
    int   rtLen = 0, rtPos = 0, rtTail = 0, rtFade = 0, rtFadeLeft = 0;
    bool  rtActive = false, rtStarting = false, rtManual = false;
    int   rtAutoRemain = 0;
    float rtCarry = 0.0f, rtLast = 0.0f;

    std::vector<float> freezeBuf;
    int  freezeLen = 0, freezePos = 0;
    bool frozen = false;

    int   gateRemain = 0;
    float gateGain = 1.0f;

    bool  sliceActive = false;
    int   sliceLen = 0, slicePos = 0, sliceRemain = 0, sliceStart = 0, sliceFade = 0;
    float sliceSoftness = 0.0f;
    int   bufferOffset = 0;
    bool  carryActive = false;
    float carryValue = 0.0f, lastSliceOut = 0.0f;

    int   holdCounter = 0;
    float holdValue = 0.0f;

    int   clickRemain = 0;
    float clickAmp = 0.0f;

    int    bufferMode = bmForward;
    bool   tapeActive = false;
    double tapeRead = 0.0;
    int    tapeTotal = 1, tapeElapsed = 0;
    float  tapePeak = 0.0f;
    int    crashLen = 0, crashRemain = 0, crashHold = 0;
    float  crashAmp = 0.0f, crashHeld = 0.0f;
    double crashPhase = 0.0;
    int    resumeRamp = 0, resumeTotal = 1;

    juce::Random rng;
};

//==============================================================================
struct GGPreset
{
    juce::String name;
    std::vector<std::pair<juce::String, float>> values;   // paramID -> normalised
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

    const juce::String getName() const override { return "GlitchGirl Neo X"; }
    bool acceptsMidi() const override   { return true; }
    bool producesMidi() const override  { return false; }
    bool isMidiEffect() const override  { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    //==========================================================================
    // Preset bank - names recovered from the 2005 project data.
    //==========================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

    //==========================================================================
    // Read by the editor for the reactive visuals. Written on the audio thread,
    // read on the message thread - approximate values are fine here.
    //==========================================================================
    std::atomic<float>    uiLevel      { 0.0f };   // smoothed output level, 0..1
    std::atomic<uint32_t> uiGlitchHits { 0 };      // increments on every glitch event
    std::atomic<float>    uiCrush      { 0.0f };   // current crush amount, 0..1

    static constexpr int scopeSize = 512;
    std::array<float, scopeSize> scopeBuf {};
    std::atomic<int> scopeWrite { 0 };

private:
    inline float param (const char* id) const noexcept
    {
        return apvts.getRawParameterValue (id)->load();
    }

    void buildPresets();

    GlitchForm    formOscA, formOscB;
    TransientDetector detector;
    OutputLimiter     outLimiter;
    GlitchChannel chanL, chanR;

    double sampleRate = 44100.0;
    int    clockCounter = 0;
    int    clockPeriod  = 4410;

    // MIDI-triggered state
    bool midiFreezeHeld = false;
    bool midiRetrigHeld = false;
    juce::Random rtRng;
    bool rtWasBusy = false, rtAutoBurst = false;
    int  rtRestRemain = 0, rtRollPhase = 0;
    bool rtRollOpen = true, rtQuantHold = false;
    long long rtLastStep = -1;

    int scopeDecim = 0;
    float levelFollower = 0.0f;

    std::vector<GGPreset> presets;
    int currentProgram = 0;

    juce::SmoothedValue<float> smoothedMix  { 1.0f };
    juce::SmoothedValue<float> smoothedGain { 1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlitchGirlAudioProcessor)
};
