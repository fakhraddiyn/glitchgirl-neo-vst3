// Renders a demo film: pushes real audio through the processor while capturing
// the editor frame by frame, so every visual reaction is genuine.

#include <JuceHeader.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>

namespace
{
    constexpr double sr = 44100.0;
    constexpr double bpm = 120.0;
    constexpr int    fps = 30;
    constexpr int    scale = 2;

    void renderSource (juce::AudioBuffer<float>& buf, double seconds)
    {
        const int total = (int) (sr * seconds);
        buf.setSize (2, total);
        buf.clear();
        juce::Random rng (1225);
        const double beat = 60.0 / bpm, step = beat / 4.0;

        auto noise = [&] (double at, double len, float amp, float dec)
        {
            const int s0 = (int) (at * sr), n = (int) (len * sr);
            for (int i = 0; i < n && s0 + i < total; ++i)
            {
                const float e = std::exp (-dec * (float) i / (float) sr);
                const float v = (rng.nextFloat() * 2.0f - 1.0f) * amp * e;
                buf.addSample (0, s0 + i, v); buf.addSample (1, s0 + i, v * 0.92f);
            }
        };
        auto kick = [&] (double at)
        {
            const int s0 = (int) (at * sr), n = (int) (0.28 * sr);
            double ph = 0.0;
            for (int i = 0; i < n && s0 + i < total; ++i)
            {
                const float t = (float) i / (float) sr;
                const float e = std::exp (-16.0f * t);
                ph += (110.0 * std::exp (-26.0 * t) + 44.0) / sr * juce::MathConstants<double>::twoPi;
                const float v = (float) std::sin (ph) * e * 0.85f;
                buf.addSample (0, s0 + i, v); buf.addSample (1, s0 + i, v);
            }
        };

        for (int bar = 0; bar * beat * 4.0 < seconds; ++bar)
        {
            const double b0 = bar * beat * 4.0;
            kick (b0); kick (b0 + beat * 2.0); kick (b0 + beat * 2.75);
            noise (b0 + beat, 0.16, 0.42f, 26.0f);
            noise (b0 + beat * 3.0, 0.16, 0.42f, 26.0f);
            for (int s = 0; s < 8; ++s) noise (b0 + step * 2.0 * s, 0.045, 0.14f, 90.0f);
        }

        const double freqs[] = { 110.0, 130.81, 164.81, 220.0 };
        for (double f : freqs)
        {
            double ph = 0.0;
            for (int n = 0; n < total; ++n)
            {
                ph += f / sr; if (ph >= 1.0) ph -= 1.0;
                const float v = (float) (2.0 * ph - 1.0) * 0.085f;
                buf.addSample (0, n, v); buf.addSample (1, n, v * 0.9f);
            }
        }
        buf.applyGain (0.72f);
    }

    class FixedPlayHead : public juce::AudioPlayHead
    {
    public:
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p;
            p.setBpm (bpm); p.setIsPlaying (true);
            p.setTimeInSamples (pos);
            p.setTimeInSeconds ((double) pos / sr);
            p.setPpqPosition ((double) pos / sr * bpm / 60.0);
            return p;
        }
        juce::int64 pos = 0;
    };

    struct Cue { double t; int preset; bool egg; bool artOnly; const char* caption; };
}

//==============================================================================
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const juce::File outDir { juce::String (argc > 1 ? argv[1] : "film") };
    outDir.createDirectory();
    const juce::File frameDir = outDir.getChildFile ("frames");
    frameDir.createDirectory();

    // ---- timeline ----------------------------------------------------------
    const std::vector<Cue> cues = {
        {  0.0, 2, false, false, "COLD 'N' STUTTERIN'" },   // presets with audio
        {  4.0, 4, false, false, "BITSLAPPED" },            // glitch close-up
        {  8.0, 10, false, false, "ALL SYSTEMS GLITCHOMINAL" },
        { 12.0, 10, true,  false, "EASTER EGG" },           // suit off
        { 15.0, 10, false, false, "SUIT BACK ON" },
        { 17.0, 2,  false, true,  "ART ONLY" },             // controls hidden
        { 21.0, 2,  false, false, "UI BACK" },
    };
    const double totalSeconds = 23.0;

    GlitchGirlAudioProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, 512);
    proc.prepareToPlay (sr, 512);

    FixedPlayHead ph;
    proc.setPlayHead (&ph);

    std::unique_ptr<GlitchGirlAudioProcessorEditor> ed (
        dynamic_cast<GlitchGirlAudioProcessorEditor*> (proc.createEditor()));
    if (ed == nullptr) { std::cerr << "no editor" << std::endl; return 1; }

    const int W = 432 * scale, H = 532 * scale;
    ed->setSize (W, H);

    juce::AudioBuffer<float> source;
    renderSource (source, totalSeconds + 1.0);

    const int samplesPerFrame = (int) (sr / fps);
    const int numFrames = (int) (totalSeconds * fps);

    juce::AudioBuffer<float> outAll (2, numFrames * samplesPerFrame);
    outAll.clear();

    juce::MidiBuffer midi;
    size_t cueIdx = 0;
    juce::PNGImageFormat png;

    for (int f = 0; f < numFrames; ++f)
    {
        const double t = (double) f / fps;

        while (cueIdx < cues.size() && t >= cues[cueIdx].t)
        {
            const auto& c = cues[cueIdx];
            proc.setCurrentProgram (c.preset);
            ed->demoSetEasterEgg (c.egg);
            ed->demoSetArtOnly (c.artOnly);
            std::cout << "  t=" << juce::String (t, 1).toStdString()
                      << "s  " << c.caption << std::endl;
            ++cueIdx;
        }

        // ---- audio for this frame -----------------------------------------
        juce::AudioBuffer<float> block (2, samplesPerFrame);
        for (int ch = 0; ch < 2; ++ch)
            block.copyFrom (ch, 0, source, ch, f * samplesPerFrame, samplesPerFrame);

        ph.pos = (juce::int64) f * samplesPerFrame;
        proc.processBlock (block, midi);

        for (int ch = 0; ch < 2; ++ch)
            outAll.copyFrom (ch, f * samplesPerFrame, block, ch, 0, samplesPerFrame);

        // ---- capture the editor -------------------------------------------
        ed->demoAdvance (1.0 / fps);

        juce::Image img (juce::Image::ARGB, W, H, true);
        { juce::Graphics g (img); ed->paintEntireComponent (g, true); }

        const auto file = frameDir.getChildFile (
            "f" + juce::String (f).paddedLeft ('0', 5) + ".png");
        file.deleteFile();
        if (auto os = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream()))
            png.writeImageToStream (img, *os);

        if (f % 60 == 0)
            std::cout << "    frame " << f << "/" << numFrames << std::endl;
    }

    // ---- soundtrack --------------------------------------------------------
    {
        const auto wav = outDir.getChildFile ("soundtrack.wav");
        wav.deleteFile();
        juce::WavAudioFormat fmt;
        if (auto os = std::unique_ptr<juce::FileOutputStream> (wav.createOutputStream()))
            if (auto w = std::unique_ptr<juce::AudioFormatWriter> (
                    fmt.createWriterFor (os.release(), sr, 2, 24, {}, 0)))
                w->writeFromAudioSampleBuffer (outAll, 0, outAll.getNumSamples());
        std::cout << "wrote soundtrack.wav" << std::endl;
    }

    proc.setPlayHead (nullptr);
    ed.reset();
    std::cout << "frames: " << numFrames << " at " << W << "x" << H << std::endl;
    return 0;
}
