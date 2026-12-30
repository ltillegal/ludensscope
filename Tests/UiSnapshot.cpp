#include "PluginEditor.h"
#include "ui/GuidePresets.h"
#include "report/ReportPdf.h"
#include "ui/CurvePresets.h"
#include "ui/GenreSleeve.h"
#include "dsp/ReferenceAnalysis.h"
#include "PluginProcessor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace
{
    constexpr double pi = 3.14159265358979323846;

    // Preview PNGs are development artefacts, not test output, so a plain run
    // must not write into the tracked docs/ tree. Set LUDENSCOPE_SNAPSHOT_DIR
    // (relative to the working directory) when regenerating the documentation
    // images; otherwise they land in the system temp directory.
    juce::File snapshotFile (const juce::String& name)
    {
        const char* dir = std::getenv ("LUDENSCOPE_SNAPSHOT_DIR");
        const auto base = (dir != nullptr && *dir != 0)
                              ? juce::File::getCurrentWorkingDirectory()
                                    .getChildFile (juce::String::fromUTF8 (dir))
                              : juce::File::getSpecialLocation (juce::File::tempDirectory)
                                    .getChildFile ("LudensScope-snapshots");

        auto file = base.getChildFile (name);
        file.getParentDirectory().createDirectory();
        return file;
    }

    bool testLicence()
    {
        juce::RSAKey pub, priv;
        juce::RSAKey::createKeyPair (pub, priv, 2048);

        const juce::String payload = "LudensScope|FULL|test@example.com|2026-11-19";
        juce::MemoryBlock block (256, true);
        block[0] = 0x01;

        const auto hash = juce::SHA256 (payload.toRawUTF8(),
                                        payload.getNumBytesAsUTF8()).getRawData();
        std::memcpy (static_cast<char*> (block.getData()) + 1,
                     hash.getData(), juce::jmin ((size_t) hash.getSize(), (size_t) 32));

        juce::BigInteger sig;
        sig.loadFromMemoryBlock (block);
        priv.applyToValue (sig);
        const auto sigBlock = sig.toMemoryBlock();
        const auto sigText = juce::Base64::toBase64 (sigBlock.getData(), sigBlock.getSize());

        const auto key = "LS1|" + juce::Base64::toBase64 (payload) + "|" + sigText;
        const auto info = LudensScopeLicence::parse (key, pub.toString());

        const auto tamperedPayload = "LudensScope|FULL|evil@example.com|2026-11-19";
        const auto tamperedKey = "LS1|" + juce::Base64::toBase64 (tamperedPayload) + "|" + sigText;

        const bool ok = info.valid
                        && info.email == "test@example.com"
                        && info.edition == "FULL"
                        && LudensScopeLicence::verifyKey (key, pub.toString())
                        && ! LudensScopeLicence::verifyKey (tamperedKey, pub.toString());

        LudensScopeLicence::setTestingUnlock (true);
        const bool overrideOk = LudensScopeLicence::isUnlocked();
        LudensScopeLicence::setTestingUnlock (false);

        std::printf ("licence: %s\n", ok && overrideOk ? "ok" : "FAIL");
        return ok && overrideOk;
    }

    bool testMachineActivation()
    {
        juce::RSAKey pub, priv;
        juce::RSAKey::createKeyPair (pub, priv, 2048);

        const auto makeKey = [&] (const juce::String& email, const juce::String& issued)
        {
            const juce::String payload = "LudensScope|FULL|" + email + "|" + issued;

            juce::MemoryBlock block (256, true);
            block[0] = 0x01;

            const auto hash = juce::SHA256 (payload.toRawUTF8(),
                                            payload.getNumBytesAsUTF8()).getRawData();
            std::memcpy (static_cast<char*> (block.getData()) + 1,
                         hash.getData(), juce::jmin ((size_t) hash.getSize(), (size_t) 32));

            juce::BigInteger sig;
            sig.loadFromMemoryBlock (block);
            priv.applyToValue (sig);

            const auto sigBlock = sig.toMemoryBlock();
            return "LS1|" + juce::Base64::toBase64 (payload)
                 + "|" + juce::Base64::toBase64 (sigBlock.getData(), sigBlock.getSize());
        };

        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("ludensscope-activation-test");
        dir.deleteRecursively();
        dir.createDirectory();

        LudensScopeLicence::setLicenceDirectoryForTesting (dir);
        LudensScopeLicence::setPublicKeyForTesting (pub.toString());

        const auto activationFile = dir.getChildFile ("licence-machines.txt");
        const auto countRecords = [&]()
        {
            auto lines = juce::StringArray::fromLines (activationFile.loadFileAsString());
            lines.removeEmptyStrings();
            return lines.size();
        };
        const auto newKey = makeKey ("buyer@example.com", "2026-12-01");
        juce::String error;

        LudensScopeLicence::setMachineHashesForTesting (juce::StringArray { "machine-A" });
        const bool first = LudensScopeLicence::saveAndVerify (newKey, error) && error.isEmpty();
        const auto firstRecord = activationFile.loadFileAsString();
        const bool recorded = firstRecord.contains ("machine-A") && countRecords() == 1;

        LudensScopeLicence::setMachineHashesForTesting (juce::StringArray { "machine-B" });
        const bool second = LudensScopeLicence::saveAndVerify (newKey, error) && error.isEmpty();
        const bool twoRecords = countRecords() == 2;

        LudensScopeLicence::setMachineHashesForTesting (juce::StringArray { "machine-C" });
        const bool thirdRejected = ! LudensScopeLicence::saveAndVerify (newKey, error)
                                   && error.contains ("2 machines");

        LudensScopeLicence::setMachineHashesForTesting (juce::StringArray { "machine-A" });
        const bool firstStillWorks = LudensScopeLicence::saveAndVerify (newKey, error)
                                  && error.isEmpty();

        // Keys issued before the cutoff stay unrestricted and are not recorded.
        const auto oldKey = makeKey ("old@example.com", "2026-11-19");
        LudensScopeLicence::setMachineHashesForTesting (juce::StringArray { "machine-C" });
        const bool oldUnrestricted = LudensScopeLicence::saveAndVerify (oldKey, error)
                                  && error.isEmpty();
        const bool oldNotRecorded = countRecords() == 2;

        LudensScopeLicence::setPublicKeyForTesting ({});
        LudensScopeLicence::setMachineHashesForTesting ({});
        LudensScopeLicence::setLicenceDirectoryForTesting ({});
        dir.deleteRecursively();

        const bool ok = first && recorded && second && twoRecords && thirdRejected
                     && firstStillWorks && oldUnrestricted && oldNotRecorded;

        std::printf ("machine activation: %s\n", ok ? "ok" : "FAIL");
        return ok;
    }

    void renderTestSignal (juce::AudioBuffer<float>& buffer, int blockIndex)
    {
        constexpr double sampleRate = 48000.0;
        const int numSamples = buffer.getNumSamples();

        for (int i = 0; i < numSamples; ++i)
        {
            const double t = (double) (blockIndex * numSamples + i) / sampleRate;
            const float low = 0.18f * (float) std::sin (2.0 * pi * 70.0 * t);
            const float mid = 0.22f * (float) std::sin (2.0 * pi * 950.0 * t);

            // Slow swell on the high band so the waterfall has visible history.
            const float highGain = 0.2f + 0.8f * (0.5f + 0.5f * (float) std::sin ((double) blockIndex * 0.01));
            const float high = 0.05f * highGain * (float) std::sin (2.0 * pi * 9000.0 * t);

            // Quiet broadband bed: the three tones alone leave every band
            // above 1 kHz as leakage of the anti-phase tone, which is not what
            // a per-band stereo view is meant to show.
            static juce::Random bedRandom { 20261127 };
            const float bedCommon = 0.04f * (bedRandom.nextFloat() * 2.0f - 1.0f);
            const float bedL = bedCommon + 0.04f * (bedRandom.nextFloat() * 2.0f - 1.0f);
            const float bedR = bedCommon + 0.04f * (bedRandom.nextFloat() * 2.0f - 1.0f);

            buffer.setSample (0, i, low + mid + high + bedL);
            buffer.setSample (1, i, low - mid + 0.8f * high + bedR);
        }
    }

    // Update plumbing: version comparison and the daily throttle.
    bool testUpdateLogic()
    {
        const bool newerOk = isNewerVersion ("1.2.1", "1.2.0")
                             && isNewerVersion ("v1.3", "1.2.0")
                             && isNewerVersion ("2.0", "1.9.9")
                             && ! isNewerVersion ("1.2.0", "1.2.0")
                             && ! isNewerVersion ("1.1.9", "1.2.0")
                             && ! isNewerVersion (juce::String(), "1.2.0");

        updateState::State never;
        const bool staleOk = updateState::isStale (never);

        updateState::State recent;
        recent.lastCheckSeconds = juce::Time::currentTimeMillis() / 1000 - 3600;
        const bool freshOk = ! updateState::isStale (recent);

        updateState::State old;
        old.lastCheckSeconds = juce::Time::currentTimeMillis() / 1000 - 25 * 3600;
        const bool oldOk = updateState::isStale (old);

        const juce::String notes =
            "## 1.5.1\n\n"
            "- **GENRES** moves to the spectrum header\n"
            "  and is opt-in under Experimental\n"
            "- RESET now keeps the REF file\n"
            "- [Direct download](https://example.com/x.pkg) for this OS\n"
            "- Fourth tasty line\n"
            "- This one is beyond the four-line limit\n";

        const auto highlights = parseUpdateHighlights (notes);
        const bool highlightsOk = highlights.size() == 4
                                  && highlights[0] == "GENRES moves to the spectrum header and is opt-in under Experimental"
                                  && highlights[1] == "RESET now keeps the REF file"
                                  && highlights[2].startsWith ("Direct download for this OS");

        updateState::State cached;
        cached.latestVersion = "99.0.0";
        cached.notes = notes;
        cached.downloadUrl = "https://example.com/x.pkg";
        cached.releasePage = "https://example.com/release";
        const auto cachedInfo = updateInfoFromState (cached);
        const bool cachedOk = cachedInfo.available
                              && cachedInfo.highlights.size() == 4
                              && cachedInfo.downloadUrl.isNotEmpty();

        const bool ok = newerOk && staleOk && freshOk && oldOk && highlightsOk && cachedOk;

        std::printf ("update logic: compare %s, throttle %s, highlights %s: %s\n",
                     newerOk ? "ok" : "FAIL",
                     (staleOk && freshOk && oldOk) ? "ok" : "FAIL",
                     (highlightsOk && cachedOk) ? "ok" : "FAIL",
                     ok ? "ok" : "FAIL");
        return ok;
    }

    // Offline report: a known sine gives a predictable integrated loudness, and
    // the PDF must come out as a valid file.
    bool testTrackReport (const juce::File& scratchDir)
    {
        const double sr = 48000.0;
        const double seconds = 8.0;
        const int n = (int) (sr * seconds);

        juce::AudioBuffer<float> audio (2, n);

        juce::Random harmonics (20261127);
        float pinkL = 0.0f, pinkR = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            const double t = (double) i / sr;
            // -23 dBFS for 4 s, then -8 dBFS for 2 s, then -30 dBFS.
            const float gain = t < 4.0 ? 0.0708f : (t < 6.0 ? 0.398f : 0.0316f);

            // A few harmonics and a quiet bed, so the report's spectrum looks
            // like music instead of a single spike, without changing the
            // loudness the assertions expect.
            const float fundamental = (float) std::sin (2.0 * pi * 1000.0 * t);
            const float second = 0.30f * (float) std::sin (2.0 * pi * 2000.0 * t + 0.7);
            const float third = 0.12f * (float) std::sin (2.0 * pi * 3000.0 * t + 1.9);
            // One-pole filtered noise: a sloped bed across the spectrum, so the
            // report's average spectrum reads like a mix instead of one spike.
            pinkL = 0.92f * pinkL + 0.08f * (harmonics.nextFloat() * 2.0f - 1.0f);
            pinkR = 0.92f * pinkR + 0.08f * (harmonics.nextFloat() * 2.0f - 1.0f);
            const float bed = 0.9f * pinkL;
            const float bedWide = 0.9f * pinkR;

            const float value = gain * (0.62f * (fundamental + second + third) + 1.2f * bed);
            const float wide = gain * (0.62f * (fundamental + 0.8f * second + third)
                                       + 1.2f * bedWide);

            audio.setSample (0, i, value);
            audio.setSample (1, i, wide);
        }

        const auto wav = scratchDir.getChildFile ("mix.wav");
        wav.deleteFile();

        {
            juce::WavAudioFormat format;
            std::unique_ptr<juce::FileOutputStream> stream (wav.createOutputStream());

            if (stream == nullptr)
                return false;

            std::unique_ptr<juce::AudioFormatWriter> writer (
                format.createWriterFor (stream.get(), sr, 2, 24, {}, 0));

            if (writer == nullptr)
                return false;

            stream.release();
            writer->writeFromAudioSampleBuffer (audio, 0, n);
        }

        const auto report = analyzeTrackFile (wav, -14.0f, 720.0);

        const auto pdfFile = scratchDir.getChildFile ("mix-report.pdf");
        const bool pdfOk = writeTrackReportPdf (report, nullptr, pdfFile, "test");

        char head[4] {};
        {
            juce::FileInputStream in (pdfFile);
            in.read (head, 4);
        }

        const bool headerOk = std::memcmp (head, "%PDF", 4) == 0;

        // Gated integrated loudness lands between the quiet and the loud
        // section; the true peak tracks the loud burst. The windows are wide
        // on purpose: this guards the measurement path, not a magic number.
        const bool loudnessOk = report.integratedLufs > -16.0f && report.integratedLufs < -11.0f;
        const bool peakOk = report.truePeakDbtp > -10.0f && report.truePeakDbtp < -5.0f;
        const bool excursionOk = report.excursionCount >= 1 && report.timeAboveTarget > 1.0;

        // The average spectrum must peak at the test tone.
        int peakBin = 0;
        for (int i = 0; i < SpectrumAnalyzer::numBins; ++i)
            if (report.spectrum[(size_t) i] > report.spectrum[(size_t) peakBin])
                peakBin = i;

        const float peakHz = 20.0f * std::pow (1000.0f, (float) peakBin / 511.0f);
        const bool spectrumOk = report.spectrum[(size_t) peakBin] > -50.0f
                                && peakHz > 800.0f && peakHz < 1250.0f;

        const auto longName = scratchDir.getChildFile (
            "client-session-2026-11-final-master-v12-bounced-44k1-24bit-approved.wav");
        longName.deleteFile();
        wav.copyFileTo (longName);

        const auto longReport = analyzeTrackFile (longName, -14.0f, 720.0);
        const auto longPdf = scratchDir.getChildFile ("report-long-name.pdf");
        const bool longNameOk = writeTrackReportPdf (longReport, nullptr, longPdf, "test");

        const bool ok = report.ok && pdfOk && headerOk && loudnessOk && peakOk
                        && excursionOk && spectrumOk && longNameOk;

        std::printf ("track report: integrated %.2f LUFS, LRA %.1f, PLR %.1f, TP %.1f dBTP, "
                     "%d passages, spectrum %s, pdf %s: %s\n",
                     report.integratedLufs, report.lraLu, report.plrLu, report.truePeakDbtp,
                     report.excursionCount, spectrumOk ? "ok" : "FAIL", headerOk ? "ok" : "FAIL",
                     ok ? "ok" : "FAIL");
        return ok;
    }

    // Correlation and side/mid maths: identical channels must read +1 and the
    // side at the floor, inverted must read -1, decorrelated must read near 0.
    bool testStereoField()
    {
        const double sr = 48000.0;
        const int n = 4096;

        auto measure = [&] (int mode, float& corr, float& sideMid)
        {
            StereoFieldAnalyzer a;
            a.setFftSize (4096);
            a.prepare (sr);

            std::vector<float> l ((size_t) n), r ((size_t) n);
            juce::Random rng (7);

            for (int i = 0; i < n; ++i)
            {
                const float tone = 0.3f * (float) std::sin (2.0 * pi * 1000.0 * (double) i / sr);
                l[(size_t) i] = tone;
                r[(size_t) i] = mode == 0 ? tone
                             : mode == 1 ? -tone
                                         : 0.3f * (rng.nextFloat() * 2.0f - 1.0f);
            }

            a.push (l.data(), r.data(), n);
            a.update();

            int bin = 0;
            for (int b = 0; b < StereoFieldAnalyzer::numBins; ++b)
                if (a.frequencyForBin (b) < 1000.0f)
                    bin = b;

            corr = a.correlation()[(size_t) bin];
            sideMid = a.sideMid()[(size_t) bin];
        };

        float corrMono = 0.0f, sideMono = 0.0f;
        float corrInvert = 0.0f, sideInvert = 0.0f;
        float corrRandom = 0.0f, sideRandom = 0.0f;

        measure (0, corrMono, sideMono);
        measure (1, corrInvert, sideInvert);
        measure (2, corrRandom, sideRandom);

        // Broadband bed like the snapshot material: corr should sit near 0.5.
        float corrBed = 0.0f, sideBed = 0.0f;
        {
            StereoFieldAnalyzer bed;
            bed.setFftSize (4096);
            bed.prepare (sr);

            juce::Random rng (20261127);
            std::vector<float> l ((size_t) n), r ((size_t) n);

            for (int i = 0; i < n; ++i)
            {
                const float common = 0.05f * (rng.nextFloat() * 2.0f - 1.0f);
                l[(size_t) i] = common + 0.05f * (rng.nextFloat() * 2.0f - 1.0f);
                r[(size_t) i] = common + 0.05f * (rng.nextFloat() * 2.0f - 1.0f);
            }

            for (int k = 0; k < 20; ++k)
            {
                bed.push (l.data(), r.data(), n);
                bed.update();
            }

            int bin = 0;
            for (int b = 0; b < StereoFieldAnalyzer::numBins; ++b)
                if (bed.frequencyForBin (b) < 1000.0f)
                    bin = b;

            corrBed = bed.correlation()[(size_t) bin];
            sideBed = bed.sideMid()[(size_t) bin];

        }

        std::printf ("stereo bed: corr %.2f S/M %.1f dB\n", corrBed, sideBed);

        const bool ok = corrMono > 0.95f
                        && sideMono < -30.0f
                        && corrInvert < -0.95f
                        && std::abs (corrRandom) < 0.25f;

        std::printf ("stereo field: mono %.2f/%.1f dB, inverted %.2f/%.1f dB, random %.2f/%.1f dB: %s\n",
                     corrMono, sideMono, corrInvert, sideInvert, corrRandom, sideRandom,
                     ok ? "ok" : "FAIL");
        return ok;
    }

    // Keeps audio flowing into the processor while the message loop runs, so
    // the meters show real values in the snapshot instead of -100 dB.
    struct Feeder final : juce::Timer
    {
        Feeder (LudensScopeProcessor& p, juce::AudioBuffer<float>& b, juce::MidiBuffer& m)
            : processor (p), buffer (b), midi (m) {}

        void timerCallback() override
        {
            for (int i = 0; i < 8; ++i)
            {
                renderTestSignal (buffer, blockIndex);
                ++blockIndex;
                processor.processBlock (buffer, midi);
            }
        }


        LudensScopeProcessor& processor;
        juce::AudioBuffer<float>& buffer;
        juce::MidiBuffer& midi;
        int blockIndex = 400;
    };

    double relativeLuminance (juce::Colour colour)
    {
        const auto linear = [] (juce::uint8 value)
        {
            const double c = (double) value / 255.0;
            return c <= 0.04045 ? c / 12.92 : std::pow ((c + 0.055) / 1.055, 2.4);
        };

        return 0.2126 * linear (colour.getRed())
             + 0.7152 * linear (colour.getGreen())
             + 0.0722 * linear (colour.getBlue());
    }

    double contrastRatio (juce::Colour a, juce::Colour b)
    {
        const double la = relativeLuminance (a);
        const double lb = relativeLuminance (b);
        return (std::max (la, lb) + 0.05) / (std::min (la, lb) + 0.05);
    }

    struct AnalysisLayout
    {
        juce::Rectangle<int> spectrum, waterfall, loudness, vu, vector, scope, strip;
        bool stripVisible = false;
        bool origVisible = false;
        bool refVisible = false;
    };

    AnalysisLayout readAnalysisLayout (LudensScopeEditor& editor)
    {
        AnalysisLayout out;

        for (auto* child : editor.getChildren())
        {
            if (auto* v = dynamic_cast<SpectrumView*> (child))      out.spectrum = child->getBounds();
            if (auto* v = dynamic_cast<SpectrogramView*> (child))   out.waterfall = child->getBounds();
            if (auto* v = dynamic_cast<MeterPanel*> (child))        out.loudness = child->getBounds();
            if (auto* v = dynamic_cast<VuMeterView*> (child))       out.vu = child->getBounds();
            if (auto* v = dynamic_cast<VectorScopeView*> (child))   out.vector = child->getBounds();
            if (auto* v = dynamic_cast<OscilloscopeView*> (child))  out.scope = child->getBounds();
            if (auto* v = dynamic_cast<ReferenceStrip*> (child))
            {
                out.stripVisible = child->isVisible();
                out.strip = child->getBounds();
            }

            if (auto* button = dynamic_cast<juce::TextButton*> (child))
            {
                if (button->getButtonText() == "ORIG") out.origVisible = button->isVisible();
                if (button->getButtonText() == "REF")  out.refVisible = button->isVisible();
            }
        }

        return out;
    }

    bool testLiteLayout (bool writePreview)
    {
        // An empty licence directory forces LITE without touching real keys.
        const auto emptyDir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                  .getChildFile ("ludensscope-lite-layout-test");
        emptyDir.deleteRecursively();
        emptyDir.createDirectory();
        LudensScopeLicence::setLicenceDirectoryForTesting (emptyDir);

        LudensScopeProcessor processor;
        processor.setPlayConfigDetails (2, 2, 48000.0, 512);
        processor.prepareToPlay (48000.0, 512);

        LudensScopeLicence::setTestingUnlock (true);
        std::unique_ptr<LudensScopeEditor> pro (dynamic_cast<LudensScopeEditor*> (processor.createEditor()));
        pro->setSize (1060, 700);
        pro->setUiScalePercent (100);
        const auto full = readAnalysisLayout (*pro);

        LudensScopeLicence::setTestingUnlock (false);
        std::unique_ptr<LudensScopeEditor> lite (dynamic_cast<LudensScopeEditor*> (processor.createEditor()));
        lite->setSize (1060, 700);
        lite->setUiScalePercent (100);
        const auto small = readAnalysisLayout (*lite);

        // At 100% the strip is 100 px plus a 10 px gap.
        constexpr int reclaimed = 110;

        const bool proIntact = full.stripVisible && full.origVisible && full.refVisible;
        const bool liteHidden = ! small.stripVisible && ! small.origVisible && ! small.refVisible;
        // The bottom band now carries VU, the stereo image and the waterfall,
        // and its height is the reference strip's height in both modes.
        const bool rowMatchesStrip = full.vu.getHeight() == full.strip.getHeight()
                                  && full.vector.getHeight() == full.vu.getHeight()
                                  && full.waterfall.getHeight() == full.vu.getHeight()
                                  && full.vu.getY() == full.waterfall.getY();
        const bool scopesKeptSize = small.vu.getHeight() == full.vu.getHeight()
                                 && small.vector.getHeight() == full.vector.getHeight()
                                 && small.waterfall.getHeight() == full.waterfall.getHeight();
        const bool scopesDropped = small.vu.getY() - full.vu.getY() == reclaimed
                                 && small.vector.getY() == small.vu.getY()
                                 && small.waterfall.getY() == small.vu.getY();
        // The oscilloscope is the resizable box under the spectrum now.
        const bool analysisGrew = small.loudness.getHeight() - full.loudness.getHeight() == reclaimed
                               && small.spectrum.getHeight() > full.spectrum.getHeight()
                               && small.scope.getHeight() > full.scope.getHeight();
        const bool splitKept = small.spectrum.getHeight() + small.scope.getHeight()
                             - full.spectrum.getHeight() - full.scope.getHeight() == reclaimed;

        if (writePreview)
        {
            const auto image = lite->createComponentSnapshot (lite->getLocalBounds(), true, 1.0f);
            juce::File out = snapshotFile ("qa-lite-layout.png");
            out.deleteFile();

            if (auto stream = std::unique_ptr<juce::FileOutputStream> (out.createOutputStream()))
            {
                juce::PNGImageFormat png;
                png.writeImageToStream (image, *stream);
                std::printf ("wrote %s (%dx%d)\n", out.getFullPathName().toRawUTF8(),
                             image.getWidth(), image.getHeight());
            }
        }

        const bool ok = proIntact && liteHidden && rowMatchesStrip && scopesKeptSize
                     && scopesDropped && analysisGrew && splitKept;
        std::printf ("lite layout: %s (strip %d->%d, fft %d->%d, loudness %d->%d)\n",
                     ok ? "ok" : "FAIL",
                     full.stripVisible, small.stripVisible,
                     full.spectrum.getHeight() + full.scope.getHeight(),
                     small.spectrum.getHeight() + small.scope.getHeight(),
                     full.loudness.getHeight(), small.loudness.getHeight());

        LudensScopeLicence::setTestingUnlock (true);
        return ok;
    }
}


    bool testGenreSleeve()
    {
        bool ok = true;
        int profilesChecked = 0;

        for (int i = 0; i < genreprofiles::count(); ++i)
        {
            const auto* profile = genreprofiles::all[i];

            if (profile == nullptr)
            {
                ok = false;
                continue;
            }

            double sum = 0.0;
            int count = 0;

            for (int bin = 0; bin < 512; ++bin)
            {
                const float hz = genresleeve::binFrequency (bin);

                if (hz < genresleeve::anchorLowHz || hz > genresleeve::anchorHighHz)
                    continue;

                sum += profile->median[(size_t) bin];
                ++count;
            }

            if (count <= 0)
            {
                ok = false;
                continue;
            }

            const float mean = (float) (sum / (double) count);
            ok = ok && std::abs (genresleeve::profileMeanDb (*profile) - mean) < 1.0e-3f;
            ++profilesChecked;
        }

        // The band-to-display conversion is -3 dB/oct around 1 kHz and its mean
        // over 100 Hz - 10 kHz is zero, which keeps the anchor statistic valid.
        double correctionSum = 0.0;
        int correctionCount = 0;

        for (int bin = 0; bin < 512; ++bin)
        {
            const float hz = genresleeve::binFrequency (bin);

            if (hz < genresleeve::anchorLowHz || hz > genresleeve::anchorHighHz)
                continue;

            correctionSum += genresleeve::bandToDisplayDb (hz);
            ++correctionCount;
        }

        const float correctionMean = correctionCount > 0
                                         ? (float) (correctionSum / (double) correctionCount)
                                         : 1.0f;

        const float pivot = genresleeve::gainDb (genresleeve::defaultRangeIndex, 0, 1000.0f);
        const float range6 = genresleeve::gainDb (3, 0, 440.0f);
        const float tilt3 = genresleeve::gainDb (genresleeve::defaultRangeIndex, 2, 10000.0f);
        const float tiltedPivot = genresleeve::gainDb (2, 4, 1000.0f);

        ok = ok && profilesChecked == genreprofiles::count()
                && std::abs (genresleeve::bandToDisplayDb (1000.0f)) < 1.0e-4f
                && std::abs (genresleeve::bandToDisplayDb (100.0f) - 10.0f) < 1.0e-3f
                && std::abs (genresleeve::bandToDisplayDb (10000.0f) + 10.0f) < 1.0e-3f
                && std::abs (correctionMean) < 0.05f
                && std::abs (pivot) < 1.0e-4f
                && std::abs (range6 - 6.0f) < 1.0e-4f
                && std::abs (tilt3 + 3.0f * std::log2 (10.0f)) < 1.0e-3f
                && std::abs (tiltedPivot) < 1.0e-4f;

        // Out-of-range indices clamp instead of indexing past the tables.
        ok = ok && genresleeve::clampRange (-5) == genresleeve::defaultRangeIndex
                && genresleeve::clampRange (99) == 4
                && genresleeve::clampSlope (-1) == genresleeve::defaultSlopeIndex
                && genresleeve::clampSlope (99) == 4;

        std::printf ("genre sleeve: %s\n", ok ? "ok" : "FAIL");
        return ok;
    }

    bool testReferenceRateParity()
    {
        // A 44.1 kHz reference loaded into a 48 kHz session used to report its
        // loop markers and saved position at the device rate, so changing the
        // device sample rate moved them. Seconds must follow the file's rate.
        LudensScopeProcessor processor;
        processor.setPlayConfigDetails (2, 2, 48000.0, 512);
        processor.prepareToPlay (48000.0, 512);

        auto audio = std::make_unique<juce::AudioBuffer<float>> (2, 44100);
        audio->clear();
        audio->setSample (0, 22050, 0.5f);
        audio->setSample (1, 22050, 0.5f);
        processor.setReferenceAudio (std::move (audio), -16.0f, 44100.0);

        processor.setReferenceLoopRange (0.25, 0.5);
        processor.setReferencePositionSeconds (0.3);

        const auto check = [&processor]()
        {
            const auto settings = processor.getReferenceSettings();

            return std::abs (processor.referenceLoopStartSeconds() - 0.25) < 1.0e-4
                && std::abs (processor.referenceLoopEndSeconds() - 0.5) < 1.0e-4
                && std::abs (settings.loopStart - 0.25) < 1.0e-4
                && std::abs (settings.loopEnd - 0.5) < 1.0e-4
                && std::abs (settings.position - 0.3) < 1.0e-4;
        };

        bool ok = check();

        for (const double deviceRate : { 44100.0, 96000.0 })
        {
            processor.setPlayConfigDetails (2, 2, deviceRate, 512);
            processor.prepareToPlay (deviceRate, 512);
            ok = ok && check();
        }

        std::printf ("reference rate parity: %s\n", ok ? "ok" : "FAIL");
        return ok;
    }

bool testAverageTimeCurve()
{
    // Average time must keep tracking the signal, just slowly. A curve that
    // stops moving when the mode is on is the reported "freeze".
    LudensScopeProcessor processor;
    processor.setPlayConfigDetails (2, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);

    auto* editor = new LudensScopeEditor (processor);
    editor->setAverageTimeForTesting (2);   // 3 s

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    double phase = 0.0;
    float first = 0.0f, last = 0.0f, lastLive = 0.0f;
    float previous = 0.0f;
    bool moved = false;

    for (int block = 0; block < 600; ++block)
    {
        // A second of loud, then a second of quiet: the averaged curve has to
        // follow the drop, just slowly.
        const float amp = block < 300 ? 0.7f : 0.02f;

        for (int i = 0; i < 512; ++i)
        {
            phase += 2.0 * pi * 1000.0 / 48000.0;
            const float s = amp * (float) std::sin (phase);
            buffer.setSample (0, i, s);
            buffer.setSample (1, i, s);
        }

        processor.processBlock (buffer, midi);
        editor->timerCallback();

        const float shown = editor->averageCurveDbForTesting (290);

        if (block == 299) first = shown;            // end of the loud second
        if (block > 299 && std::abs (shown - previous) > 0.05f) moved = true;
        previous = shown;
        last = shown;
        lastLive = editor->liveDbForTesting (290);
    }

    const bool ok = moved && last < first - 3.0f && last > lastLive + 1.0f;
    std::printf ("average time tracks: loud %.1f quiet %.1f live %.1f (%s)\n",
                 first, last, lastLive, ok ? "ok" : "FAIL");

    delete editor;
    return ok;
}

int main (int argc, char** argv)
{
    // The UI snapshot exercises the FULL feature set; the licence logic is
    // tested separately below.
    LudensScopeLicence::setTestingUnlock (true);
    juce::ScopedJuceInitialiser_GUI init;

    LudensScopeProcessor processor;
    processor.setPlayConfigDetails (2, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);

    // Reference file: write a 2 s 1 kHz wav, analyse it, and load it into the
    // player near the end of the snapshot loop.
    juce::File referenceFile (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                  .getChildFile ("ludensscope-reference-test.wav"));
    bool referenceOk = false;
    ReferenceAnalysis referenceAnalysis;

    {
        referenceFile.deleteFile();

        juce::WavAudioFormat wavFormat;
        std::unique_ptr<juce::OutputStream> referenceStream =
            std::make_unique<juce::FileOutputStream> (referenceFile);
        std::unique_ptr<juce::AudioFormatWriter> writer (
            wavFormat.createWriterFor (referenceStream,
                                       juce::AudioFormatWriterOptions{}
                                           .withSampleRate (48000.0)
                                           .withNumChannels (2)
                                           .withBitsPerSample (16)));

        if (writer != nullptr)
        {
            juce::AudioBuffer<float> sine (2, 96000);

            for (int i = 0; i < sine.getNumSamples(); ++i)
            {
                const float value = 0.5f * (float) std::sin (2.0 * pi * 1000.0 * (double) i / 48000.0);
                sine.setSample (0, i, value);
                sine.setSample (1, i, value);
            }

            writer->writeFromAudioSampleBuffer (sine, 0, sine.getNumSamples());
        }
    }

    // A separate, musical reference for the screenshot: the strip should show
    // a real waveform envelope, not the flat band of a continuous sine.
    juce::File displayReferenceFile (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                         .getChildFile ("ludensscope-reference-display.wav"));

    // `LUDENSCOPE_REF_PREVIEW=/path/track.flac` renders the previews against a
    // real master instead of the synthetic loop. Used when calibrating the
    // genre sleeve against the user's own references; CI runs without it.
    const char* previewRefPath = std::getenv ("LUDENSCOPE_REF_PREVIEW");
    const juce::File previewReference (previewRefPath != nullptr
                                           ? juce::String::fromUTF8 (previewRefPath)
                                           : juce::String());

    if (previewReference.existsAsFile())
        displayReferenceFile = previewReference;
    else
        displayReferenceFile.deleteFile();

    if (! previewReference.existsAsFile())
    {
        juce::WavAudioFormat wavFormat;
        std::unique_ptr<juce::OutputStream> displayStream =
            std::make_unique<juce::FileOutputStream> (displayReferenceFile);
        std::unique_ptr<juce::AudioFormatWriter> writer (
            wavFormat.createWriterFor (displayStream,
                                       juce::AudioFormatWriterOptions{}
                                           .withSampleRate (48000.0)
                                           .withNumChannels (2)
                                           .withBitsPerSample (16)));

        if (writer != nullptr)
        {
            juce::AudioBuffer<float> music (2, 96000);
            juce::Random bedNoise (0x4c55444e);

            for (int i = 0; i < music.getNumSamples(); ++i)
            {
                const double t = (double) i / 48000.0;
                const float low = 0.30f * (float) std::sin (2.0 * pi * 70.0 * t);
                const float mid = 0.18f * (float) std::sin (2.0 * pi * 950.0 * t);
                const float env = 0.15f + 0.85f * (0.5f + 0.5f * (float) std::sin (2.0 * pi * 1.3 * t));
                const float high = 0.10f * env * (float) std::sin (2.0 * pi * 9000.0 * t);
                // A little broadband bed keeps the displayed reference curve
                // from collapsing onto the plot floor between the test tones.
                const float bed = 0.030f * (bedNoise.nextFloat() * 2.0f - 1.0f) * env;
                music.setSample (0, i, low + mid + high + bed);
                music.setSample (1, i, low - 0.8f * mid + 0.7f * high - 0.7f * bed);
            }

            writer->writeFromAudioSampleBuffer (music, 0, music.getNumSamples());
        }
    }

    if (referenceFile.existsAsFile())
    {
        referenceAnalysis = analyzeReferenceFile (referenceFile);

        if (referenceAnalysis.ok)
        {
            int bestBin = 0;

            for (int i = 1; i < SpectrumAnalyzer::numBins; ++i)
                if (referenceAnalysis.levels[(size_t) i] > referenceAnalysis.levels[(size_t) bestBin])
                    bestBin = i;

            const bool percentilesOk = referenceAnalysis.levelsLow[289]
                                        <= referenceAnalysis.levelsMid[289] + 1.0e-3f
                                     && referenceAnalysis.levelsMid[289]
                                        <= referenceAnalysis.levelsHigh[289] + 1.0e-3f;
            std::printf ("reference percentiles p10/p50/p90: %.1f / %.1f / %.1f (%s)\n",
                         (double) referenceAnalysis.levelsLow[289],
                         (double) referenceAnalysis.levelsMid[289],
                         (double) referenceAnalysis.levelsHigh[289],
                         percentilesOk ? "ok" : "FAIL");
            std::printf ("reference peak bin %d, LUFS %.2f, samples %d\n",
                         bestBin, referenceAnalysis.lufs,
                         referenceAnalysis.audio != nullptr
                             ? referenceAnalysis.audio->getNumSamples() : 0);

            referenceOk = std::abs (bestBin - 290) <= 4
                          && referenceAnalysis.audio != nullptr
                          && referenceAnalysis.audio->getNumSamples() == 96000
                          && std::abs (referenceAnalysis.lufs + 6.0f) <= 0.6f;
        }
    }

    // Mono reference: the same sine in one channel must measure ~3.01 dB
    // below the dual-mono stereo file (no double counting in LUFS).
    juce::File monoReferenceFile (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                      .getChildFile ("ludensscope-reference-mono-test.wav"));
    monoReferenceFile.deleteFile();

    {
        juce::WavAudioFormat wavFormat;
        std::unique_ptr<juce::OutputStream> monoStream =
            std::make_unique<juce::FileOutputStream> (monoReferenceFile);
        std::unique_ptr<juce::AudioFormatWriter> writer (
            wavFormat.createWriterFor (monoStream,
                                       juce::AudioFormatWriterOptions{}
                                           .withSampleRate (48000.0)
                                           .withNumChannels (1)
                                           .withBitsPerSample (16)));

        if (writer != nullptr)
        {
            juce::AudioBuffer<float> sine (1, 96000);

            for (int i = 0; i < sine.getNumSamples(); ++i)
                sine.setSample (0, i, 0.5f * (float) std::sin (2.0 * pi * 1000.0 * (double) i / 48000.0));

            writer->writeFromAudioSampleBuffer (sine, 0, sine.getNumSamples());
        }
    }

    const auto monoReferenceAnalysis = analyzeReferenceFile (monoReferenceFile);
    const bool monoReferenceOk = monoReferenceAnalysis.ok && referenceAnalysis.ok
                                 && std::abs ((referenceAnalysis.lufs - monoReferenceAnalysis.lufs)
                                              - 3.01f) < 0.2f
                                 && std::abs (monoReferenceAnalysis.lufs + 9.0f) < 0.8f;

    std::printf ("mono reference LUFS %.2f vs stereo %.2f (delta %.2f) %s\n",
                 (double) monoReferenceAnalysis.lufs, (double) referenceAnalysis.lufs,
                 (double) (referenceAnalysis.lufs - monoReferenceAnalysis.lufs),
                 monoReferenceOk ? "ok" : "FAIL");
    monoReferenceFile.deleteFile();

    juce::Timer::callAfterDelay (7000, [&processor, &referenceAnalysis, &referenceFile]
    {
        const float lufs = referenceAnalysis.lufs;
        processor.setReferenceAudio (std::move (referenceAnalysis.audio), lufs, 48000.0);
        processor.setReferenceCurveInfo (referenceFile.getFullPathName(),
                                         referenceAnalysis.levels.data(), true);
        processor.setReferenceGainDb (0.0f);
        processor.setReferencePlaying (true);
        processor.setReferenceAudible (true);
    });

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;

    for (int block = 0; block < 400; ++block)
    {
        renderTestSignal (buffer, block);
        processor.processBlock (buffer, midi);
    }

    const auto scratchDir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("ludensscope-report-test");
    scratchDir.createDirectory();

    const bool trackReportOk = testTrackReport (scratchDir);
    const bool updateLogicOk = testUpdateLogic();

    const bool stereoFieldOk = testStereoField();

    std::printf ("momentary %.2f LUFS, integrated %.2f LUFS\n",
                 processor.momentaryLufs(), processor.integratedLufs());

    // The editor must load the globally saved theme in its constructor.
    const auto themeFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                               .getChildFile ("ludensscope-theme-test.txt");
    themeFile.deleteFile();
    theme::setSettingsFileForTesting (themeFile);
    theme::saveTheme (4);

    // PRO view flags come from the saved project state, so set them before the
    // editor is built: the stereo field needs live data from the feeder below.
    {
        auto view = processor.getViewSettings();
        view.stereoField = 1;
        view.sideCurve = 1;
        view.genreProfile = 0;
        view.experimentalGenres = 1;
        processor.setViewSettings (view);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    const bool themeLoaded = theme::getTheme() == 4;

    theme::setSettingsFileForTesting (juce::File());
    themeFile.deleteFile();

    std::printf ("theme load from settings: %s\n", themeLoaded ? "ok" : "FAIL");
    editor->setSize (1060, 700);

    // The editor restores the persisted active slot. Pin slot A before the
    // delayed reference load so both A and B are populated deterministically.
    processor.switchReferenceSlot (0);

    juce::Timer::callAfterDelay (7200, [&processor, &referenceFile, &editor]
    {
        processor.switchReferenceSlot (1);

        if (auto* ludens = dynamic_cast<LudensScopeEditor*> (editor.get()))
        {
            ludens->handleDroppedFile (referenceFile, false);
        }
    });

    Feeder feeder (processor, buffer, midi);
    feeder.startTimerHz (120);

    juce::Timer::callAfterDelay (7500, []
    {
        juce::MessageManager::getInstance()->stopDispatchLoop();
    });

    juce::MessageManager::getInstance()->runDispatchLoop();
    feeder.stopTimer();

    auto* scopeEditor = dynamic_cast<LudensScopeEditor*> (editor.get());

    if (scopeEditor != nullptr)
    {
        scopeEditor->setInterfaceTheme (0);
        scopeEditor->setExperimentalGenresForTesting (true);

        // A stale saved UI state must not decide the preview: the REF curve is
        // opt-in and off by default, so keep it off until the genre shots.
        scopeEditor->setShowReferenceCurveForTesting (false);
    }
    const bool slotBLoaded = scopeEditor != nullptr
        && processor.getActiveReferenceSlot() == 1
        && processor.getReferenceSettings().valid
        && processor.hasReferenceAudio()
        && scopeEditor->isReferenceCurveVisible();
    std::printf ("reference slot B load: %s\n", slotBLoaded ? "ok" : "FAIL");

    processor.switchReferenceSlot (0);

    // Both reference slots hold the same test file now and switch back.
    processor.switchReferenceSlot (1);
    const bool slotB = processor.getActiveReferenceSlot() == 1
        && processor.hasReferenceAudio()
        && processor.getReferenceSettings().valid
        && processor.getReferenceSettings().path == referenceFile.getFullPathName();
    processor.switchReferenceSlot (0);
    const bool slotABack = processor.getActiveReferenceSlot() == 0
        && processor.hasReferenceAudio()
        && processor.getReferenceSettings().valid
        && processor.getReferenceSettings().path == referenceFile.getFullPathName();
    processor.switchReferenceSlot (1);

    const bool slotsOk = slotB && slotABack;
    std::printf ("reference slots: %s\n", slotsOk ? "ok" : "FAIL");

    // Reference transport: REF source must not auto-play, PLAY is play/pause,
    // STOP keeps the position, and MIRROR is the only automatic mode.
    ReferenceStrip* transportStrip = nullptr;
    juce::TextButton* origSource = nullptr;
    juce::TextButton* refSource = nullptr;

    for (auto* child : editor->getChildren())
    {
        if (auto* strip = dynamic_cast<ReferenceStrip*> (child))
            transportStrip = strip;

        if (auto* button = dynamic_cast<juce::TextButton*> (child))
        {
            if (button->getButtonText() == "ORIG") origSource = button;
            if (button->getButtonText() == "REF")  refSource = button;
        }
    }

    bool refNoAutoPlay = false;
    bool playPauseOk = false;
    bool stopKeepsPositionOk = false;
    bool mirrorTransportOk = false;
    bool origKeepsPlayingOk = false;
    bool refRestoresAudibleOk = false;
    bool loopClearOk = false;

    if (transportStrip != nullptr && origSource != nullptr && refSource != nullptr)
    {
        processor.setReferenceMonitor (false);
        processor.setReferencePlaying (false);
        processor.setReferenceAudible (false);

        refSource->onClick();
        refNoAutoPlay = processor.isReferenceMonitoring()
                     && ! processor.isReferencePlaying();

        processor.setReferencePositionSeconds (0.25);
        transportStrip->onPlay();
        const bool firstPlay = processor.isReferencePlaying()
                            && processor.isReferenceAudible();

        origSource->onClick(); // ORIG: reference keeps running, DAW is heard
        origKeepsPlayingOk = processor.isReferencePlaying()
                          && ! processor.isReferenceAudible()
                          && ! processor.isReferenceMonitoring();

        refSource->onClick(); // REF again: same transport becomes audible
        refRestoresAudibleOk = processor.isReferencePlaying()
                            && processor.isReferenceAudible()
                            && processor.isReferenceMonitoring();

        transportStrip->onPlay(); // pause
        const bool paused = ! processor.isReferencePlaying()
                         && ! processor.isReferenceAudible();
        const auto pausedPosition = processor.referencePositionSamples();

        transportStrip->onPlay(); // resume
        const bool resumed = processor.isReferencePlaying();

        transportStrip->onStop();
        stopKeepsPositionOk = firstPlay && paused && resumed
                           && ! processor.isReferencePlaying()
                           && ! processor.isReferenceAudible()
                           && processor.referencePositionSamples() == pausedPosition;

        playPauseOk = firstPlay && paused && resumed;

        // LOOP off clears the selected region; full-file play continues.
        processor.setReferenceLoop (true);
        processor.setReferenceLoopRange (0.5, 1.0);
        transportStrip->onLoop();
        const double duration = 48000.0 > 0.0
                                    ? (double) processor.referenceLengthSamples() / 48000.0 : 0.0;
        loopClearOk = ! processor.isReferenceLooping()
                   && processor.referenceLoopStartSeconds() < 1.0e-6
                   && std::abs (processor.referenceLoopEndSeconds() - duration) < 1.0e-3;

        transportStrip->onMirror();
        const bool mirrorOn = processor.isReferenceMirror()
                           && processor.isReferenceAudible()
                           && ! processor.isReferencePlaying();

        transportStrip->onPlay(); // manual PLAY leaves MIRROR and starts
        const bool playLeavesMirror = ! processor.isReferenceMirror()
                                   && processor.isReferencePlaying();

        transportStrip->onStop();
        mirrorTransportOk = mirrorOn && playLeavesMirror
                         && ! processor.isReferenceMirror()
                         && ! processor.isReferencePlaying();
    }

    processor.setReferenceMonitor (false);
    processor.setReferencePlaying (false);
    processor.setReferenceAudible (false);
    processor.setReferencePositionSeconds (0.0);
    processor.setReferenceLoop (true); // MIRROR test leaves it off

    std::printf ("reference transport: REF no auto-play %s, PLAY/PAUSE %s, STOP position %s, MIRROR %s, ORIG keeps playing %s, REF audible %s, LOOP clear %s\n",
                 refNoAutoPlay ? "ok" : "FAIL",
                 playPauseOk ? "ok" : "FAIL",
                 stopKeepsPositionOk ? "ok" : "FAIL",
                 mirrorTransportOk ? "ok" : "FAIL",
                 origKeepsPlayingOk ? "ok" : "FAIL",
                 refRestoresAudibleOk ? "ok" : "FAIL",
                 loopClearOk ? "ok" : "FAIL");

    // ORIG/REF source: with REF monitoring, a silent input must come out as
    // the reference playback and feed the analyser FIFO from it.
    processor.setReferenceMonitor (true);
    processor.setReferencePlaying (true);
    processor.setReferenceLoopRange (0.0, 0.1);
    processor.setReferencePositionSeconds (0.0);

    juce::AudioBuffer<float> sourceBuffer (2, 512);
    juce::MidiBuffer sourceMidi;
    sourceBuffer.clear();
    processor.processBlock (sourceBuffer, sourceMidi);

    float sourceL[512] = {}, sourceR[512] = {};
    const int sourceRead = processor.readSamples (sourceL, sourceR, 512);
    float sourcePeak = 0.0f;

    for (int i = 0; i < sourceRead; ++i)
        sourcePeak = juce::jmax (sourcePeak, std::abs (sourceL[i]), std::abs (sourceR[i]));

    const bool sourceOk = sourceRead > 0 && sourcePeak > 0.05f; // reference is a 0.5 sine
    processor.setReferenceMonitor (false);
    processor.setReferencePlaying (false);
    processor.setReferenceLoopRange (0.0,
        (double) processor.referenceLengthSamples() / 48000.0);
    processor.setReferencePositionSeconds (0.0);
    std::printf ("ORIG/REF source: %s (peak %.3f)\n", sourceOk ? "ok" : "FAIL", sourcePeak);

    // FREEZE holds the spectrum and waterfall only: the VU must keep moving.
    VuMeterView* vuView = nullptr;

    for (auto* child : editor->getChildren())
        if (auto* vu = dynamic_cast<VuMeterView*> (child))
        {
            vuView = vu;
            break;
        }

    bool vuFreezeOk = false;

    if (scopeEditor != nullptr && vuView != nullptr)
    {
        vuView->setRest();
        scopeEditor->keyPressed (juce::KeyPress ('f'));

        juce::AudioBuffer<float> freezeBuffer (2, 512);
        juce::MidiBuffer freezeMidi;

        for (int block = 0; block < 30; ++block)
        {
            renderTestSignal (freezeBuffer, 900 + block);
            processor.processBlock (freezeBuffer, freezeMidi);
            scopeEditor->timerCallback();
        }

        vuFreezeOk = vuView->getDisplayLevelL() > -19.0f;
        scopeEditor->keyPressed (juce::KeyPress ('f'));
    }

    std::printf ("VU while frozen: %s\n", vuFreezeOk ? "ok" : "FAIL");

    // Regression: a host writes silent audio blocks between audible ones.
    // They must not pin the needle or make the digits jump.
    bool vuSparseOk = false;

    if (scopeEditor != nullptr && vuView != nullptr)
    {
        vuView->setRest();

        juce::AudioBuffer<float> sparseBuffer (2, 512);
        juce::MidiBuffer sparseMidi;

        for (int block = 0; block < 30; ++block)
        {
            sparseBuffer.clear();

            if (block % 3 == 0)
                renderTestSignal (sparseBuffer, 900 + block);

            processor.processBlock (sparseBuffer, sparseMidi);
            scopeEditor->timerCallback();
        }

        vuSparseOk = vuView->getDisplayLevelL() > -19.0f
                  && std::abs (vuView->getNumericLevelL() - vuView->getDisplayLevelL()) < 0.05f;
    }

    std::printf ("VU with sparse audio: %s\n", vuSparseOk ? "ok" : "FAIL");

    // Once the ballistics have settled in silence, setLevels() must stop
    // reporting changes: that is what keeps the idle window from shimmering.
    bool vuIdleOk = false;

    if (vuView != nullptr)
    {
        bool stillMoving = true;

        for (int tick = 0; tick < 600 && stillMoving; ++tick)
            stillMoving = vuView->setLevels (0.0f, 0.0f, -18.0f, 1.0 / 30.0);

        vuIdleOk = ! stillMoving;
        vuView->setRest();
    }

    std::printf ("VU idle repaint: %s\n", vuIdleOk ? "ok" : "FAIL");

    // The VU shares the full row height with the stereo image, and ORIG/REF
    // span the whole height of the reference panel.
    VuMeterView* vuPanel = nullptr;
    VectorScopeView* stereoImage = nullptr;
    ReferenceStrip* refStrip = nullptr;
    int origHeight = 0, refHeight = 0;

    for (auto* child : editor->getChildren())
    {
        if (auto* vu = dynamic_cast<VuMeterView*> (child))     vuPanel = vu;
        if (auto* stereo = dynamic_cast<VectorScopeView*> (child)) stereoImage = stereo;
        if (auto* strip = dynamic_cast<ReferenceStrip*> (child)) refStrip = strip;

        if (auto* button = dynamic_cast<juce::TextButton*> (child))
        {
            if (button->getButtonText() == "ORIG") origHeight = button->getHeight();
            if (button->getButtonText() == "REF")  refHeight  = button->getHeight();
        }
    }

    const bool vuLayoutOk = vuPanel != nullptr && stereoImage != nullptr && refStrip != nullptr
                         && vuPanel->getWidth() > 0
                         && vuPanel->getHeight() == stereoImage->getHeight()
                         && origHeight > 0 && origHeight == refStrip->getHeight()
                         && refHeight  > 0 && refHeight  == refStrip->getHeight();

    std::printf ("VU layout: %s\n", vuLayoutOk ? "ok" : "FAIL");

    // SNAP replaces MONO: one rail button cycles A -> B -> C -> D and keeps the
    // processor's selected snapshot in step. Four clicks must return to A.
    SnapButton* snapButton = nullptr;

    for (auto* child : editor->getChildren())
        if (auto* snap = dynamic_cast<SnapButton*> (child))
            snapButton = snap;

    const int snapBefore = processor.selectedSnapshot();
    bool snapCycleOk = snapButton != nullptr;

    for (int i = 0; snapButton != nullptr && i < 4; ++i)
    {
        snapButton->onClick();
        const int expected = (snapBefore + i + 1) % LudensScopeProcessor::snapshotSlots;
        snapCycleOk = snapCycleOk && processor.selectedSnapshot() == expected;
    }

    processor.setSelectedSnapshot (snapBefore);
    std::printf ("SNAP cycle A-D: %s\n", snapCycleOk ? "ok" : "FAIL");

    // Exercise the reference curve so the snapshot also covers that path.
    if (auto* ludens = dynamic_cast<LudensScopeEditor*> (editor.get()))
    {
        ludens->captureReference();
        ludens->setGuidesEnabled (true);
        ludens->setShowStereoField (true);
    }

    // Exercise the spectrum inspector so the snapshot also covers that path.
    // The editor is never shown on screen, so mark it visible for hit-testing.
    editor->setVisible (true);

    if (auto* target = editor->getComponentAt (628, 200))
    {
        const auto local = target->getLocalPoint (editor.get(), juce::Point<int> (628, 200)).toFloat();
        const juce::MouseEvent moveEvent (juce::Desktop::getInstance().getMainMouseSource(),
                                          local, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          target, target, juce::Time::getCurrentTime(),
                                          local, juce::Time::getCurrentTime(), 0, false);
        target->mouseMove (moveEvent);
    }

    // The meters have been driven by the test signal; put the VU needles
    // back to their rest stop on the left, as on the Waves product shot.
    for (auto* child : editor->getChildren())
        if (auto* vu = dynamic_cast<VuMeterView*> (child))
            vu->setRest();

    // The analysed reference is a flat sine; show a musical waveform in the
    // strip's screenshot without touching the processor's reference tests.
    if (const auto displayAnalysis = analyzeReferenceFile (displayReferenceFile);
        displayAnalysis.ok && displayAnalysis.audio != nullptr)
    {
        for (auto* child : editor->getChildren())
            if (auto* strip = dynamic_cast<ReferenceStrip*> (child))
            {
                ReferenceStrip::State st;

                const auto& audio = *displayAnalysis.audio;
                const int samples = audio.getNumSamples();
                const int cols = 512;
                st.waveform.assign ((size_t) cols * 2, 0.0f);

                for (int c = 0; c < cols; ++c)
                {
                    const int from = (int) ((juce::int64) c * samples / cols);
                    const int to = (int) ((juce::int64) (c + 1) * samples / cols);
                    float low = 0.0f, high = 0.0f;

                    for (int i = from; i < to; ++i)
                    {
                        const float v = 0.5f * (audio.getSample (0, i) + audio.getSample (1, i));
                        low = juce::jmin (low, v);
                        high = juce::jmax (high, v);
                    }

                    st.waveform[(size_t) (c * 2)] = low;
                    st.waveform[(size_t) (c * 2 + 1)] = high;
                }

                st.duration = 48000.0 > 0.0 ? (double) samples / 48000.0 : 0.0;
                st.position = processor.referenceLoopStartSeconds();
                st.loopStart = processor.referenceLoopStartSeconds();
                st.loopEnd = processor.referenceLoopEndSeconds();
                st.playing = processor.isReferencePlaying();
                st.looping = processor.isReferenceLooping();
                st.activeSlot = processor.getActiveReferenceSlot();

                for (int i = 0; i < 4; ++i)
                    st.filled[(size_t) i] = processor.isReferenceSlotFilled (i);

                st.name = displayReferenceFile.getFileName();
                st.lufs = displayAnalysis.lufs;
                strip->setState (std::move (st));
            }

        // The FFT reference curve has to match the strip: use the same musical
        // file instead of the 1 kHz sine the reference unit tests rely on.
        // Otherwise the preview shows a flat -116 dB line and a single spike.
        for (auto* child : editor->getChildren())
            if (auto* spectrum = dynamic_cast<SpectrumView*> (child))
                spectrum->setReference (displayAnalysis.levels.data(), true,
                                        displayAnalysis.levelsLow.data(),
                                        displayAnalysis.levelsHigh.data());
    }

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);

    juce::File output = snapshotFile ("ui-preview.png");

    if (argc > 1 && argv[1] != nullptr && *argv[1] != 0)
        output = juce::File::getCurrentWorkingDirectory()
                     .getChildFile (juce::String::fromUTF8 (argv[1]));

    output.getParentDirectory().createDirectory();
    output.deleteFile();

    if (auto stream = std::unique_ptr<juce::FileOutputStream> (output.createOutputStream()))
    {
        juce::PNGImageFormat png;
        png.writeImageToStream (image, *stream);
        std::printf ("wrote %s (%dx%d)\n", output.getFullPathName().toRawUTF8(),
                     image.getWidth(), image.getHeight());
    }

    // GENRES: the static sleeve and its right-click panel, fullscreen only.
    bool genreUiOk = false;

    if (scopeEditor != nullptr)
    {
        scopeEditor->setExperimentalGenresForTesting (true);
        scopeEditor->setFullscreenForTesting (true);

        const int genreCount = genreprofiles::count();
        scopeEditor->selectGenreForTesting (0);
        scopeEditor->cycleGenreForTesting (-1);
        const bool cycleWrapsBack = scopeEditor->genreProfileForTesting() == genreCount - 1;
        scopeEditor->cycleGenreForTesting (1);
        const bool cycleWrapsForward = scopeEditor->genreProfileForTesting() == 0;

        bool panelOpens = false;
        bool panelHiddenOutsideFullscreen = false;

        scopeEditor->selectGenreForTesting (6); // HOUSE
        scopeEditor->setGenreSleeveForTesting (true, true, true, 2, 0);
        scopeEditor->setShowReferenceCurveForTesting (true);
        scopeEditor->setRangeForTesting (20.0f, 20000.0f);

        std::printf ("genre sleeve profile mean (HOUSE): %.1f dB\n",
                     genresleeve::profileMeanDb (*genreprofiles::all[6]));

        const auto genreImage = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        const auto genreFile = snapshotFile ("ui-preview-1.5-genres.png");
        genreFile.deleteFile();

        if (auto genreStream = std::unique_ptr<juce::FileOutputStream> (genreFile.createOutputStream()))
        {
            juce::PNGImageFormat png;
            png.writeImageToStream (genreImage, *genreStream);
            std::printf ("wrote %s (%dx%d)\n", genreFile.getFullPathName().toRawUTF8(),
                         genreImage.getWidth(), genreImage.getHeight());
        }

        scopeEditor->openGenreSleevePanelForTesting();
        panelOpens = scopeEditor->isGenreSleevePanelOpen();

        const auto panelImage = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        const auto panelFile = snapshotFile ("ui-preview-1.5-genres-panel.png");
        panelFile.deleteFile();

        if (auto panelStream = std::unique_ptr<juce::FileOutputStream> (panelFile.createOutputStream()))
        {
            juce::PNGImageFormat png;
            png.writeImageToStream (panelImage, *panelStream);
            std::printf ("wrote %s (%dx%d)\n", panelFile.getFullPathName().toRawUTF8(),
                         panelImage.getWidth(), panelImage.getHeight());
        }

        // HELP: the page behind OPTIONS -> About, both languages.
        {
            auto writeHelpShot = [&] (const char* name)
            {
                const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
                const auto file = snapshotFile (name);
                file.deleteFile();

                if (auto stream = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream()))
                {
                    juce::PNGImageFormat png;
                    png.writeImageToStream (image, *stream);
                    std::printf ("wrote %s\n", file.getFullPathName().toRawUTF8());
                }
            };

            scopeEditor->showHelp();
            scopeEditor->setHelpLanguageForTesting (0);
            writeHelpShot ("help-preview-en.png");
            scopeEditor->setHelpLanguageForTesting (1);
            writeHelpShot ("help-preview-ru.png");
            scopeEditor->closeHelp();
        }

        scopeEditor->closeGenreSleevePanelForTesting();
        scopeEditor->setShowReferenceCurveForTesting (false);
        scopeEditor->setFullscreenForTesting (false);

        // The panel (and the chip) must not exist outside the fullscreen FFT.
        scopeEditor->openGenreSleevePanelForTesting();
        panelHiddenOutsideFullscreen = ! scopeEditor->isGenreSleevePanelOpen();

        scopeEditor->setExperimentalGenresForTesting (false);

        genreUiOk = cycleWrapsBack && cycleWrapsForward
                 && panelOpens && panelHiddenOutsideFullscreen;
        std::printf ("genre chip and panel: %s\n", genreUiOk ? "ok" : "FAIL");
    }

    // REF selected but stopped: the strip must show the explicit "REF READY"
    // hint instead of looking like the analysis already switched.
    if (scopeEditor != nullptr)
    {
        processor.setReferencePlaying (false);
        processor.setReferenceAudible (false);
        processor.setReferenceMonitor (true);
        processor.setReferencePositionSeconds (0.5);
        scopeEditor->timerCallback();

        const auto refReadyImage = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        const auto refReadyFile = snapshotFile ("ui-preview-ref-ready.png");
        refReadyFile.deleteFile();

        if (auto refReadyStream = std::unique_ptr<juce::FileOutputStream> (refReadyFile.createOutputStream()))
        {
            juce::PNGImageFormat png;
            png.writeImageToStream (refReadyImage, *refReadyStream);
            std::printf ("wrote %s (%dx%d)\n", refReadyFile.getFullPathName().toRawUTF8(),
                         refReadyImage.getWidth(), refReadyImage.getHeight());
        }

        processor.setReferenceMonitor (false);
        processor.setReferencePlaying (false);
        processor.setReferenceAudible (false);
        scopeEditor->timerCallback();
    }

    // Update banner: test hook, no network. Rendered after the main preview so
    // the normal screenshots stay free of the overlay.
    if (scopeEditor != nullptr)
    {
        UpdateInfo promo;
        promo.currentVersion = juce::String (LUDENSCOPE_VERSION_STRING);
        promo.latestVersion = "1.5.1";
        promo.notes = "## 1.5.1\n\n"
                      "- **GENRES** moves to the spectrum header\n"
                      "- RESET now keeps the REF file\n"
                      "- Suggested EQ follows the genre corridor\n"
                      "- Direct installer link for this OS\n";
        promo.highlights = parseUpdateHighlights (promo.notes);
        promo.assetName = "LudensScope-macos.pkg";
        promo.downloadUrl = "https://github.com/ltillegal/ludensscope/releases/download/v1.5.1/LudensScope-macos.pkg";
        promo.releasePage = "https://github.com/ltillegal/ludensscope/releases/tag/v1.5.1";
        promo.available = true;

        scopeEditor->showUpdateBannerForTesting (promo);
        editor->resized();

        const auto updateImage = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        auto updateFile = snapshotFile ("ui-preview-update.png");
        updateFile.deleteFile();

        if (auto stream = std::unique_ptr<juce::FileOutputStream> (updateFile.createOutputStream()))
        {
            juce::PNGImageFormat png;
            png.writeImageToStream (updateImage, *stream);
            std::printf ("wrote %s (%dx%d)\n", updateFile.getFullPathName().toRawUTF8(),
                         updateImage.getWidth(), updateImage.getHeight());
        }

        scopeEditor->hideUpdateBannerForTesting();
    }

    // QA: render the two enlarged UI scales to catch layout overflow.
    if (scopeEditor != nullptr)
    {
        const auto writeScale = [&] (int percent, int width, int height, const char* name)
        {
            scopeEditor->setUiScalePercent (percent);
            editor->setSize (width, height);

            for (auto* child : editor->getChildren())
                if (auto* vu = dynamic_cast<VuMeterView*> (child))
                    vu->setRest();

            const auto qaImage = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            const auto qaFile = snapshotFile (name);
            qaFile.deleteFile();

            if (auto qaStream = std::unique_ptr<juce::FileOutputStream> (qaFile.createOutputStream()))
            {
                juce::PNGImageFormat png;
                png.writeImageToStream (qaImage, *qaStream);
                std::printf ("wrote %s (%dx%d)\n", qaFile.getFullPathName().toRawUTF8(),
                             qaImage.getWidth(), qaImage.getHeight());
            }
        };

        writeScale (125, 1325, 875, "qa-125.png");
        writeScale (150, 1590, 1050, "qa-150.png");
        writeScale (125, 1060, 700, "qa-125-small.png");
        writeScale (150, 1060, 700, "qa-150-small.png");
        scopeEditor->setUiScalePercent (0); // Auto
        editor->setSize (1060, 700);

        // The user-facing scale change grows the window instead of squeezing
        // the layout, so 150% always has room for the full-size panels.
        scopeEditor->applyUiScalePercent (150);
        const int scaledW = editor->getWidth();
        const int scaledH = editor->getHeight();
        std::printf ("ui scale 150%%: window %dx%d (%s)\n", scaledW, scaledH,
                     (scaledW >= 1590 && scaledH >= 990) ? "ok" : "FAIL");
        scopeEditor->applyUiScalePercent (0);
        editor->setSize (1060, 700);

        // The Waterfall speed menu labels come from the live panel height, so
        // verify the three options really scale with the divider.
        for (auto* child : editor->getChildren())
        {
            if (auto* waterfall = dynamic_cast<SpectrogramView*> (child))
            {
                const double fast = waterfall->historySecondsFor (1);
                const double medium = waterfall->historySecondsFor (2);
                const double slow = waterfall->historySecondsFor (4);
                const bool sane = fast > 0.5
                                  && std::abs (medium - 2.0 * fast) < 0.05
                                  && std::abs (slow - 4.0 * fast) < 0.05;
                std::printf ("waterfall history: %.1f / %.1f / %.1f s (%s)\n",
                             fast, medium, slow, sane ? "ok" : "FAIL");
            }
        }

        // A second editor resized at 150% must not change the first editor's
        // fonts or insets: the scale now lives in every view, not in Theme.
        {
            LudensScopeProcessor otherProcessor;
            otherProcessor.setPlayConfigDetails (2, 2, 48000.0, 512);
            otherProcessor.prepareToPlay (48000.0, 512);
            std::unique_ptr<juce::AudioProcessorEditor> otherEditor (otherProcessor.createEditor());
            auto* otherScope = dynamic_cast<LudensScopeEditor*> (otherEditor.get());

            scopeEditor->setUiScalePercent (100);
            editor->setSize (1060, 700);

            if (otherScope != nullptr)
            {
                otherScope->setUiScalePercent (150);
                otherEditor->setSize (1060, 700);
            }

            const auto scalesMatch = [] (juce::AudioProcessorEditor* e, float expected)
            {
                bool checked = false;
                bool ok = true;
                const auto check = [&] (float actual)
                {
                    checked = true;
                    ok = ok && std::abs (actual - expected) < 0.001f;
                };

                for (auto* child : e->getChildren())
                {
                    if (auto* v = dynamic_cast<SpectrumView*> (child))     check (v->getUiScale());
                    if (auto* v = dynamic_cast<SpectrogramView*> (child))  check (v->getUiScale());
                    if (auto* v = dynamic_cast<VectorScopeView*> (child))  check (v->getUiScale());
                    if (auto* v = dynamic_cast<OscilloscopeView*> (child)) check (v->getUiScale());
                    if (auto* v = dynamic_cast<ReferenceStrip*> (child))   check (v->getUiScale());
                }

                return checked && ok;
            };

            const bool independent = otherScope != nullptr
                                     && scalesMatch (editor.get(), 1.0f)
                                     && scalesMatch (otherEditor.get(), 1.5f);
            std::printf ("multi-instance ui scale: %s\n", independent ? "ok" : "FAIL");

            if (otherScope != nullptr)
                otherScope->setUiScalePercent (0);

            scopeEditor->setUiScalePercent (0); // Auto
            editor->setSize (1060, 700);
        }
    }

    // QA: the light palette must stay readable on its own background.
    {
        const auto& light = theme::palettes()[(size_t) 2];
        const double text = contrastRatio (light.text, light.bg);
        const double dim = contrastRatio (light.textDim, light.bg);
        const double accent = contrastRatio (light.accent, light.bg);
        const double accent2 = contrastRatio (light.accent2, light.bg);
        const double hot = contrastRatio (light.hot, light.bg);
        const double cold = contrastRatio (light.cold, light.bg);
        const double good = contrastRatio (light.good, light.bg);
        const bool lightOk = text >= 4.5 && dim >= 4.5 && accent >= 4.5
                             && accent2 >= 4.5 && hot >= 4.5 && cold >= 4.5
                             && good >= 4.5;

        std::printf ("light theme contrast: %.1f / %.1f / %.1f / %.1f / %.1f / %.1f / %.1f (%s)\n",
                     text, dim, accent, accent2, hot, cold, good, lightOk ? "ok" : "FAIL");
    }

    // Mono buses and processing.
    const bool monoLayoutOk = processor.supportsMonoBuses();

    // Drain the FIFO left over from the tests above.
    float drainL[4096] = {}, drainR[4096] = {};

    while (processor.readSamples (drainL, drainR, 4096) > 0)
    {
    }

    processor.setReferencePlaying (false);
    processor.setReferenceAudible (false);
    processor.setBandSolo (false, 0.0f, 0.0f);

    juce::AudioBuffer<float> monoBuffer (1, 512);

    for (int i = 0; i < 512; ++i)
        monoBuffer.setSample (0, i, 0.25f * std::sin (juce::MathConstants<float>::twoPi
                                                      * 1000.0f * (float) i / 48000.0f));

    juce::MidiBuffer monoMidi;
    processor.processBlock (monoBuffer, monoMidi);

    float readL[512] = {}, readR[512] = {};
    const int monoRead = processor.readSamples (readL, readR, 512);

    float monoPeak = 0.0f;
    bool monoDual = monoRead > 0;

    for (int i = 0; i < monoRead; ++i)
    {
        monoPeak = std::max (monoPeak, std::abs (readL[i]));
        monoDual = monoDual && std::abs (readL[i] - readR[i]) < 1.0e-6f;
    }

    const bool monoOk = monoLayoutOk && monoRead > 0 && monoPeak > 0.01f && monoDual;
    std::printf ("mono support: %s (layout %d, read %d, peak %.3f, dual %d)\n",
                 monoOk ? "ok" : "FAIL", (int) monoLayoutOk, monoRead,
                 (double) monoPeak, (int) monoDual);

    // BS.1770: a single channel must not be counted twice. Compare the
    // mono meter with a dual-mono stereo feed of the same sine.
    LoudnessMeter monoMeter, stereoMeter;
    monoMeter.prepare (48000.0);
    stereoMeter.prepare (48000.0);

    std::vector<float> probe ((size_t) 96000);

    for (int i = 0; i < (int) probe.size(); ++i)
        probe[(size_t) i] = 0.25f * std::sin (juce::MathConstants<float>::twoPi
                                             * 1000.0f * (float) i / 48000.0f);

    monoMeter.processMono (probe.data(), (int) probe.size());
    stereoMeter.process (probe.data(), probe.data(), (int) probe.size());

    const float monoLufs = monoMeter.integratedLufs();
    const float stereoLufs = stereoMeter.integratedLufs();
    const bool monoLufsOk = std::abs ((stereoLufs - monoLufs) - 3.01f) < 0.2f;

    std::printf ("mono LUFS: %.2f / dual %.2f (delta %.2f) %s\n",
                 (double) monoLufs, (double) stereoLufs,
                 (double) (stereoLufs - monoLufs), monoLufsOk ? "ok" : "FAIL");

    // Phone preview: mono fold-down plus the band limit, on the output only.
    // A low tone must lose most of its energy and a stereo signal must collapse
    // to the same signal in both channels.
    {
        processor.setPhonePreview (true);

        float lowRms = 0.0f, highRms = 0.0f;
        bool phoneMono = true;

        for (int pass = 0; pass < 2; ++pass)
        {
            juce::AudioBuffer<float> phoneBuffer (2, 4096);
            phoneBuffer.clear();

            const float freq = pass == 0 ? 80.0f : 3000.0f;

            for (int i = 0; i < 4096; ++i)
            {
                const float sine = 0.25f * std::sin (juce::MathConstants<float>::twoPi
                                                     * freq * (float) i / 48000.0f);
                phoneBuffer.setSample (0, i, sine);
                phoneBuffer.setSample (1, i, pass == 0 ? sine : 0.0f);
            }

            processor.processBlock (phoneBuffer, midi);

            double sum = 0.0;

            for (int i = 3072; i < 4096; ++i)
            {
                if (pass == 1)
                    phoneMono = phoneMono
                        && std::abs (phoneBuffer.getSample (0, i)
                                     - phoneBuffer.getSample (1, i)) < 1.0e-6f;

                sum += (double) phoneBuffer.getSample (0, i)
                       * (double) phoneBuffer.getSample (0, i);
            }

            const float rms = (float) std::sqrt (sum / 1024.0);

            if (pass == 0)
                lowRms = rms;
            else
                highRms = rms;
        }

        processor.setPhonePreview (false);

        juce::AudioBuffer<float> settleBuffer (2, 2048);
        settleBuffer.clear();
        processor.processBlock (settleBuffer, midi);

        const bool phoneOk = lowRms < 0.06f && highRms > 0.06f && phoneMono;
        std::printf ("phone preview: low %.4f high %.4f mono %d (%s)\n",
                     (double) lowRms, (double) highRms, (int) phoneMono,
                     phoneOk ? "ok" : "FAIL");
    }

    // Clip counter smoke check: one full-scale sample in each channel.
    juce::AudioBuffer<float> clipBuffer (2, 64);
    clipBuffer.clear();
    clipBuffer.setSample (0, 0, 1.0f);
    clipBuffer.setSample (1, 63, -1.0f);
    processor.processBlock (clipBuffer, midi);

    const auto clipped = processor.clippedSampleCount();
    std::printf ("clip counter %llu (expected 2)\n", (unsigned long long) clipped);

    // Undo of a reset restores the long-term loudness and the clip counter.
    const float loudnessBeforeReset = processor.integratedLufs();

    processor.requestUndoCapture();
    processor.requestReset();

    {
        juce::AudioBuffer<float> resetBlock (2, 512);
        resetBlock.clear();
        processor.processBlock (resetBlock, midi);
    }

    const float loudnessAfterReset = processor.integratedLufs();

    processor.requestUndoRestore();

    {
        juce::AudioBuffer<float> undoBlock (2, 512);
        undoBlock.clear();
        processor.processBlock (undoBlock, midi);
    }

    const float loudnessAfterUndo = processor.integratedLufs();
    const bool undoOk = loudnessAfterReset < -90.0f
        && std::abs (loudnessAfterUndo - loudnessBeforeReset) < 0.1f
        && processor.clippedSampleCount() == 2;
    std::printf ("reset undo: %.2f -> %.2f -> %.2f (%s)\n",
                 loudnessBeforeReset, loudnessAfterReset, loudnessAfterUndo,
                 undoOk ? "ok" : "FAIL");

    // Small RESET: clears integrated/LRA but keeps momentary/short-term.
    const float momentaryBeforeIntegratedReset = processor.momentaryLufs();
    processor.requestIntegratedReset();

    {
        juce::AudioBuffer<float> integratedBlock (2, 512);
        integratedBlock.clear();
        processor.processBlock (integratedBlock, midi);
    }

    const bool integratedResetOk = processor.integratedLufs() < -90.0f
        && processor.lraLu() < 0.0f
        && std::abs (processor.momentaryLufs() - momentaryBeforeIntegratedReset) < 0.2f;
    std::printf ("integrated reset: %.2f / %.2f (%s)\n",
                 processor.integratedLufs(), processor.lraLu(),
                 integratedResetOk ? "ok" : "FAIL");

    // The reference player should output the loaded file instead of silence.
    // The editor's continuous loudness match ran during the message loop; reset
    // the gain here so the playback checks stay deterministic.
    processor.setReferenceGainDb (0.0f);
    processor.setReferencePlaying (true);
    processor.setReferenceAudible (true);

    juce::AudioBuffer<float> refOut (2, 512);
    juce::MidiBuffer refMidi;

    for (int block = 0; block < 4; ++block)
    {
        refOut.clear();
        processor.processBlock (refOut, refMidi);
    }

    const float referencePeak = refOut.getMagnitude (0, 0, 512);
    std::printf ("reference output peak %.3f\n", referencePeak);

    if (referencePeak < 0.05f)
        referenceOk = false;

    // Gain match: -6 dB halves the reference output.
    processor.setReferenceGainDb (-6.0f);

    for (int block = 0; block < 4; ++block)
    {
        refOut.clear();
        processor.processBlock (refOut, refMidi);
    }

    const float referenceGainPeak = refOut.getMagnitude (0, 0, 512);
    processor.setReferenceGainDb (0.0f);
    const bool gainOk = std::abs (referenceGainPeak - 0.25f) < 0.02f;
    std::printf ("reference -6 dB peak %.3f (%s)\n",
                 referenceGainPeak, gainOk ? "ok" : "FAIL");

    // Seek to 0.5 s and play one block.
    processor.setReferencePlaying (true);
    processor.setReferenceAudible (true);
    processor.setReferencePositionSeconds (0.5);
    refOut.clear();
    processor.processBlock (refOut, refMidi);
    const double seekPosition = (double) processor.referencePositionSamples() / 48000.0;
    const bool seekOk = std::abs (seekPosition - 0.5 - 512.0 / 48000.0) < 0.01;
    std::printf ("reference seek %.3f s (%s)\n", seekPosition, seekOk ? "ok" : "FAIL");

    // Snapshot persistence: the project blob must round-trip the slots.
    std::array<float, LudensScopeProcessor::snapshotBins> testLevels {};

    for (int i = 0; i < (int) testLevels.size(); ++i)
        testLevels[(size_t) i] = -60.0f - 0.05f * (float) i;

    processor.setSnapshot (1, testLevels.data());

    LudensScopeProcessor::FftSettings testSettings;
    testSettings.fftSize = 8192;
    testSettings.timingPreset = 2;
    testSettings.tiltDbPerOctave = 4.5f;
    testSettings.windowType = 2;
    testSettings.smoothingPreset = 2;
    testSettings.overlapPreset = 2;
    testSettings.noteGrid = 1;
    processor.setFftSettings (testSettings);

    LudensScopeProcessor::ViewSettings testView;
    testView.guidesEnabled = 1;
    testView.guidePreset = 2;
    testView.sideCurve = 1;
    testView.stereoField = 1;
    testView.peakMarkers = 0;
    testView.difference = 1;
    testView.differenceSource = 1;
    testView.targetCurveName = "Test target";
    testView.levelMatch = 0;
    testView.mirror = 1;
    testView.waterfallRatio = 0.45f;
    testView.gainStaging = 1;
    testView.vuZeroDbfs = -20;
    testView.vuInputSmoothing = 150;
    testView.showMatch = 1;
    testView.uiScalePercent = 125;
    testView.genreProfile = 5;
    testView.experimentalGenres = 1;
    testView.genreSleeve = 0;
    testView.genreSleeveParts = 1;
    testView.genreSleeveRange = 3;
    testView.genreSleeveSlope = 4;
    testView.referenceCurve = 1;
    testView.sleeveOnReference = 0;
    testView.averageTimeIndex = 3;   // 5 s, so the v24 field is exercised
    testView.fullscreenReference = 0;
    testView.matchSource = 1;
    testView.spanIndex = 2;
    testView.rangeLow = 50.0f;
    testView.rangeHigh = 5000.0f;
    testView.targetLufs = -16.0f;
    testView.targetPreset = 1;   // Apple Music -16, the v25 field
    testView.waterfallHistory = 4;
    testView.oscWindow = 4096;
    testView.oscGain = 2.0f;
    processor.setViewSettings (testView);

    processor.setReferenceCurveInfo (referenceFile.getFullPathName(),
                                     referenceAnalysis.levels.data(), true);

    juce::MemoryBlock projectState;
    processor.getStateInformation (projectState);
    processor.clearSnapshots();
    processor.setStateInformation (projectState.getData(), (int) projectState.getSize());

    const auto restoredSettings = processor.getFftSettings();
    const auto restoredView = processor.getViewSettings();
    const auto restoredReference = processor.getReferenceSettings();
    const bool settingsPersisted = restoredSettings.fftSize == 8192
        && restoredSettings.timingPreset == 2
        && restoredSettings.windowType == 2
        && restoredSettings.smoothingPreset == 2
        && restoredSettings.overlapPreset == 2
        && restoredSettings.noteGrid == 1
        && std::abs (restoredSettings.tiltDbPerOctave - 4.5f) < 1.0e-4f;

    const bool genrePersisted = restoredView.genreProfile == 5
                              && restoredView.experimentalGenres == 1
                              && restoredView.fullscreenReference == 0
                              && restoredView.matchSource == 1
                              && restoredView.genreSleeve == 0
                              && restoredView.genreSleeveParts == 1
                              && restoredView.genreSleeveRange == 3
                              && restoredView.genreSleeveSlope == 4
                              && restoredView.referenceCurve == 1
                              && restoredView.sleeveOnReference == 0
        && restoredView.averageTimeIndex == 3;
    const bool viewPersisted = restoredView.guidesEnabled == 1
        && restoredView.guidePreset == 2
        && restoredView.sideCurve == 1
        && restoredView.stereoField == 1
        && restoredView.peakMarkers == 0
        && restoredView.difference == 1
        && restoredView.differenceSource == 1
        && restoredView.targetCurveName == "Test target"
        && restoredView.levelMatch == 0
        && restoredView.mirror == 1
        && std::abs (restoredView.waterfallRatio - 0.45f) < 0.01f
        && restoredView.gainStaging == 1
        && restoredView.vuZeroDbfs == -20
        && restoredView.vuInputSmoothing == 150
        && restoredView.showMatch == 1
        && restoredView.uiScalePercent == 125
        && restoredView.spanIndex == 2
        && std::abs (restoredView.rangeLow - 50.0f) < 1.0f
        && std::abs (restoredView.rangeHigh - 5000.0f) < 1.0f
        && std::abs (restoredView.targetLufs + 16.0f) < 0.1f
        && restoredView.targetPreset == 1
        && restoredView.waterfallHistory == 4
        && restoredView.oscWindow == 4096
        && std::abs (restoredView.oscGain - 2.0f) < 0.01f;

    const bool referencePersisted = restoredReference.valid
        && restoredReference.path == referenceFile.getFullPathName()
        && std::abs (restoredReference.curve[289] - referenceAnalysis.levels[289]) < 1.0e-4f
        && std::abs (restoredReference.lufs - referenceAnalysis.lufs) < 0.1f;

    const bool snapshotPersisted = processor.isSnapshotFilled (1)
        && std::abs (processor.snapshotLevels (1)[100] - testLevels[100]) < 1.0e-4f
        && settingsPersisted && viewPersisted && genrePersisted && referencePersisted;
    std::printf ("snapshot state round-trip: %s\n",
                 snapshotPersisted && settingsPersisted && viewPersisted ? "ok" : "FAIL");

    // A truncated project must be rejected as a whole, not restored with
    // zeros for the fields that were cut off. Rejection leaves the processor
    // untouched, so one processor instance is reused and its serialized state
    // must stay byte-identical to the pristine one for every prefix.
    LudensScopeProcessor stateProbe;
    juce::MemoryBlock pristineState;
    stateProbe.getStateInformation (pristineState);

    bool truncatedStateRejected = true;
    int rejectedCut = -1;
    const int fullStateSize = (int) projectState.getSize();

    for (int cut = 0; cut < fullStateSize; ++cut)
    {
        stateProbe.setStateInformation (projectState.getData(), cut);

        juce::MemoryBlock stateAfterCut;
        stateProbe.getStateInformation (stateAfterCut);

        if (stateAfterCut != pristineState)
        {
            truncatedStateRejected = false;
            rejectedCut = cut;
            break;
        }
    }

    if (! truncatedStateRejected)
        std::printf ("truncated project state: a %d/%d byte prefix was applied to the processor\n",
                     rejectedCut, fullStateSize);

    std::printf ("truncated project state rejection: %s (%d prefixes)\n",
                 truncatedStateRejected ? "ok" : "FAIL", fullStateSize);

    // The transport envelope should have been built from the reference.
    const auto& waveform = processor.referenceWaveform();
    float waveformEnergy = 0.0f;

    for (const float value : waveform)
        waveformEnergy += std::abs (value);

    const bool waveformOk =
        waveform.size() == (size_t) (LudensScopeProcessor::referenceWaveformColumns * 2)
        && waveformEnergy > 0.01f;
    std::printf ("reference waveform columns %d, energy %.2f (%s)\n",
                 (int) waveform.size() / 2, waveformEnergy, waveformOk ? "ok" : "FAIL");

    // RESET clears the meters and the selected snapshot, but the reference
    // file, its curve and its slot must stay loaded.
    const juce::String referencePathBeforeReset = processor.getReferencePath();
    const bool referenceLoadedBeforeReset = processor.hasReferenceAudio();
    const bool resetCalled = scopeEditor != nullptr;

    if (resetCalled)
        scopeEditor->resetForTesting();

    const bool resetKeepsReference = resetCalled
        && referenceLoadedBeforeReset
        && processor.hasReferenceAudio()
        && processor.getReferencePath() == referencePathBeforeReset
        && processor.getReferenceSettings().valid
        && scopeEditor->isReferenceCurveVisible();
    std::printf ("reset keeps reference: %s\n", resetKeepsReference ? "ok" : "FAIL");

    // REF mode is different: RESET drops the loaded file and its active slot.
    const auto savedReferenceAudio = processor.copyReferenceAudio();
    const auto savedReference = processor.getReferenceSettings();
    processor.setReferenceMonitor (true);
    scopeEditor->resetForTesting();

    const bool resetDropsReference = ! processor.hasReferenceAudio()
                                  && ! processor.getReferenceSettings().valid
                                  && processor.getReferencePath().isEmpty();
    std::printf ("reset in REF drops reference: %s\n",
                 resetDropsReference ? "ok" : "FAIL");

    // Put the reference back for the loop/continuous tests below.
    processor.restoreReferenceAudio (savedReferenceAudio,
                                     savedReference.lufs, 48000.0,
                                     savedReference.loopStart,
                                     savedReference.loopEnd,
                                     savedReference.position);
    processor.setReferenceCurveInfo (savedReference.path,
                                     savedReference.curve.data(), true);
    processor.setReferenceMonitor (false);
    scopeEditor->timerCallback();


    // Loop range: playback must stay inside [0.5, 1.0] s.
    processor.setReferenceMirror (false);
    processor.setReferenceLoop (true);
    processor.setReferenceLoopRange (0.5, 1.0);
    processor.setReferencePositionSeconds (0.9);
    processor.setReferencePlaying (true);
    processor.setReferenceAudible (true);

    {
        juce::AudioBuffer<float> loopBuffer (2, 512);
        juce::MidiBuffer loopMidi;
        loopBuffer.clear();

        for (int b = 0; b < 47; ++b)
            processor.processBlock (loopBuffer, loopMidi);
    }

    const double loopPosition = (double) processor.referencePositionSamples() / 48000.0;
    const bool loopOk = loopPosition >= 0.49 && loopPosition < 1.01;
    std::printf ("reference loop position %.3f s (%s)\n", loopPosition, loopOk ? "ok" : "FAIL");

    // Without a LOOP region, manual playback still runs until STOP and wraps
    // the whole file instead of falling silent at the end.
    const double duration = 48000.0 > 0.0
                                ? (double) processor.referenceLengthSamples() / 48000.0 : 0.0;
    processor.setReferenceMirror (false);
    processor.setReferenceLoop (false);
    processor.setReferenceLoopRange (0.0, duration);
    processor.setReferencePositionSeconds (juce::jmax (0.0, duration - 0.05));
    processor.setReferencePlaying (true);
    processor.setReferenceAudible (true);

    {
        juce::AudioBuffer<float> wrapBuffer (2, 512);
        juce::MidiBuffer wrapMidi;
        wrapBuffer.clear();

        for (int b = 0; b < 12; ++b)
            processor.processBlock (wrapBuffer, wrapMidi);
    }

    const double wrappedPosition = (double) processor.referencePositionSamples() / 48000.0;
    const bool continuousOk = processor.isReferencePlaying()
                           && wrappedPosition >= 0.0 && wrappedPosition < duration;
    std::printf ("reference continuous playback: %.3f s (%s)\n",
                 wrappedPosition, continuousOk ? "ok" : "FAIL");

    // Rate changes drop every slot's cached audio, not just the active one.
    // The path/curve must survive so the slot can be reloaded on the next visit.
    bool slotCacheCleared = false;

    {
        LudensScopeProcessor cacheProbe;
        cacheProbe.setPlayConfigDetails (2, 2, 48000.0, 512);
        cacheProbe.prepareToPlay (48000.0, 512);

        std::array<float, 512> curve {};
        curve.fill (-30.0f);
        const auto makeAudio = []
        {
            auto audio = std::make_unique<juce::AudioBuffer<float>> (2, 4800);
            audio->clear();
            return audio;
        };

        cacheProbe.setReferenceAudio (makeAudio(), -20.0f, 48000.0);
        cacheProbe.setReferenceCurveInfo ("A.wav", curve.data(), true);
        cacheProbe.switchReferenceSlot (1);
        cacheProbe.setReferenceAudio (makeAudio(), -20.0f, 48000.0);
        cacheProbe.setReferenceCurveInfo ("B.wav", curve.data(), true);
        cacheProbe.switchReferenceSlot (0);

        cacheProbe.dropReferenceAudioCaches();
        cacheProbe.switchReferenceSlot (1);

        slotCacheCleared = ! cacheProbe.hasReferenceAudio()
                        && cacheProbe.getReferenceSettings().valid
                        && cacheProbe.getReferenceSettings().path == "B.wav";
    }

    std::printf ("reference slot cache clear: %s\n",
                 slotCacheCleared ? "ok" : "FAIL");




    // Guide presets: every set has to be a contiguous partition of 20 Hz to
    // 20 kHz, otherwise Shift-click solo would leave a hole or paint a band
    // twice. The three modern sets are what the style menu promises.
    {
        bool presetsOk = true;
        int presetCount = 0;
        int zoneCount = 0;

        for (const auto& preset : guidePresets())
        {
            ++presetCount;
            float expectedLow = 20.0f;

            for (const auto& zone : preset.zones)
            {
                ++zoneCount;
                presetsOk = presetsOk
                            && std::abs (zone.low - expectedLow) < 0.01f
                            && zone.high > zone.low;
                expectedLow = zone.high;
            }

            presetsOk = presetsOk && std::abs (expectedLow - 20000.0f) < 0.01f;
        }

        const auto hasPreset = [&] (const char* name)
        {
            for (const auto& preset : guidePresets())
                if (juce::String (preset.name) == juce::String (name))
                    return true;

            return false;
        };

        presetsOk = presetsOk && presetCount >= 14
                    && hasPreset ("Drill") && hasPreset ("Phonk") && hasPreset ("Hyperpop");

        std::printf ("guide presets: %d sets, %d zones (%s)\n",
                     presetCount, zoneCount, presetsOk ? "ok" : "FAIL");
    }

    // Band solo: the 1 kHz tone should pass a 500-2000 Hz solo, 100 Hz cut.
    processor.setReferencePlaying (false);
    processor.setReferenceAudible (false);
    processor.clearReferenceAudio();
    processor.setBandSolo (true, 500.0f, 2000.0f);

    const auto measureBand = [&processor] (double hz)
    {
        juce::AudioBuffer<float> block (2, 512);
        juce::MidiBuffer blockMidi;
        float peak = 0.0f;

        for (int b = 0; b < 40; ++b)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 512; ++i)
                {
                    const double t = (double) (b * 512 + i) / 48000.0;
                    block.setSample (ch, i, (float) (0.5 * std::sin (2.0 * pi * hz * t)));
                }

            processor.processBlock (block, blockMidi);

            if (b == 39)
                peak = block.getMagnitude (0, 0, 512);
        }

        return peak;
    };

    const float passPeak = measureBand (1000.0);
    const float cutPeak = measureBand (100.0);
    const bool soloOk = passPeak > 0.3f && cutPeak < 0.05f;
    std::printf ("band solo: 1 kHz %.3f, 100 Hz %.3f (%s)\n",
                 passPeak, cutPeak, soloOk ? "ok" : "FAIL");

    processor.setBandSolo (false, 0.0f, 0.0f);

    editor.reset();
    // Curve preset store: save, reload from disk, delete.
    const auto presetFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("ludensscope-curve-presets-test.json");
    presetFile.deleteFile();

    CurvePresetStore presetStore (presetFile);
    std::array<float, 512> presetCurve {};
    presetCurve.fill (-30.0f);
    presetCurve[100] = -12.0f;

    const bool presetSaved = presetStore.save ("Test curve", presetCurve.data());
    const auto* presetFound = presetStore.find ("Test curve");

    CurvePresetStore presetStoreReloaded (presetFile);
    const auto* presetReloaded = presetStoreReloaded.find ("Test curve");

    const bool presetOk = presetSaved
        && presetFound != nullptr
        && std::abs (presetFound->curve[100] + 12.0f) < 1.0e-4f
        && presetStore.find ("Missing") == nullptr
        && presetReloaded != nullptr
        && std::abs (presetReloaded->curve[100] + 12.0f) < 1.0e-4f
        && presetStoreReloaded.remove ("Test curve")
        && presetStoreReloaded.find ("Test curve") == nullptr;

    presetFile.deleteFile();
    std::printf ("curve presets: %s\n", presetOk ? "ok" : "FAIL");

    // Loudness target stepper: the platform presets form a ring, a custom
    // value snaps to the list, and the platform gain is the reduction a
    // normaliser applies (never a boost).
    const bool targetCycleOk = MeterPanel::steppedTargetIndex (-1, 1) == 0
        && MeterPanel::steppedTargetIndex (-1, -1) == 0
        && MeterPanel::steppedTargetIndex (0, -1) == 6
        && MeterPanel::targetPresets()[(size_t) MeterPanel::steppedTargetIndex (0, 1)].lufs == -16.0f
        && MeterPanel::targetPresets()[(size_t) MeterPanel::steppedTargetIndex (5, 1)].lufs == -9.0f
        && MeterPanel::targetPresets()[(size_t) MeterPanel::steppedTargetIndex (6, 1)].lufs == -14.0f
        && MeterPanel::targetPresetIndex (-18.0f) == -1
        && MeterPanel::targetPresetIndex (-14.0f) == 0;

    // Loud master: lowered by the difference. Quiet master: lifted, but the
    // boost stops at -1 dBTP, exactly like Spotify documents.
    const bool targetGainOk =
        std::abs (MeterPanel::platformGain (-12.8f, -1.0f, -14.0f, true) + 1.2f) < 1.0e-4f
        && std::abs (MeterPanel::platformGain (-20.0f, -5.0f, -14.0f, true) - 4.0f) < 1.0e-4f
        && std::abs (MeterPanel::platformGain (-20.0f, -2.0f, -14.0f, true) - 1.0f) < 1.0e-4f
        && std::abs (MeterPanel::platformGain (-16.0f, -0.2f, -14.0f, true)) < 1.0e-4f
        && std::abs (MeterPanel::platformGain (-16.0f, -1.0f, -14.0f, true)) < 1.0e-4f
        && std::abs (MeterPanel::platformGain (-16.0f, -0.5f, -14.0f, true)) < 1.0e-4f
        && std::abs (MeterPanel::platformGain (-20.0f, -5.0f, -14.0f, false)) < 1.0e-4f
        && std::abs (MeterPanel::platformGain (-12.8f, -1.0f, -14.0f, false) + 1.2f) < 1.0e-4f;

    std::printf ("target presets: %s (cycle, gain %.2f)\n",
                 targetCycleOk && targetGainOk ? "ok" : "FAIL",
                 (double) MeterPanel::platformGain (-12.8f, -1.0f, -14.0f, true));

    // Lite preview for the website: a dedicated processor keeps the shot clean
    // of the state the tests above left behind, and a fresh editor without the
    // testing unlock shows what a free user gets - no reference strip, taller
    // analysis panels. The editor ticks are driven by hand: a second
    // runDispatchLoop() after stopDispatchLoop() returns immediately.
    {
        LudensScopeLicence::setTestingUnlock (false);

        LudensScopeProcessor liteProcessor;
        liteProcessor.setPlayConfigDetails (2, 2, 48000.0, 512);
        liteProcessor.prepareToPlay (48000.0, 512);

        juce::AudioBuffer<float> liteBuffer (2, 512);
        juce::MidiBuffer liteMidi;
        int liteBlock = 0;

        for (int block = 0; block < 400; ++block)
        {
            renderTestSignal (liteBuffer, liteBlock++);
            liteProcessor.processBlock (liteBuffer, liteMidi);
        }

        std::unique_ptr<juce::AudioProcessorEditor> liteEditor (liteProcessor.createEditor());
        auto* liteScope = dynamic_cast<LudensScopeEditor*> (liteEditor.get());

        if (liteScope != nullptr)
            liteScope->setInterfaceTheme (0);

        liteEditor->setSize (1060, 700);

        if (liteScope != nullptr)
        {
            // Match the PRO preview: the main flow runs the feeder for ~7.5 s
            // at 120 Hz, so the average spectrum reaches the same part of the test loop.
            for (int tick = 0; tick < 900; ++tick)
            {
                for (int i = 0; i < 8; ++i)
                {
                    renderTestSignal (liteBuffer, liteBlock++);
                    liteProcessor.processBlock (liteBuffer, liteMidi);
                }

                liteScope->timerCallback();
            }
        }

        const auto liteImage = liteEditor->createComponentSnapshot (liteEditor->getLocalBounds(), true, 1.0f);
        const auto liteFile = snapshotFile ("ui-preview-lite.png");
        liteFile.deleteFile();

        if (auto liteStream = std::unique_ptr<juce::FileOutputStream> (liteFile.createOutputStream()))
        {
            juce::PNGImageFormat png;
            png.writeImageToStream (liteImage, *liteStream);
            std::printf ("wrote %s (%dx%d)\n", liteFile.getFullPathName().toRawUTF8(),
                         liteImage.getWidth(), liteImage.getHeight());
        }
    }
    LudensScopeLicence::setTestingUnlock (true);

    const bool genreSleeveOk = testGenreSleeve();
    const bool licenceOk = testLicence();
    const bool activationOk = testMachineActivation();
    const bool referenceRateParityOk = testReferenceRateParity();
    const bool averageTimeOk = testAverageTimeCurve();
    const bool liteLayoutOk = testLiteLayout (argc > 1);

    return clipped == 2 && undoOk && referenceOk && gainOk && seekOk
           && referenceRateParityOk
           && averageTimeOk
           && snapshotPersisted && settingsPersisted && truncatedStateRejected
           && sourceOk
           && referencePersisted
           && viewPersisted && presetOk && slotsOk && slotBLoaded && soloOk && loopOk && waveformOk
           && refNoAutoPlay && playPauseOk && stopKeepsPositionOk && mirrorTransportOk
           && origKeepsPlayingOk && refRestoresAudibleOk && loopClearOk && continuousOk
           && slotCacheCleared
           && resetDropsReference
           && vuFreezeOk && vuSparseOk && vuIdleOk && vuLayoutOk && snapCycleOk
           && genreSleeveOk && genreUiOk
           && licenceOk && activationOk
           && targetCycleOk && targetGainOk
           && liteLayoutOk ? 0 : 1;
}
