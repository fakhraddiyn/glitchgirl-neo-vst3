// Renders demo audio through the built VST3, one clip per factory preset.

#include <JuceHeader.h>
#include <iostream>

namespace
{
    constexpr double sr = 44100.0;
    constexpr int blockSize = 512;
    constexpr double bpm = 120.0;
    constexpr double loopSeconds = 4.0;

    void renderSource (juce::AudioBuffer<float>& buf)
    {
        const int total = (int) (sr * loopSeconds);
        buf.setSize (2, total);
        buf.clear();

        juce::Random rng (1225);
        const double beat = 60.0 / bpm;
        const double step = beat / 4.0;

        auto addNoise = [&] (double atSec, double lenSec, float amp, float decay)
        {
            const int start = (int) (atSec * sr), len = (int) (lenSec * sr);
            for (int n = 0; n < len && start + n < total; ++n)
            {
                const float env = std::exp (-decay * (float) n / (float) sr);
                const float v = (rng.nextFloat() * 2.0f - 1.0f) * amp * env;
                buf.addSample (0, start + n, v);
                buf.addSample (1, start + n, v * 0.92f);
            }
        };

        auto addKick = [&] (double atSec)
        {
            const int start = (int) (atSec * sr), len = (int) (0.28 * sr);
            double ph = 0.0;
            for (int n = 0; n < len && start + n < total; ++n)
            {
                const float t = (float) n / (float) sr;
                const float env = std::exp (-16.0f * t);
                const double f = 110.0 * std::exp (-26.0 * t) + 44.0;
                ph += f / sr * juce::MathConstants<double>::twoPi;
                const float v = (float) std::sin (ph) * env * 0.85f;
                buf.addSample (0, start + n, v);
                buf.addSample (1, start + n, v);
            }
        };

        for (int bar = 0; bar < 2; ++bar)
        {
            const double b0 = bar * beat * 4.0;
            addKick (b0);
            addKick (b0 + beat * 2.0);
            addKick (b0 + beat * 2.75);
            addNoise (b0 + beat * 1.0, 0.16, 0.42f, 26.0f);
            addNoise (b0 + beat * 3.0, 0.16, 0.42f, 26.0f);
            for (int s = 0; s < 8; ++s)
                addNoise (b0 + step * 2.0 * s, 0.045, 0.14f, 90.0f);
        }

        const double freqs[] = { 110.0, 130.81, 164.81, 220.0 };
        for (double f : freqs)
        {
            double ph = 0.0;
            for (int n = 0; n < total; ++n)
            {
                ph += f / sr;
                if (ph >= 1.0) ph -= 1.0;
                const float saw = (float) (2.0 * ph - 1.0);
                const float t = (float) n / (float) total;
                const float env = std::sin (t * juce::MathConstants<float>::pi);
                const float v = saw * 0.085f * env;
                buf.addSample (0, n, v);
                buf.addSample (1, n, v * 0.9f);
            }
        }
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
        if (w != nullptr)
            w->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
    }

    // Supplies a steady 120bpm transport so tempo sync has something to lock to.
    class FixedPlayHead : public juce::AudioPlayHead
    {
    public:
        juce::Optional<juce::AudioPlayHead::PositionInfo> getPosition() const override
        {
            juce::AudioPlayHead::PositionInfo p;
            p.setBpm (bpm);
            p.setIsPlaying (true);
            p.setTimeInSamples (pos);
            p.setTimeInSeconds ((double) pos / sr);
            p.setPpqPosition ((double) pos / sr * bpm / 60.0);
            return p;
        }
        juce::int64 pos = 0;
    };
}


//==============================================================================
// Song mode: run any audio file through the plugin with a timed script of
// parameter changes and MIDI hits, so a single feature can be auditioned in a
// musical context.
//
//   GGRender <plugin.vst3> <outdir> --song <in.wav> <script.txt> <out.wav>
//
// Script lines:   set  <seconds> "<PARAMETER NAME>" <normalised 0..1>
//                 note <seconds> <midi note number>
//                 prog <seconds> <preset index>
//==============================================================================
namespace
{
    struct SongEvent { double t = 0.0; bool isNote = false; bool isProg = false; juce::String name; float value = 0.0f; int note = 0; bool done = false; };

    std::vector<SongEvent> loadScript (const juce::File& f)
    {
        std::vector<SongEvent> events;
        juce::StringArray lines;
        f.readLines (lines);

        for (auto line : lines)
        {
            line = line.trim();
            if (line.isEmpty() || line.startsWithChar ('#')) continue;

            juce::StringArray tok;
            tok.addTokens (line, " \t", "\"");
            tok.removeEmptyStrings();
            if (tok.size() < 3) continue;

            SongEvent e;
            e.t = tok[1].getDoubleValue();
            if (tok[0] == "set" && tok.size() >= 4)
            {
                e.name  = tok[2].unquoted();
                e.value = tok[3].getFloatValue();
            }
            else if (tok[0] == "prog")
            {
                e.isProg = true;
                e.note   = tok[2].getIntValue();
            }
            else if (tok[0] == "note")
            {
                e.isNote = true;
                e.note   = tok[2].getIntValue();
            }
            else continue;

            events.push_back (e);
        }

        std::stable_sort (events.begin(), events.end(),
                          [] (const SongEvent& a, const SongEvent& b) { return a.t < b.t; });
        return events;
    }

    int runSong (juce::AudioPluginFormatManager& fm, const juce::PluginDescription& desc,
                 const juce::File& inFile, const juce::File& scriptFile, const juce::File& outFile)
    {
        juce::AudioFormatManager afm;
        afm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (afm.createReaderFor (inFile));
        if (reader == nullptr) { std::cerr << "cannot read " << inFile.getFullPathName() << std::endl; return 1; }

        juce::AudioBuffer<float> out (2, (int) reader->lengthInSamples);
        reader->read (&out, 0, out.getNumSamples(), 0, true, true);
        if (reader->numChannels < 2)
            out.copyFrom (1, 0, out, 0, 0, out.getNumSamples());

        auto events = loadScript (scriptFile);

        juce::String err;
        auto inst = fm.createPluginInstance (desc, reader->sampleRate, blockSize, err);
        if (inst == nullptr) { std::cerr << "instantiate failed: " << err << std::endl; return 1; }

        FixedPlayHead ph;
        inst->setPlayHead (&ph);
        inst->setPlayConfigDetails (2, 2, reader->sampleRate, blockSize);
        inst->prepareToPlay (reader->sampleRate, blockSize);

        for (auto* p : inst->getParameters())
            if (p->getName (64) == "Bypass")
                p->setValueNotifyingHost (0.0f);

        auto setParam = [&] (const juce::String& name, float v)
        {
            for (auto* p : inst->getParameters())
                if (p->getName (64) == name) { p->setValueNotifyingHost (v); return; }
            std::cerr << "no parameter named \"" << name << "\"" << std::endl;
        };

        const double rate = reader->sampleRate;

        for (int pos = 0; pos < out.getNumSamples(); pos += blockSize)
        {
            const int len = juce::jmin (blockSize, out.getNumSamples() - pos);
            juce::MidiBuffer midi;

            for (auto& e : events)
            {
                if (e.done) continue;
                const int at = (int) std::llround (e.t * rate);
                if (at >= pos + len) break;

                if (e.isProg)
                    inst->setCurrentProgram (e.note);
                else if (e.isNote)
                {
                    const int off = juce::jmax (0, at - pos);
                    midi.addEvent (juce::MidiMessage::noteOn (1, e.note, 0.9f), off);
                    if (off + 1 < len)
                        midi.addEvent (juce::MidiMessage::noteOff (1, e.note), off + 1);
                }
                else
                    setParam (e.name, e.value);

                e.done = true;
            }

            ph.pos = pos;
            juce::AudioBuffer<float> sub (out.getArrayOfWritePointers(), 2, pos, len);
            inst->processBlock (sub, midi);
        }

        float peak = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            peak = juce::jmax (peak, out.getMagnitude (ch, 0, out.getNumSamples()));
        if (peak > 0.95f) out.applyGain (0.95f / peak);

        writeWav (outFile, out);
        std::cout << "wrote " << outFile.getFileName() << "  peak " << peak << std::endl;

        inst->setPlayHead (nullptr);
        inst->releaseResources();
        return 0;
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

    if (argc >= 7 && juce::String (argv[3]) == "--song")
        return runSong (fm, *descs[0], juce::File (juce::String (argv[4])),
                        juce::File (juce::String (argv[5])), juce::File (juce::String (argv[6])));

    juce::AudioBuffer<float> source;
    renderSource (source);
    writeWav (outDir.getChildFile ("00_DRY_source.wav"), source);
    std::cout << "wrote 00_DRY_source.wav" << std::endl;

    juce::String err;
    auto probe = fm.createPluginInstance (*descs[0], sr, blockSize, err);
    if (probe == nullptr) { std::cerr << "instantiate failed: " << err << std::endl; return 1; }
    const int numPresets = probe->getNumPrograms();
    probe.reset();

    std::cout << "factory presets: " << numPresets << std::endl;

    for (int prog = 0; prog < numPresets; ++prog)
    {
        auto inst = fm.createPluginInstance (*descs[0], sr, blockSize, err);
        if (inst == nullptr) { std::cerr << "instantiate failed: " << err << std::endl; return 1; }

        FixedPlayHead ph;
        inst->setPlayHead (&ph);
        inst->setPlayConfigDetails (2, 2, sr, blockSize);
        inst->prepareToPlay (sr, blockSize);

        // hold the wrapper's own bypass off
        for (auto* p : inst->getParameters())
            if (p->getName (64) == "Bypass")
                p->setValueNotifyingHost (0.0f);

        inst->setCurrentProgram (prog);
        const auto name = inst->getProgramName (prog);

        {   // confirm the preset's values actually landed on the parameters
            juce::StringArray probe { "WET/DRY MIX", "L DICE POINT", "L LARGE GLITCH LEVEL",
                                      "OVERALL VOLUME", "FREEZE HOLD" };
            juce::String line;
            for (auto* q : inst->getParameters())
                if (probe.contains (q->getName (64)))
                    line += q->getName (64) + "=" + juce::String (q->getValue(), 2) + "  ";
            std::cout << "  [" << name << "] " << line << std::endl;
        }

        juce::AudioBuffer<float> out (source);
        juce::MidiBuffer midi;

        for (int pos = 0; pos < out.getNumSamples(); pos += blockSize)
        {
            const int len = juce::jmin (blockSize, out.getNumSamples() - pos);
            ph.pos = pos;
            juce::AudioBuffer<float> sub (out.getArrayOfWritePointers(), 2, pos, len);
            inst->processBlock (sub, midi);
        }

        float peak = 0.0f;
        for (int ch = 0; ch < out.getNumChannels(); ++ch)
            peak = juce::jmax (peak, out.getMagnitude (ch, 0, out.getNumSamples()));
        if (peak > 0.95f) out.applyGain (0.95f / peak);

        auto safe = name.retainCharacters (
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ").trim()
            .replaceCharacter (' ', '_');

        const auto file = outDir.getChildFile (juce::String (prog + 1).paddedLeft ('0', 2)
                                               + "_" + safe + ".wav");
        writeWav (file, out);
        std::cout << "  " << file.getFileName() << "   peak " << peak << std::endl;

        inst->setPlayHead (nullptr);
        inst->releaseResources();
    }

    std::cout << "done" << std::endl;
    return 0;
}
