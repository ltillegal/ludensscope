#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include "PluginProcessor.h"
#include "ui/CurvePresets.h"
#include "ui/UpdateChecker.h"
#include "ui/UpdateBanner.h"
#include "capture/SystemAudioCapture.h"
#include "dsp/SpectrumAnalyzer.h"
#include "dsp/StereoFieldAnalyzer.h"
#include "dsp/TruePeakDetector.h"
#include "ui/GenreSleevePanel.h"
#include "ui/HelpOverlay.h"
#include "ui/MeterPanel.h"
#include "ui/OscilloscopeView.h"
#include "ui/SpectrogramView.h"
#include "ui/SpectrumView.h"
#include "ui/Theme.h"
#include "Licence.h"
#include "ui/VuMeterView.h"
#include "ui/ReferenceStrip.h"
#include "ui/VectorScopeView.h"

class ScopeLookAndFeel;
struct ReferenceAnalysis;

class ReferenceSlotSwitch : public juce::Component,
                             public juce::SettableTooltipClient
{
public:
    void setState (int activeSlot, bool slotAFilled, bool slotBFilled,
                   bool slotCFilled, bool slotDFilled);
    std::function<void (int)> onSelect;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    int active = 0;
    std::array<bool, 4> filled { false, false, false, false };
};

// Snapshot slot selector: one compact rail button that cycles A -> B -> C -> D.
// The four small pills show both the selected slot and which slots already
// hold a capture, so the separate SNAP letters in the spectrum header are not
// needed anymore.
class SnapButton : public juce::Button
{
public:
    SnapButton() : juce::Button ("snap") {}

    void setState (int activeSlot, const std::array<bool, 4>& slotFilled);
    void paintButton (juce::Graphics&, bool isMouseOver, bool isMouseDown) override;

private:
    int active = 0;
    std::array<bool, 4> filled { false, false, false, false };
};

class DonateButton : public juce::Button
{
public:
    DonateButton() : juce::Button ("donate") {}

    void paintButton (juce::Graphics& g, bool isMouseOver, bool isMouseDown) override;
};

class LudensScopeEditor : public juce::AudioProcessorEditor,
                           private juce::Timer,
                           public juce::FileDragAndDropTarget
{
public:
    explicit LudensScopeEditor (LudensScopeProcessor&);
    ~LudensScopeEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

    bool isReferenceCurveVisible() const { return spectrumView.hasReferenceCurve(); }

    // Test/QA hook: force the UI scale (0 = Auto, 100/125/150) even when the
    // window is too small to hold it, so layout overflow stays reproducible.
    void setUiScalePercent (int percent)
    {
        uiScalePercent = juce::jlimit (0, 150, percent);
        forceUiScale = uiScalePercent > 0;
        resized();
    }

   #ifdef LUDENSCOPE_TEST_HOOKS
    // Test/QA hooks: the RESET handler and the update banner, callable without
    // a mouse or the network.
    void resetForTesting() { resetDisplay(); }
    void showUpdateBannerForTesting (const UpdateInfo& info) { showUpdateBanner (info, false); }
    void hideUpdateBannerForTesting()
    {
        if (updateBanner != nullptr)
        {
            removeChildComponent (updateBanner.get());
            updateBanner.reset();
        }
    }

    // Force the opt-in genre UI for the screenshot, independently of the
    // persisted UI state that a previous test run may have left behind.
    void setExperimentalGenresForTesting (bool enabled)
    {
        experimentalGenres = enabled;

        if (enabled && genreProfileIndex < 0)
            genreProfileIndex = 0;

        applyGenreVisibility();
    }

    void setFullscreenForTesting (bool shouldBeFullscreen)
    {
        if (fftExpanded != shouldBeFullscreen)
            toggleFftExpanded();
    }

    void selectGenreForTesting (int index)
    {
        genreProfileIndex = index;
        applyGenreVisibility();
    }

    void setGenreSleeveForTesting (bool enabled, bool corridor, bool median,
                                   int rangeIndex, int slopeIndex, bool onReference = true)
    {
        genreSleeveEnabled = enabled;
        genreSleeveCorridor = corridor;
        genreSleeveMedian = median;
        genreSleeveRangeIndex = rangeIndex;
        genreSleeveSlopeIndex = slopeIndex;
        sleeveOnReference = onReference;
        applyGenreSleeveSettings();
        repaint();
    }

    void setShowReferenceCurveForTesting (bool shouldShow)
    {
        showReferenceCurve = shouldShow;
        spectrumView.setShowReferenceCurve (shouldShow);
        repaint();
    }

    void setSleeveOnReferenceForTesting (bool shouldUseReference)
    {
        sleeveOnReference = shouldUseReference;
        applyGenreSleeveSettings();
        repaint();
    }

    void setPhonePreviewForTesting (bool enabled)
    {
        phonePreview = enabled;
        processor.setPhonePreview (enabled);
        repaint();
    }

    bool phonePreviewForTesting() const noexcept
    {
        return processor.isPhonePreview();
    }

    void openGenreSleevePanelForTesting()
    {
        showGenreSleevePanel (localPointToGlobal (getLocalBounds().getCentre()));
    }

    bool isGenreSleevePanelOpen() const noexcept { return genreSleevePanel != nullptr; }
    void closeGenreSleevePanelForTesting() { closeGenreSleevePanel(); }
    void setAverageTimeForTesting (int index)
    {
        averageTimeIndex = juce::jlimit (0, 4, index);
        averageCurveValid = false;
    }

    float averageCurveDbForTesting (int bin) const
    {
        return averageCurve[(size_t) juce::jlimit (0, (int) averageCurve.size() - 1, bin)];
    }

    float liveDbForTesting (int bin) const
    {
        return analyzer.levels()[(size_t) juce::jlimit (0, SpectrumAnalyzer::numBins - 1, bin)];
    }

    void setHelpLanguageForTesting (int language)
    {
        if (helpOverlay != nullptr)
            helpOverlay->setLanguage (language);
    }
    void setRangeForTesting (float lowHz, float highHz) { applyRange (lowHz, highHz); }
    void cycleGenreForTesting (int delta) { cycleGenre (delta); }
    int genreProfileForTesting() const noexcept { return genreProfileIndex; }
   #endif

    // Help page behind OPTIONS -> About.
    void updateGenreButton();

    // A standalone window restored onto a display that no longer exists opens
    // off-screen: the app runs, the menu bar shows it, and there is no window.
    // Pull it back onto the primary display when that happens.
    void ensureWindowVisible();
    void showHelp();
    void closeHelp();
    bool isHelpVisible() const noexcept { return helpOverlay != nullptr; }

    // User-facing scale change: grows the window when the requested scale does
    // not fit, so the layout never has to shrink individual panels.
    void applyUiScalePercent (int percent);

    void setInterfaceTheme (int index)
    {
        theme::setTheme (index);
        applyTheme();
    }

    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    // Freezes the current averaged spectrum as a reference curve.
    void captureReference();

    void setGuidesEnabled (bool enabled);

    // Snapshot/QA hook: same path as the Display menu, PRO gate included.
    void setShowStereoField (bool shouldShow);

    // One entry point for a dropped file: false loads it as reference, true
    // runs the offline report.
    void handleDroppedFile (const juce::File& file, bool asReport);

    // Standalone only: meter what the computer plays instead of a DAW.
    void toggleSystemAudio();
    void stopSystemAudio();
    void showSystemAudioPermissionDialog();

    void timerCallback() override;
    bool keyPressed (const juce::KeyPress& key) override;

private:
    void appendScope (const float* left, const float* right, int numSamples) noexcept;
    void prepareScopeBuffer (double sampleRate);
    void resetDisplay();
    void cycleSpan();
    void toggleFftExpanded();
    void applyRange (float lowHz, float highHz);
    void syncSnapshots();
    void chooseReferenceFile();
    void loadReferenceFile (const juce::File& file);

    // Offline analysis of a whole file, then a PDF report card.
    void exportTrackReport (const juce::File& file);

    void selectSource (bool reference);
    void toggleReferencePlay();
    void toggleReferenceLoop();
    void stopReference();
    void updateReferenceGain();
    void showFftMenu();
    bool isFull() const { return LudensScopeLicence::isUnlocked(); }
    void showUnlockDialog();
    void applyEdition();
    void applyFftMenu (int result);
    void applyFftSettings (const LudensScopeProcessor::FftSettings& settings);
    void saveFftSettings();
    void exportSnapshots();
    void showGuidesMenu();
    void toggleGuideSolo (int index);
    void clearGuideSolo();
    void applyViewSettings (const LudensScopeProcessor::ViewSettings& settings);
    void saveViewSettings();
    void applyReferenceSettings();
    void refreshReferenceCurve();
    float computeMatchOffsetDb() const;
    void selectReferenceSlot (int slot);
    void toggleLevelMatch();
    void toggleMirror();
    void showThemeMenu();
    void applyTheme();
    void applyGainStaging();
    void updateMatchSuggestions();
    void applyGenreVisibility();
    void applyGenreSleeveSettings();
    void cycleGenre (int delta);
    void showGenreSleevePanel (juce::Point<int> screenPosition);
    void closeGenreSleevePanel();
    void resetGenreSleeveSettings();
    bool genreFeatureEnabled() const noexcept
    {
        // Experimental GENRES lives only in the fullscreen FFT.
        return isFull() && experimentalGenres && fftExpanded;
    }

    void selectSnapshotSlot (int slot);
    void cycleSnapshotSlot();
    void updateSnapButton();

    bool hasMatchSource() const noexcept
    {
        if (matchSource == 1)
            return genreFeatureEnabled()
                && genreProfileIndex >= 0 && genreProfileIndex < genreprofiles::count();

        return hasReference;
    }

    static juce::Array<juce::Component::SafePointer<LudensScopeEditor>>& openEditors();
    void checkForUpdates();
    void runAutomaticUpdateCheck();
    void refreshUpdateCue();
    void showUpdateBanner (const UpdateInfo& info, bool respectDismissed = true);
    void dismissUpdateBanner();
    void layoutUpdateBanner();
    void handleUpdateResult (const UpdateInfo& info);
    void downloadUpdate (const UpdateInfo& info);
    void saveCurvePreset();
    void loadCurvePreset (int index);
    void deleteCurvePreset (int index);
    void applyTargetCurve (const juce::String& name);
    void clearTargetCurve();
    void undoReset();

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void exportViewPng();
    void applySmoothing();

    // The oscilloscope keeps a rolling capture, sized from the running sample
    // rate so the time window is the same at 44.1, 48, 96 or 192 kHz. The size
    // itself lives in scopeSize, filled in by prepareScopeBuffer().
    static constexpr double scopeSeconds = 3.2;
    static constexpr int readChunk = 16384;
    static constexpr int vuHoldTicks = 30; // ~1 s at 30 Hz

    LudensScopeProcessor& processor;

    std::unique_ptr<ScopeLookAndFeel> lookAndFeel;

    SpectrumView spectrumView;
    SpectrogramView spectrogramView;
    MeterPanel meterPanel;
    VuMeterView vuMeterView;
    VectorScopeView vectorScopeView;
    OscilloscopeView oscilloscopeView;

    juce::TextButton freezeButton { "FREEZE" };
    juce::TextButton resetButton  { "RESET" };
    juce::TextButton undoButton   { "UNDO" };
    DonateButton donateButton;
    juce::TextButton themeButton { "THEME" };
    juce::TextButton unlockButton { "UNLOCK" };
    ReferenceStrip referenceStrip;
    juce::TextButton origButton { "ORIG" };
    juce::TextButton refButton  { "REF" };
    juce::Image logoImage;
    juce::Image logoSource;
    juce::Rectangle<int> railBounds;
    float uiScale = 1.0f;
    juce::TextButton captureButton { "CAPTURE" };
    SnapButton snapButton;
    juce::TextButton spanButton { "SPAN 10" };
    juce::TextButton guidesButton { "GUIDES" };
    juce::TextButton fftButton { "OPTIONS" };
    juce::TextButton fullButton { "FULL" };
    juce::TextButton genreButton { "GENRE" };

    int timingPreset = 1;
    int guidePreset = 0;
    bool guidesEnabled = false;
    bool showPeakMarkers = true;
    bool showDifference = false;
    bool showSide = false;
    bool showStereoField = false;
    bool phonePreview = false;
    bool gainStaging = false;
    int vuZeroDbfs = -18;
    int vuInputSmoothingMs = 80;
    float lastVuRmsL = 0.0f, lastVuRmsR = 0.0f;
    int vuGapTicks = 0;
    bool wasAudioActive = false; // lets the idle timer skip static repaints
    bool showMatch = false;
    int matchSource = 0; // 0 = reference file, 1 = genre median
    bool experimentalGenres = false;
    bool genreSleeveEnabled = true;
    bool genreSleeveCorridor = true;
    bool genreSleeveMedian = true;
    int genreSleeveRangeIndex = genresleeve::defaultRangeIndex;
    int genreSleeveSlopeIndex = genresleeve::defaultSlopeIndex;
    bool showReferenceCurve = false;
    bool sleeveOnReference = true;
    std::unique_ptr<GenreSleevePanel> genreSleevePanel;
    std::unique_ptr<GenreSleeveDismissLayer> genreSleeveDismissLayer;
    std::unique_ptr<HelpOverlay> helpOverlay;
    bool hasReferenceBand = false;
    juce::String referenceBandPath;
    std::array<float, SpectrumAnalyzer::numBins> referenceLow {};
    std::array<float, SpectrumAnalyzer::numBins> referenceHigh {};
    juce::StringArray matchLines;
    int matchTick = 0;
    int uiScalePercent = 0;
    bool forceUiScale = false;
    bool showNoteGrid = false;
    int smoothingPreset = 0;
    int overlapPreset = 0;
    int differenceSource = 0;
    bool fileDragActive = false;
    int waterfallHistory = 2;
    int soloZone = -1;
    bool fftExpanded = false;
    int genreProfileIndex = -1;
    bool applyingSettings = false;

    // State captured before the last RESET.
    bool undoSnapshotValid = false;
    int undoSnapshotSlot = 0;
    std::array<float, SpectrumAnalyzer::numBins> undoSnapshotLevels {};
    std::array<float, SpectrumAnalyzer::numBins> undoAverage {};
    std::array<float, SpectrumAnalyzer::numBins> undoPeaks {};
    int undoTruePeakOvers = 0;
    float undoTruePeakHold = -100.0f;

    juce::String referencePath;
    double pendingReferenceLoopStart = -1.0;
    double pendingReferenceLoopEnd = -1.0;
    double pendingReferencePosition = 0.0;
    int lastReferenceGeneration = 0;
    int lastStateRevision = 0;

    std::unique_ptr<juce::FileChooser> referenceChooser;
    std::atomic<std::uint64_t> referenceLoadGeneration { 0 };
    std::shared_ptr<std::atomic<bool>> referenceLoadCancel;
    std::unique_ptr<juce::FileChooser> snapshotChooser;
    std::unique_ptr<juce::FileChooser> pngChooser;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;
    bool updateCheckRunning = false;
    juce::String pendingUpdateVersion;
    std::unique_ptr<UpdateBanner> updateBanner;
    void handleDownloadFinished (bool succeeded, const juce::String& message);
    void handleReferenceLoaded (const juce::File& file, int targetSlot, ReferenceAnalysis& analysis);

    CurvePresetStore curvePresets;
    std::array<float, SpectrumAnalyzer::numBins> targetCurve {};
    bool targetCurveActive = false;
    juce::String targetCurveName;
    bool levelMatch = true;
    bool mirror = false;


    float rangeLow = 20.0f;
    float rangeHigh = 20000.0f;
    int spanIndex = 0;

    std::array<float, SpectrumAnalyzer::numBins> referenceDb {};
    bool hasReference = false;
    // MATCH shifts the drawn reference curve onto the ORIG loudness; without it
    // the curve stays at the reference's own level.
    float referenceMatchOffsetDb = 0.0f;
    std::array<float, SpectrumAnalyzer::numBins> referenceDbMatched {};
    std::array<float, SpectrumAnalyzer::numBins> referenceLowMatched {};
    std::array<float, SpectrumAnalyzer::numBins> referenceHighMatched {};
    bool fullscreenReference = true;

    std::array<std::array<float, LudensScopeProcessor::snapshotBins>,
               LudensScopeProcessor::snapshotSlots> snapshots {};
    std::array<bool, LudensScopeProcessor::snapshotSlots> snapshotFilled {};
    int snapshotSlot = 0;
    int snapshotGeneration = -1;

    juce::Rectangle<int> leftColumnBounds;
    juce::Rectangle<int> waterfallDivider;
    // Share of the analysis column taken by the box under the spectrum. It was
    // the waterfall's split and is the oscilloscope's now; the name is kept
    // because it is the key this value is saved under.
    float waterfallRatio = 0.32f;
    bool draggingDivider = false;

    SystemAudioCapture systemCapture;
    juce::AudioBuffer<float> captureBuffer;
    juce::MidiBuffer captureMidi;
    bool systemAudioOn = false;
    bool reportExportBusy = false;

    SpectrumAnalyzer analyzer;
    SpectrumAnalyzer sideAnalyzer;
    StereoFieldAnalyzer stereoAnalyzer;
    std::vector<float> sideBuffer;
    TruePeakDetector truePeakLeft, truePeakRight;

    std::vector<float> readLeft, readRight;
    int scopeSize = 0;
    std::vector<float> scopeLeft, scopeRight;

    double preparedSampleRate = 0.0;
    bool frozen = false;
    float truePeakDb = -100.0f;
    float truePeakHoldDb = -100.0f;
    int truePeakHoldTicks = 0;
    // Average-time curve: the displayed spectrum can be smoothed over seconds
    // instead of frames, so the shape reads as tonal balance rather than as a
    // transient display. 0 = off.
    int averageTimeIndex = 0;
    std::array<float, SpectrumAnalyzer::numBins> averageCurve {};
    bool averageCurveValid = false;
    int samplePeakHoldTicks = 0;
    float samplePeakDb = -100.0f;
    float correlation = 0.0f;
    int truePeakOvers = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LudensScopeEditor)
};
