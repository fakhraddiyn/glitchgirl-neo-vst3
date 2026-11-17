// Renders the plugin editor to a PNG. Optional third argument advances the
// animation clock, so a breath cycle can be sampled at chosen phases.

#include <JuceHeader.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const juce::File out { juce::String (argc > 1 ? argv[1] : "editor.png") };
    const int    scale   = argc > 2 ? juce::String (argv[2]).getIntValue() : 2;
    const double seconds = argc > 3 ? juce::String (argv[3]).getDoubleValue() : 0.0;
    const bool   artOnly = argc > 4 && juce::String (argv[4]) == "art";

    // argv[6..9]: rate, lift, widen, bellyBias
    if (argc > 6) GGBreath::rateHz    = (float) juce::String (argv[6]).getDoubleValue();
    if (argc > 7) GGBreath::lift      = (float) juce::String (argv[7]).getDoubleValue();
    if (argc > 8) GGBreath::widen     = (float) juce::String (argv[8]).getDoubleValue();
    if (argc > 9) GGBreath::bellyBias = (float) juce::String (argv[9]).getDoubleValue();

    GlitchGirlAudioProcessor proc;
    proc.prepareToPlay (44100.0, 512);

    std::unique_ptr<GlitchGirlAudioProcessorEditor> ed (
        dynamic_cast<GlitchGirlAudioProcessorEditor*> (proc.createEditor()));
    if (ed == nullptr) { std::cerr << "no editor" << std::endl; return 1; }

    ed->setSize (432 * scale, 532 * scale);
    if (argc > 11 && juce::String (argv[11]) == "neo")
    {
        ed->demoSetStrip (true);
        ed->setSize (432 * scale, (532 + GGNeoStripH) * scale);
    }
    if (std::getenv ("GG_DBG")) ed->demoDump();
    if (artOnly) ed->demoSetArtOnly (true);
    if (argc > 10 && juce::String (argv[10]) == "egg") ed->demoSetEasterEgg (true);

    // step the clock forward in small increments so the breath driver lands
    // exactly where it would in real time
    const double step = 1.0 / 120.0;
    for (double t = 0.0; t < seconds; t += step)
        ed->demoAdvance (step);

    juce::PNGImageFormat png;

    // argv[5] = frame count -> render a sequence covering `seconds`
    const int frames = argc > 5 ? juce::String (argv[5]).getIntValue() : 0;

    if (frames > 1)
    {
        out.createDirectory();
        const double dt = seconds / frames;
        for (int i = 0; i < frames; ++i)
        {
            juce::Image img (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
            { juce::Graphics g (img); ed->paintEntireComponent (g, true); }
            const auto f = out.getChildFile ("s" + juce::String (i).paddedLeft ('0', 4) + ".png");
            f.deleteFile();
            if (auto os = std::unique_ptr<juce::FileOutputStream> (f.createOutputStream()))
                png.writeImageToStream (img, *os);
            for (double t = 0.0; t < dt; t += step) ed->demoAdvance (step);
        }
        std::cout << "wrote " << frames << " frames to " << out.getFullPathName() << std::endl;
    }
    else
    {
        juce::Image img (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        { juce::Graphics g (img); ed->paintEntireComponent (g, true); }
        out.deleteFile();
        if (auto os = std::unique_ptr<juce::FileOutputStream> (out.createOutputStream()))
            png.writeImageToStream (img, *os);
        std::cout << "wrote " << out.getFullPathName() << "  t=" << seconds << "s" << std::endl;
    }

    ed.reset();
    return 0;
}
