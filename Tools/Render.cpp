// Renders demo audio through the built VST3 so the result can be auditioned
// without installing anything.

#include <JuceHeader.h>
#include <iostream>
#include <map>

namespace
{
    constexpr double sr        = 44100.0;
    constexpr int    blockSize = 512;
    constexpr double bpm       = 120.0;

    // Two bars at 120bpm = 4 seconds.
    constexpr double loopSeconds = 4.0;

    //==========================================================================
    // A small synthesized loop: kick, hats, snare and a sustained saw chord.
    // Transients plus sustain gives the glitch engine something to chew on.
    //==========================================================================
    void renderSource (juce::AudioBuffer<float>& buf)
    {
        const int total = (int) (sr * loopSeconds);
        buf.setSize (2, total);
        buf.clear();

        juce::Random rng (1225);
        const double beat = 60.0 / bpm;              // 0.5s
        const double step = beat / 4.0;              // 16th = 0.125s

        auto addNoise = [&] (double atSec, double lenSec, float amp, float decay)
        {
            const int start = (int) (atSec * sr);
            const int len   = (int) (lenSec * sr);
            for (int n = 0; n < len && start + n < total; ++n)
            {
                const float env = std::exp (-decay * (float) n / (float) sr);
                const float v   = (rng.nextFloat() * 2.0f - 1.0f) * amp * env;
                buf.addSample (0, start + n, v);
                buf.addSample (1, start + n, v * 0.92f);
            }
        };

        auto addKick = [&] (double atSec)
        {
            const int start = (int) (atSec * sr);
            const int len   = (int) (0.28 * sr);
            double ph = 0.0;
            for (int n = 0; n < len && start + n < total; ++n)
            {
                const float t    = (float) n / (float) sr;
                const float env  = std::exp (-16.0f * t);
                const double f   = 110.0 * std::exp (-26.0 * t) + 44.0;
                ph += f / sr * juce::MathConstants<double>::twoPi;
                const float v = (float) std::sin (ph) * env * 0.85f;
                buf.addSample (0, start + n, v);
                buf.addSample (1, start + n, v);
            }
        };

        // drums: kick on 1 and 3, snare on 2 and 4, hats on 8ths
        for (int bar = 0; bar < 2; ++bar)
        {
            const double b0 = bar * beat * 4.0;
            addKick (b0 + beat * 0.0);
            addKick (b0 + beat * 2.0);
            addKick (b0 + beat * 2.75);
            addNoise (b0 + beat * 1.0, 0.16, 0.42f, 26.0f);   // snare
            addNoise (b0 + beat * 3.0, 0.16, 0.42f, 26.0f);
            for (int s = 0; s < 8; ++s)
                addNoise (b0 + step * 2.0 * s, 0.045, 0.14f, 90.0f);  // hats
        }

        // sustained minor chord (A C E), detuned saws
        const double freqs[] = { 110.0, 130.81, 164.81, 220.0 };
        for (double f : freqs)
        {
            double ph = 0.0;
            for (int n = 0; n < total; ++n)
            {
                ph += f / sr;
                if (ph >= 1.0) ph -= 1.0;
                const float saw = (float) (2.0 * ph - 1.0);
                // gentle fade in/out so the loop doesn't click
                const float t   = (float) n / (float) total;
                const float env = std::sin (t * juce::MathConstants<float>::pi);
                const float v   = saw * 0.085f * env;
                buf.addSample (0, n, v);
                buf.addSample (1, n, v * 0.9f);
            }
        }

        // headroom
        buf.applyGain (0.72f);
    }

    void writeWav (const juce::File& f, const juce::AudioBuffer<float>& buf)
    {
        f.deleteFile();
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
        if (os == nullptr) { std::cerr << "cannot open " << f.getFullPathName() << std::endl; return; }

        std::unique_ptr<juce::AudioFormatWriter> w (
            fmt.createWriterFor (os.release(), sr, (unsigned) buf.getNumChannels(), 24, {}, 0));
        if (w == nullptr) { std::cerr << "no writer" << std::endl; return; }

        w->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
    }
}

//==============================================================================
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    if (argc < 3)
    {
        std::cerr << "usage: GGRender <path-to.vst3> <output-dir>" << std::endl;
        return 2;
    }

    const juce::File pluginFile { juce::String (argv[1]) };
    const juce::File outDir     { juce::String (argv[2]) };
    outDir.createDirectory();

    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());

    juce::OwnedArray<juce::PluginDescription> descs;
    fm.getFormat (0)->findAllTypesForFile (descs, pluginFile.getFullPathName());
    if (descs.isEmpty()) { std::cerr << "no plugin found" << std::endl; return 1; }

    juce::AudioBuffer<float> source;
    renderSource (source);
    writeWav (outDir.getChildFile ("00_DRY_source.wav"), source);
    std::cout << "wrote 00_DRY_source.wav" << std::endl;

    // Preset names are the originals, recovered from the 2005 project data.
    using Preset = std::map<juce::String, float>;   // normalised values

    const std::vector<std::pair<juce::String, Preset>> presets
    {
        { "01_COLD_N_STUTTERIN", {
            { "GLITCH FORM SELECTION A", 0.0f },   // SWEEP
            { "GLITCH FORM SELECTION B", 0.4f },   // RANDOM
            { "GLITCH FORM A CYCLING SPEED", 0.30f },
            { "GLITCH FORM B CYCLING SPEED", 0.45f },
            { "GLITCH FORM A & B OFFSET", 0.30f },
            { "L LARGE GLITCH LEVEL", 0.35f }, { "R LARGE GLITCH LEVEL", 0.40f },
            { "L MID GLITCH LEVEL",   0.30f }, { "R MID GLITCH LEVEL",   0.25f },
            { "L MICRO GLITCH LEVEL", 0.10f }, { "R MICRO GLITCH LEVEL", 0.12f },
            { "L DICE POINT",  0.30f }, { "R DICE POINT",  0.26f },
            { "L SLICE POINT", 0.55f }, { "R SLICE POINT", 0.60f },
            { "WET/DRY MIX", 0.85f }, { "OVERALL VOLUME", 0.85f } } },

        { "02_LAZER_GLITCHES", {
            { "GLITCH FORM SELECTION A", 0.8f },   // PULSE
            { "GLITCH FORM SELECTION B", 0.8f },
            { "GLITCH FORM A CYCLING SPEED", 0.62f },
            { "GLITCH FORM B CYCLING SPEED", 0.55f },
            { "GLITCH FORM A & B OFFSET", 0.50f },
            { "L LARGE GLITCH LEVEL", 0.10f }, { "R LARGE GLITCH LEVEL", 0.12f },
            { "L MID GLITCH LEVEL",   0.20f }, { "R MID GLITCH LEVEL",   0.18f },
            { "L MICRO GLITCH LEVEL", 0.80f }, { "R MICRO GLITCH LEVEL", 0.86f },
            { "L DICE POINT",  0.22f }, { "R DICE POINT",  0.18f },
            { "L SLICE POINT", 0.20f }, { "R SLICE POINT", 0.24f },
            { "WET/DRY MIX", 0.90f }, { "OVERALL VOLUME", 0.80f } } },

        { "03_BITSLAPPED", {
            { "GLITCH FORM SELECTION A", 0.2f },   // POP
            { "GLITCH FORM SELECTION B", 1.0f },   // CHAOS
            { "GLITCH FORM A CYCLING SPEED", 0.50f },
            { "GLITCH FORM B CYCLING SPEED", 0.25f },
            { "GLITCH FORM A & B OFFSET", 0.65f },
            { "L LARGE GLITCH LEVEL", 0.20f }, { "R LARGE GLITCH LEVEL", 0.22f },
            { "L MID GLITCH LEVEL",   0.45f }, { "R MID GLITCH LEVEL",   0.40f },
            { "L MICRO GLITCH LEVEL", 0.35f }, { "R MICRO GLITCH LEVEL", 0.30f },
            { "L DICE POINT",  0.55f }, { "R DICE POINT",  0.48f },
            { "L SLICE POINT", 0.35f }, { "R SLICE POINT", 0.40f },
            { "RANDOM STEREO CLICKS ON/OFF", 1.0f },
            { "WET/DRY MIX", 1.0f }, { "OVERALL VOLUME", 0.78f } } },

        { "04_ELASTIK_COPYCATZ", {
            { "GLITCH FORM SELECTION A", 0.0f },   // SWEEP
            { "GLITCH FORM SELECTION B", 0.6f },   // STAIR
            { "GLITCH FORM A CYCLING SPEED", 0.18f },
            { "GLITCH FORM B CYCLING SPEED", 0.30f },
            { "GLITCH FORM A & B OFFSET", 0.40f },
            { "L LARGE GLITCH LEVEL", 0.78f }, { "R LARGE GLITCH LEVEL", 0.84f },
            { "L MID GLITCH LEVEL",   0.50f }, { "R MID GLITCH LEVEL",   0.44f },
            { "L MICRO GLITCH LEVEL", 0.15f }, { "R MICRO GLITCH LEVEL", 0.18f },
            { "L DICE POINT",  0.15f }, { "R DICE POINT",  0.12f },
            { "L SLICE POINT", 0.45f }, { "R SLICE POINT", 0.50f },
            { "WET/DRY MIX", 0.75f }, { "OVERALL VOLUME", 0.82f } } },
    };

    for (const auto& [name, preset] : presets)
    {
        juce::String err;
        auto inst = fm.createPluginInstance (*descs[0], sr, blockSize, err);
        if (inst == nullptr) { std::cerr << "instantiate failed: " << err << std::endl; return 1; }

        inst->setPlayConfigDetails (2, 2, sr, blockSize);
        inst->prepareToPlay (sr, blockSize);

        auto& params = inst->getParameters();

        // everything off/neutral first
        for (auto* p : params)
        {
            const auto n = p->getName (64);
            if (n == "Bypass" || n == "INSTANT BYPASS" || n == "MUTE VOLUME"
                || n == "RANDOM STEREO CLICKS ON/OFF")
                p->setValueNotifyingHost (0.0f);
        }

        for (const auto& [pname, v] : preset)
        {
            bool found = false;
            for (auto* p : params)
                if (p->getName (64) == pname) { p->setValueNotifyingHost (v); found = true; }
            if (! found) std::cerr << "  (!) unknown parameter: " << pname << std::endl;
        }

        std::cout << name << std::endl;
        for (auto* p : params)
        {
            const auto n = p->getName (64);
            if (n.contains ("SELECTION") || n.contains ("SPEED"))
                std::cout << "    " << n << " = " << p->getCurrentValueAsText() << std::endl;
        }

        juce::AudioBuffer<float> out (source);
        juce::MidiBuffer midi;

        // process in blocks
        for (int pos = 0; pos < out.getNumSamples(); pos += blockSize)
        {
            const int len = juce::jmin (blockSize, out.getNumSamples() - pos);
            juce::AudioBuffer<float> sub (out.getArrayOfWritePointers(), 2, pos, len);
            inst->processBlock (sub, midi);
        }

        // report level, then normalise lightly so clips are comparable by ear
        float peak = 0.0f;
        for (int ch = 0; ch < out.getNumChannels(); ++ch)
            peak = juce::jmax (peak, out.getMagnitude (ch, 0, out.getNumSamples()));

        std::cout << "    peak " << peak << std::endl;
        if (peak > 0.0001f && peak > 0.95f)
            out.applyGain (0.95f / peak);

        writeWav (outDir.getChildFile (name + ".wav"), out);
        std::cout << "    wrote " << name << ".wav" << std::endl;

        inst->releaseResources();
    }

    std::cout << "done" << std::endl;
    return 0;
}
