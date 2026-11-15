// Headless end-to-end check: load the built VST3, hammer it with audio and
// random parameter states, and verify it never emits NaN/Inf or runaway gain.

#include <JuceHeader.h>
#include <iostream>
#include <iomanip>

namespace
{
    int failures = 0;

    void check (bool ok, const juce::String& what)
    {
        std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << std::endl;
        if (! ok) ++failures;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    if (argc < 2)
    {
        std::cerr << "usage: GGValidate <path-to.vst3>" << std::endl;
        return 2;
    }

    const juce::File pluginFile { juce::String (argv[1]) };
    std::cout << "Validating: " << pluginFile.getFullPathName() << std::endl;

    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());

    auto& vst3 = *fm.getFormat (0);
    juce::OwnedArray<juce::PluginDescription> descs;
    vst3.findAllTypesForFile (descs, pluginFile.getFullPathName());

    check (! descs.isEmpty(), "plugin advertises at least one type");
    if (descs.isEmpty())
        return 1;

    for (auto* d : descs)
        std::cout << "  found: " << d->name << "  (" << d->manufacturerName
                  << ", " << d->category << ", "
                  << d->numInputChannels << " in / " << d->numOutputChannels << " out)"
                  << std::endl;

    const double sr = 48000.0;
    const int    blockSize = 512;

    juce::String err;
    auto instance = fm.createPluginInstance (*descs[0], sr, blockSize, err);

    check (instance != nullptr, "instantiates (" + (err.isEmpty() ? juce::String ("no error") : err) + ")");
    if (instance == nullptr)
        return 1;

    auto& params = instance->getParameters();
    std::cout << "  parameter count: " << params.size() << std::endl;

    // The 20 original control captions must all survive the port.
    const juce::StringArray expected {
        "GLITCH FORM SELECTION A", "GLITCH FORM SELECTION B",
        "GLITCH FORM A CYCLING SPEED", "GLITCH FORM B CYCLING SPEED",
        "GLITCH FORM A & B OFFSET", "WET/DRY MIX", "INSTANT BYPASS",
        "L LARGE GLITCH LEVEL", "R LARGE GLITCH LEVEL",
        "L MID GLITCH LEVEL", "R MID GLITCH LEVEL",
        "L MICRO GLITCH LEVEL", "R MICRO GLITCH LEVEL",
        "L DICE POINT", "R DICE POINT", "L SLICE POINT", "R SLICE POINT",
        "RANDOM STEREO CLICKS ON/OFF", "OVERALL VOLUME", "MUTE VOLUME" };

    juce::StringArray actual;
    for (auto* p : params)
        actual.add (p->getName (64));

    std::cout << "  parameters: " << actual.joinIntoString (" | ") << std::endl;

    // The VST3 wrapper adds its own host-level bypass on top of ours. It must
    // be held OFF or every measurement below is measuring a passthrough.
    auto* hostBypass = instance->getBypassParameter();
    if (hostBypass == nullptr)
        for (auto* p : params)
            if (p->getName (64) == "Bypass")      // the wrapper's own, not "INSTANT BYPASS"
                hostBypass = p;

    if (hostBypass != nullptr)
    {
        std::cout << "  host bypass parameter: \"" << hostBypass->getName (64)
                  << "\" (held off during tests)" << std::endl;
        hostBypass->setValueNotifyingHost (0.0f);
    }

    int missing = 0;
    for (const auto& e : expected)
        if (! actual.contains (e))
        {
            std::cout << "    missing parameter: " << e << std::endl;
            ++missing;
        }
    check (missing == 0, "all 20 original control names present");

    instance->setPlayConfigDetails (2, 2, sr, blockSize);
    instance->prepareToPlay (sr, blockSize);

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    juce::Random rng (20051225);

    double phase = 0.0;
    const double inc = 220.0 / sr * juce::MathConstants<double>::twoPi;

    float peak = 0.0f;
    double energy = 0.0;
    bool sawNonFinite = false;
    long long samplesSeen = 0;

    // 400 blocks ~= 4.3 seconds, re-randomising every parameter every 20 blocks
    // so extreme combinations (full feedback + full dice + full slice) get hit.
    for (int block = 0; block < 400; ++block)
    {
        if (block % 20 == 0)
            for (auto* p : params)
                if (p != hostBypass)
                    p->setValueNotifyingHost (rng.nextFloat());

        // Deliberately brutal at block 200: everything pinned to maximum.
        if (block == 200)
            for (auto* p : params)
                if (p != hostBypass
                    && p->getName (64) != "MUTE VOLUME"
                    && p->getName (64) != "INSTANT BYPASS")
                    p->setValueNotifyingHost (1.0f);

        for (int n = 0; n < blockSize; ++n)
        {
            const auto s = (float) std::sin (phase) * 0.5f
                         + (rng.nextFloat() - 0.5f) * 0.1f;
            phase += inc;
            buffer.setSample (0, n, s);
            buffer.setSample (1, n, s * 0.8f);
        }

        instance->processBlock (buffer, midi);

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            const auto* d = buffer.getReadPointer (ch);
            for (int n = 0; n < blockSize; ++n)
            {
                const float v = d[n];
                if (! std::isfinite (v)) sawNonFinite = true;
                peak = juce::jmax (peak, std::abs (v));
                energy += (double) v * v;
                ++samplesSeen;
            }
        }
    }

    const double rms = std::sqrt (energy / (double) juce::jmax (1LL, samplesSeen));

    std::cout << std::fixed << std::setprecision (4)
              << "  peak: " << peak << "   rms: " << rms << std::endl;

    check (! sawNonFinite, "no NaN or Inf across 400 blocks of random+extreme states");
    check (peak <= 2.001f,  "output stays within the +/-2.0 safety clamp");
    check (rms > 1.0e-5,    "plugin actually produces signal");

    // Bypass must hand back the dry signal untouched.
    for (auto* p : params)
    {
        const auto n = p->getName (64);
        if (n == "INSTANT BYPASS") p->setValueNotifyingHost (1.0f);
        else if (n == "MUTE VOLUME") p->setValueNotifyingHost (0.0f);
    }

    juce::AudioBuffer<float> dry (2, blockSize), through (2, blockSize);
    for (int n = 0; n < blockSize; ++n)
    {
        const float s = (float) std::sin (phase); phase += inc;
        dry.setSample (0, n, s); dry.setSample (1, n, s);
        through.setSample (0, n, s); through.setSample (1, n, s);
    }
    instance->processBlock (through, midi);

    float maxDiff = 0.0f;
    for (int n = 0; n < blockSize; ++n)
        maxDiff = juce::jmax (maxDiff,
                              std::abs (through.getSample (0, n) - dry.getSample (0, n)));

    check (maxDiff < 1.0e-6f, "INSTANT BYPASS passes the dry signal bit-for-bit");

    // ---- the wet path must genuinely mangle the signal ----------------------
    // (a plugin that quietly passes audio through would sail past every check
    //  above, so measure how far the wet output departs from the dry input)
    auto setParam = [&params] (const juce::String& name, float v)
    {
        for (auto* p : params)
            if (p->getName (64) == name)
                p->setValueNotifyingHost (v);
    };

    setParam ("INSTANT BYPASS", 0.0f);
    setParam ("MUTE VOLUME",    0.0f);
    setParam ("FREEZE HOLD",    0.0f);   // left on, this test measures frozen silence
    setParam ("TEMPO SYNC",     0.0f);   // free-running, so the clock is deterministic here
    setParam ("WET/DRY MIX",    1.0f);
    setParam ("OVERALL VOLUME", 1.0f);
    setParam ("L LARGE GLITCH LEVEL", 0.6f);
    setParam ("R LARGE GLITCH LEVEL", 0.6f);
    setParam ("L MID GLITCH LEVEL",   0.5f);
    setParam ("R MID GLITCH LEVEL",   0.5f);
    setParam ("L MICRO GLITCH LEVEL", 0.4f);
    setParam ("R MICRO GLITCH LEVEL", 0.4f);
    setParam ("L DICE POINT",  0.6f);
    setParam ("R DICE POINT",  0.6f);
    setParam ("L SLICE POINT", 0.6f);
    setParam ("R SLICE POINT", 0.6f);

    instance->reset();

    double dryEnergy = 0.0, diffEnergy = 0.0, wetEnergy = 0.0;
    int    gatedSamples = 0, totalWet = 0;

    for (int block = 0; block < 120; ++block)
    {
        juce::AudioBuffer<float> wet (2, blockSize);
        std::vector<float> source ((size_t) blockSize);

        for (int n = 0; n < blockSize; ++n)
        {
            const float s = (float) std::sin (phase) * 0.5f;
            phase += inc;
            source[(size_t) n] = s;
            wet.setSample (0, n, s);
            wet.setSample (1, n, s);
        }

        instance->processBlock (wet, midi);

        // skip the first few blocks while the delay network fills
        if (block < 10) continue;

        for (int n = 0; n < blockSize; ++n)
        {
            const float d = source[(size_t) n];
            const float w = wet.getSample (0, n);
            dryEnergy  += (double) d * d;
            diffEnergy += (double) (w - d) * (w - d);
            wetEnergy  += (double) w * w;
            if (std::abs (w) < 1.0e-4f) ++gatedSamples;
            ++totalWet;
        }
    }

    const double departure = std::sqrt (diffEnergy / juce::jmax (1.0, dryEnergy));
    const double gatedPct  = 100.0 * (double) gatedSamples / (double) juce::jmax (1, totalWet);
    const double wetRms    = std::sqrt (wetEnergy / (double) juce::jmax (1, totalWet));

    std::cout << "  wet-vs-dry departure: " << departure
              << "   gated: " << gatedPct << "%"
              << "   wet rms: " << wetRms << std::endl;

    check (departure > 0.25, "wet path substantially alters the signal (not a passthrough)");
    check (gatedPct > 0.5,   "dice gating actually cuts holes in the audio");

    // A dead output would sail past both checks above: silence differs from the
    // dry signal completely and reads as 100% gated. Insist it is still audible.
    check (wetRms > 0.02,    "wet output is audible, not silence masquerading as glitching");
    check (gatedPct < 95.0,  "glitching leaves audio behind rather than killing the signal");

    // State round-trip.
    juce::MemoryBlock state;
    instance->getStateInformation (state);
    check (state.getSize() > 0, "saves state");
    instance->setStateInformation (state.getData(), (int) state.getSize());
    check (true, "reloads state without crashing");

    instance->releaseResources();

    std::cout << std::endl
              << (failures == 0 ? "ALL CHECKS PASSED" : "FAILURES: " + std::to_string (failures))
              << std::endl;

    return failures == 0 ? 0 : 1;
}
