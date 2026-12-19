#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

#include "report/TrackReport.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <vector>

// Offline analyser used for genre calibration: walks files or directories,
// measures each one exactly like the track report does and writes one CSV row
// per file. No audio is copied anywhere; only the numbers leave this tool.

namespace
{
    void printUsage()
    {
        std::printf ("usage: LudensScopeAnalyze [--target LUFS] [--out file.csv] "
                     "[--spectrum file.jsonl] <file-or-directory>...\n");
    }

    // Third-octave centres from 25 Hz to 20 kHz: the shape the genre reference
    // corridor is built from. One JSON line per file, raw dB per band; the
    // level normalisation happens later, when the genre profile is built.
    constexpr int numBands = 30;

    const double bandCentresHz[numBands] =
    {
        25.0, 31.5, 40.0, 50.0, 63.0, 80.0, 100.0, 125.0, 160.0, 200.0,
        250.0, 315.0, 400.0, 500.0, 630.0, 800.0, 1000.0, 1250.0, 1600.0, 2000.0,
        2500.0, 3150.0, 4000.0, 5000.0, 6300.0, 8000.0, 10000.0, 12500.0, 16000.0, 20000.0
    };

    juce::String csvEscape (const juce::String& text)
    {
        if (! text.containsAnyOf (",\"\n"))
            return text;

        return "\"" + text.replace ("\"", "\"\"") + "\"";
    }

    class Output
    {
    public:
        explicit Output (const juce::File& file)
        {
            if (file == juce::File())
                return;

            file.getParentDirectory().createDirectory();
            file.deleteFile();
            stream = std::make_unique<juce::FileOutputStream> (file);

            if (stream->failedToOpen())
                stream.reset();
        }

        void line (const juce::String& text)
        {
            const auto data = text + "\n";

            if (stream != nullptr)
            {
                stream->writeText (data, false, false, "\n");
                stream->flush();
            }
            else
            {
                std::fputs (data.toRawUTF8(), stdout);
                std::fflush (stdout);
            }
        }

    private:
        std::unique_ptr<juce::FileOutputStream> stream;
    };

    class SpectrumOut
    {
    public:
        explicit SpectrumOut (const juce::File& file)
        {
            if (file == juce::File())
                return;

            file.getParentDirectory().createDirectory();

            if (file.existsAsFile() && file.getSize() > 0)
                file.deleteFile();

            stream = std::make_unique<juce::FileOutputStream> (file);

            if (stream->failedToOpen())
                stream.reset();
        }

        bool isOpen() const noexcept { return stream != nullptr; }

        void write (const juce::String& path, const std::array<float, numBands>& bands)
        {
            if (stream == nullptr)
                return;

            juce::String line ("{\"path\":");
            line << juce::JSON::toString (juce::var (path), true) << ",\"bands\":[";

            for (int b = 0; b < numBands; ++b)
                line << (b > 0 ? "," : "") << juce::String (bands[(size_t) b], 1);

            line << "]}";

            stream->writeText (line + "\n", false, false, "\n");
            stream->flush();
        }

    private:
        std::unique_ptr<juce::FileOutputStream> stream;
    };

    // Measurement-grade bands: own FFT over the whole file, power summed per
    // band, mono average of L/R. Deliberately independent of the display
    // analyser, whose log bins take the max of the underlying FFT bins (fine
    // for a moving curve, wrong for a reference profile).
    std::array<float, numBands> measureBands (const juce::File& file,
                                             juce::AudioFormatManager& formats)
    {
        std::array<float, numBands> result {};
        result.fill (-120.0f);

        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

        if (reader == nullptr)
            return result;

        constexpr int fftOrder = 15;
        constexpr int fftSize = 1 << fftOrder;
        constexpr int hop = fftSize / 2;

        juce::dsp::FFT fft (fftOrder);
        juce::dsp::WindowingFunction<float> window (fftSize, juce::dsp::WindowingFunction<float>::hann);

        const double sampleRate = reader->sampleRate > 0.0 ? reader->sampleRate : 48000.0;
        const int numChannels = juce::jlimit (1, 2, (int) reader->numChannels);

        std::vector<float> hann (fftSize, 0.0f);
        for (int i = 0; i < fftSize; ++i)
            hann[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi
                                                       * (float) i / (float) (fftSize - 1));

        std::vector<float> fftData (2 * fftSize, 0.0f);
        std::vector<float> slide (fftSize, 0.0f);
        std::array<double, numBands> power {};
        juce::int64 frames = 0;
        juce::int64 position = 0;
        const juce::int64 length = reader->lengthInSamples;
        int filled = 0;

        juce::AudioBuffer<float> buffer (numChannels, hop);

        while (position < length)
        {
            const int toRead = (int) juce::jmin ((juce::int64) hop, length - position);
            buffer.clear();

            if (! reader->read (&buffer, 0, toRead, position, true, numChannels > 1))
                break;

            for (int n = 0; n < toRead; ++n)
            {
                float mono = 0.0f;
                for (int ch = 0; ch < numChannels; ++ch)
                    mono += buffer.getSample (ch, n);

                slide[(size_t) (filled + n)] = mono / (float) numChannels;
            }

            filled += toRead;
            position += toRead;

            const bool lastBlock = position >= length;

            if (filled < fftSize && ! lastBlock)
                continue;

            if (filled < fftSize)
            {
                // Short file: zero-pad the tail so the spectrum is still
                // measured instead of silently reporting an empty curve.
                std::fill (slide.begin() + filled, slide.end(), 0.0f);
                filled = fftSize;
            }

            for (int i = 0; i < fftSize; ++i)
                fftData[(size_t) i] = slide[(size_t) i] * hann[(size_t) i];

            std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
            fft.performFrequencyOnlyForwardTransform (fftData.data());

            const double binWidth = sampleRate / (double) fftSize;

            // Distribute each FFT bin's power between the bands it overlaps by
            // area, not by its centre frequency: otherwise the lowest bands are
            // quantised differently at 44.1 and 96 kHz (measured 5 dB apart).
            for (int bin = 1; bin < fftSize / 2; ++bin)
            {
                const double lo = (double) bin * binWidth - 0.5 * binWidth;
                const double hi = lo + binWidth;
                const double p = (double) fftData[(size_t) bin] * (double) fftData[(size_t) bin];

                for (int b = 0; b < numBands; ++b)
                {
                    const double centre = bandCentresHz[b];
                    const double bandLo = centre / std::pow (2.0, 1.0 / 6.0);
                    const double bandHi = centre * std::pow (2.0, 1.0 / 6.0);

                    const double overlap = juce::jmin (hi, bandHi) - juce::jmax (lo, bandLo);

                    if (overlap > 0.0)
                        power[(size_t) b] += p * (overlap / binWidth);
                }
            }

            ++frames;

            if (position < length)
            {
                std::memmove (slide.data(), slide.data() + hop,
                              sizeof (float) * (size_t) (fftSize - hop));
                filled = fftSize - hop;
            }
            else
            {
                break;
            }
        }

        if (frames == 0)
            return result;

        for (int b = 0; b < numBands; ++b)
        {
            const double mean = power[(size_t) b] / (double) frames;
            result[(size_t) b] = mean > 1.0e-12 ? (float) (10.0 * std::log10 (mean)) : -120.0f;
        }

        return result;
    }
}

int main (int argc, char** argv)
{
    float target = -14.0f;
    juce::File outFile;
    juce::File spectrumFile;
    std::vector<juce::File> inputs;

    for (int i = 1; i < argc; ++i)
    {
        // argv is UTF-8 on every platform we build for, and String (const char*)
        // treats bytes above 127 as Latin-1: an en dash in a folder name turned
        // into three mojibake characters and the file was reported missing.
        const juce::String arg (juce::String::fromUTF8 (argv[i]));

        if (arg == "--target" && i + 1 < argc)
        {
            target = juce::String::fromUTF8 (argv[++i]).getFloatValue();
        }
        else if (arg == "--out" && i + 1 < argc)
        {
            outFile = juce::File::getCurrentWorkingDirectory().getChildFile (
                             juce::String::fromUTF8 (argv[++i]));
        }
        else if (arg == "--spectrum" && i + 1 < argc)
        {
            spectrumFile = juce::File::getCurrentWorkingDirectory().getChildFile (
                                 juce::String::fromUTF8 (argv[++i]));
        }
        else if (arg.startsWith ("--"))
        {
            printUsage();
            return 2;
        }
        else
        {
            inputs.push_back (juce::File::getCurrentWorkingDirectory().getChildFile (arg));
        }
    }

    if (inputs.empty())
    {
        printUsage();
        return 2;
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    std::vector<juce::File> files;

    for (const auto& input : inputs)
    {
        if (input.isDirectory())
        {
            for (const auto& entry : juce::RangedDirectoryIterator (
                     input, true, "*", juce::File::findFiles | juce::File::ignoreHiddenFiles))
            {
                files.push_back (entry.getFile());
            }
        }
        else if (input.existsAsFile())
        {
            files.push_back (input);
        }
        else
        {
            std::fprintf (stderr, "missing: %s\n", input.getFullPathName().toRawUTF8());
        }
    }

    std::vector<juce::File> audioFiles;
    std::set<juce::String> skippedExtensions;
    int skipped = 0;

    for (const auto& file : files)
    {
        // macOS leaves AppleDouble "._name" companions on non-HFS drives; they
        // keep the original extension but are metadata, not audio.
        if (file.getFileName().startsWith ("._"))
            continue;

        if (formats.findFormatForFileExtension (file.getFileExtension()) != nullptr)
        {
            audioFiles.push_back (file);
        }
        else
        {
            ++skipped;
            const auto ext = file.getFileExtension().toLowerCase();
            skippedExtensions.insert (ext.isNotEmpty() ? ext : juce::String ("(none)"));
        }
    }

    std::sort (audioFiles.begin(), audioFiles.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFullPathName() < b.getFullPathName();
    });

    if (audioFiles.empty())
    {
        std::fprintf (stderr, "no readable audio files found (wav, aiff, flac, mp3, ogg)\n");

        if (skipped > 0)
            std::fprintf (stderr, "%d file(s) have unsupported extensions; convert m4a/aac with ffmpeg first\n",
                          skipped);

        return 1;
    }

    Output out (outFile);
    SpectrumOut spectrumOut (spectrumFile);

    if (spectrumFile != juce::File() && ! spectrumOut.isOpen())
        std::fprintf (stderr, "warning: could not open spectrum file %s\n",
                      spectrumFile.getFullPathName().toRawUTF8());
    out.line ("path,duration_s,sample_rate,channels,integrated_lufs,lra_lu,plr_db,"
              "true_peak_dbtp,sample_peak_dbfs,band_low_pct,band_mid_pct,band_high_pct");

    int failed = 0;

    for (size_t i = 0; i < audioFiles.size(); ++i)
    {
        const auto& file = audioFiles[i];
        const auto report = analyzeTrackFile (file, target);

        std::fprintf (stderr, "[%zu/%zu] %s\n", i + 1, audioFiles.size(),
                      file.getFileName().toRawUTF8());

        if (! report.ok || report.durationSeconds <= 0.0)
        {
            std::fprintf (stderr, "  skipped: could not read\n");
            ++failed;
            continue;
        }

        out.line (csvEscape (file.getFullPathName())
                  + "," + juce::String (report.durationSeconds, 2)
                  + "," + juce::String (report.sampleRate, 0)
                  + "," + juce::String (report.channels)
                  + "," + juce::String (report.integratedLufs, 2)
                  + "," + juce::String (report.lraLu, 2)
                  + "," + juce::String (report.plrLu, 2)
                  + "," + juce::String (report.truePeakDbtp, 2)
                  + "," + juce::String (report.samplePeakDbfs, 2)
                  + "," + juce::String (report.bandLowPercent, 1)
                  + "," + juce::String (report.bandMidPercent, 1)
                  + "," + juce::String (report.bandHighPercent, 1));

        if (spectrumOut.isOpen())
            spectrumOut.write (file.getFullPathName(), measureBands (file, formats));
    }

    if (skipped > 0)
    {
        std::fprintf (stderr, "skipped %d file(s) with unsupported extensions:", skipped);
        for (const auto& ext : skippedExtensions)
            std::fprintf (stderr, " %s", ext.toRawUTF8());
        std::fprintf (stderr, " (convert m4a/aac with ffmpeg to flac or wav)\n");
    }

    std::fprintf (stderr, "done: %zu analysed, %d failed\n", audioFiles.size() - (size_t) failed, failed);
    return failed == 0 ? 0 : 1;
}
