// Renders the plugin editor to a PNG so the GUI can be reviewed without
// installing the plugin in a DAW.

#include <JuceHeader.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const juce::File out { juce::String (argc > 1 ? argv[1] : "editor.png") };
    const int scale = argc > 2 ? juce::String (argv[2]).getIntValue() : 2;

    GlitchGirlAudioProcessor proc;
    proc.prepareToPlay (44100.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    if (editor == nullptr) { std::cerr << "no editor" << std::endl; return 1; }

    const int w = editor->getWidth()  * scale;
    const int h = editor->getHeight() * scale;
    editor->setSize (w, h);

    // Let the layout settle before snapshotting.
    editor->resized();

    juce::Image img (juce::Image::ARGB, w, h, true);
    {
        juce::Graphics g (img);
        editor->paintEntireComponent (g, true);
    }

    out.deleteFile();
    juce::PNGImageFormat png;
    std::unique_ptr<juce::FileOutputStream> os (out.createOutputStream());
    if (os == nullptr) { std::cerr << "cannot write" << std::endl; return 1; }
    png.writeImageToStream (img, *os);

    std::cout << "wrote " << out.getFullPathName()
              << "  (" << w << "x" << h << ")" << std::endl;

    editor.reset();
    return 0;
}
