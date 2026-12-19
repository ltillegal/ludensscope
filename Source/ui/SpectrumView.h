#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

#include "GuidePresets.h"
#include "GenreProfiles.h"
#include "GenreSleeve.h"
#include "Theme.h"

class SpectrumView : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    SpectrumView()
    {
        setOpaque (true);
        setTooltip ("Wheel: zoom. Double-click: reset. Shift/Alt-click: solo a guide zone.");
    }

    static constexpr int numBins = 512;
    static constexpr int snapshotCount = 4;
    static constexpr float minFrequency = 20.0f;
    static constexpr float maxFrequency = 20000.0f;

    void setData (const float* levelsDb, const float* peaksDb) noexcept
    {
        std::copy (levelsDb, levelsDb + numBins, levels.begin());
        std::copy (peaksDb,  peaksDb  + numBins, peaks.begin());
        updateLiveSleeveAnchor();
    }

    void setReference (const float* referenceDb, bool active,
                       const float* low = nullptr, const float* high = nullptr) noexcept
    {
        if (referenceDb != nullptr)
            std::copy (referenceDb, referenceDb + numBins, reference.begin());

        hasReferenceBand = active && low != nullptr && high != nullptr;

        if (hasReferenceBand)
        {
            std::copy (low, low + numBins, referenceLow.begin());
            std::copy (high, high + numBins, referenceHigh.begin());
        }

        hasReference = active;
        repaint();
    }

    void setMatchSuggestions (const juce::StringArray& lines, bool show,
                              const juce::String& title = {})
    {
        matchLines = lines;
        showMatch = show;

        if (title.isNotEmpty())
            matchTitle = title;

        repaint();
    }

    void setShowMatch (bool show)
    {
        showMatch = show;
        repaint();
    }

    void setRange (float lowHz, float highHz) noexcept
    {
        rangeLow  = std::clamp (lowHz, minFrequency, maxFrequency / 1.01f);
        rangeHigh = std::clamp (highHz, rangeLow * 1.01f, maxFrequency);
        repaint();
    }

    void setGuides (bool shouldShow) noexcept
    {
        showGuides = shouldShow;
        repaint();
    }

    void setGuideZones (const std::vector<GuideZone>& zones)
    {
        guideZones = zones;
        repaint();
    }

    void setSoloZone (int zone) noexcept
    {
        soloZone = zone;
        repaint();
    }

    std::function<void (int)> onGuideSolo;

    void setSnapshots (const std::array<std::array<float, numBins>, snapshotCount>& data,
                       const std::array<bool, snapshotCount>& present,
                       int selected) noexcept
    {
        snapshots = data;
        snapshotPresent = present;
        selectedSnapshot = juce::jlimit (0, snapshotCount - 1, selected);
        repaint();
    }

    void setPeakMarkers (bool shouldShow) noexcept
    {
        showPeakMarkers = shouldShow;
        repaint();
    }

    void setDifferenceShading (bool shouldShow) noexcept
    {
        showDifference = shouldShow;
        repaint();
    }

    void setDifferenceSource (int source) noexcept
    {
        differenceSource = juce::jlimit (0, 2, source);
        repaint();
    }

    void setNoteGrid (bool shouldShow) noexcept
    {
        showNoteGrid = shouldShow;
        repaint();
    }

    void setSideData (const float* levelsDb, const float* peaksDb) noexcept
    {
        std::copy (levelsDb, levelsDb + numBins, sideLevels.begin());
        std::copy (peaksDb, peaksDb + numBins, sidePeaks.begin());
        hasSide = true;
    }

    void setShowSide (bool shouldShow) noexcept
    {
        showSide = shouldShow;
        repaint();
    }

    // Per-band stereo image: correlation (-1..1) and side/mid ratio in dB.
    void setStereoField (const float* corr, const float* sideMid) noexcept
    {
        std::copy (corr, corr + numBins, stereoCorrelation.begin());
        std::copy (sideMid, sideMid + numBins, stereoSideMid.begin());
        hasStereoField = true;
    }

    void setShowStereoField (bool shouldShow) noexcept
    {
        showStereoField = shouldShow;
        repaint();
    }

    bool hasReferenceCurve() const noexcept { return hasReference; }

    void setGenreProfile (int index) noexcept
    {
        genreIndex = juce::jlimit (-1, juce::jmax (0, genreprofiles::count() - 1), index);
        repaint();
    }

    // GENRES is opt-in under OPTIONS -> Experimental. When it is off the
    // header chip disappears and the corridor stays hidden, but the saved
    // profile is left untouched so re-enabling restores the selection.
    void setGenreFeatureEnabled (bool enabled)
    {
        if (genreFeatureEnabled == enabled)
            return;

        genreFeatureEnabled = enabled;
        updateSnapshotAreas();
        repaint();
    }

    int getGenreProfile() const noexcept { return genreIndex; }

    // Genre sleeve: the profile's shape is fixed, its level sits on the loaded
    // REF (or the live average). CORRIDOR is the p10-p90 band, MEDIAN its
    // centre line; both parts can be switched off from the right-click panel.
    void setGenreSleeve (bool enabled, bool corridor, bool median,
                         int rangeIndex, int slopeIndex, bool onReference = true) noexcept
    {
        sleeveEnabled = enabled;
        sleeveCorridor = corridor;
        sleeveMedian = median;
        sleeveRangeIndex = genresleeve::clampRange (rangeIndex);
        sleeveSlopeIndex = genresleeve::clampSlope (slopeIndex);
        sleeveOnReference = onReference;
        repaint();
    }

    // The dashed reference spectrum is optional: a loaded REF file can be used
    // for listening without covering the FFT with its curve.
    void setShowReferenceCurve (bool shouldShow) noexcept
    {
        if (showReferenceCurve == shouldShow)
            return;

        showReferenceCurve = shouldShow;
        repaint();
    }

    bool isReferenceCurveShown() const noexcept { return showReferenceCurve; }

    bool isGenreSleeveEnabled() const noexcept { return sleeveEnabled; }

    // Absolute genre index chosen from the genre menu.
    std::function<void (int)> onGenreSelect;

    // Arrow click on the centred genre chip: -1 / +1, wrapping around. The
    // editor owns the selection so it can persist it.
    std::function<void (int)> onGenreCycle;

    // Right-click in the plot or on the chip: open the sleeve settings panel at
    // this screen position.
    std::function<void (juce::Point<int>)> onSleeveSettings;

    // The header chip opens the genre menu in place.
    void openGenreMenu (juce::Component* target = nullptr) { showGenreMenu (target); }

    // The genre control lives on the rail now. The chip code stays for the
    // header-less layouts that still draw it, but the editor switches it off.
    void setGenreChipVisible (bool shouldShow)
    {
        if (showGenreChip == shouldShow)
            return;

        showGenreChip = shouldShow;
        updateSnapshotAreas();
        repaint();
    }

    void setReferencePlaceholder (const juce::String& text)
    {
        referencePlaceholder = text;
        repaint();
    }

    void setUiScale (float scale) noexcept
    {
        const float next = juce::jlimit (0.75f, 1.5f, scale);

        if (std::abs (next - uiScale) < 0.001f)
            return;

        uiScale = next;
        updateSnapshotAreas();
        repaint();
    }

    float getUiScale() const noexcept { return uiScale; }

    void resized() override { updateSnapshotAreas(); }

    void setGainStaging (bool enabled, float zeroDbfs) noexcept
    {
        gainStaging = enabled;
        vuZeroDbfs = zeroDbfs;
    }

    void setTargetCurve (const float* curveDb, bool active, const juce::String& name)
    {
        if (curveDb != nullptr)
            std::copy (curveDb, curveDb + numBins, targetCurve.begin());

        hasTargetCurve = active && curveDb != nullptr;
        targetCurveName = name;
        repaint();
    }

    std::function<void (int)> onSnapshotSelect;

    // Emitted when the user zooms with the wheel; the editor applies the range
    // to the waterfall as well so both views stay aligned.
    std::function<void (float, float)> onRangeChange;
    std::function<void()> onRangeReset;

    void mouseMove (const juce::MouseEvent& e) override
    {
        cursorActive = true;
        cursorPosition = e.position;

        const bool overGenre = genreFeatureEnabled && genreChipArea.contains (e.position);

        if (! overGenre && plotArea().contains (e.position))
        {
            setMouseCursor (juce::MouseCursor::CrosshairCursor);
            setTooltip ("Wheel: zoom. Double-click: reset. Shift/Alt-click: solo a guide zone.");
        }
        else if (overGenre)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);

            if (genreChipLeftArea.contains (e.position))
                setTooltip ("Previous genre");
            else if (genreChipRightArea.contains (e.position))
                setTooltip ("Next genre");
            else
                setTooltip ("GENRES: click for the list, arrows to cycle, right-click for sleeve settings");
        }
        else
        {
            setMouseCursor (juce::MouseCursor::NormalCursor);
            setTooltip (juce::String());
        }

        repaint();
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        cursorActive = false;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent& e,
                         const juce::MouseWheelDetails& wheel) override
    {
        const auto plot = plotArea();

        if (! plot.contains (e.position) || std::abs (wheel.deltaY) < 1.0e-4f)
            return;

        const float fraction = juce::jlimit (0.0f, 1.0f,
                                             (e.position.x - plot.getX()) / plot.getWidth());
        const float hz = frequencyForFraction (fraction);
        const float octaves = std::log2 (rangeHigh / rangeLow);
        const float newOctaves = juce::jlimit (0.5f, 9.966f,
                                               octaves * std::pow (2.0f, -wheel.deltaY * 0.35f));
        const float logSpan = std::log (2.0f) * newOctaves;

        float low = hz / std::exp (fraction * logSpan);
        float high = low * std::exp (logSpan);

        if (low < minFrequency)
        {
            high *= minFrequency / low;
            low = minFrequency;
        }

        if (high > maxFrequency)
        {
            low *= maxFrequency / high;
            high = maxFrequency;
        }

        if (onRangeChange)
            onRangeChange (low, high);
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (plotArea().contains (e.position) && onRangeReset)
            onRangeReset();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (genreFeatureEnabled && e.mods.isPopupMenu()
            && (genreChipArea.contains (e.position) || plotArea().contains (e.position)))
        {
            if (onSleeveSettings)
                onSleeveSettings (e.getScreenPosition());

            return;
        }

        if (genreFeatureEnabled && genreChipArea.contains (e.position))
        {
            if (genreChipLeftArea.contains (e.position))
            {
                if (onGenreCycle)
                    onGenreCycle (-1);
                else if (onGenreSelect)
                    onGenreSelect (genreIndex <= 0 ? genreprofiles::count() - 1 : genreIndex - 1);

                return;
            }

            if (genreChipRightArea.contains (e.position))
            {
                if (onGenreCycle)
                    onGenreCycle (1);
                else if (onGenreSelect)
                    onGenreSelect (genreIndex < 0 ? 0 : genreIndex + 1);

                return;
            }

            showGenreMenu (this);
            return;
        }

        const bool guideModifier = e.mods.isShiftDown() || e.mods.isAltDown();

        auto triggerGuide = [this, guideModifier] (juce::Point<float> pos)
        {
            if (! guideModifier || ! showGuides || ! plotArea().contains (pos))
                return;

            const auto plot = plotArea();
            const float fraction = juce::jlimit (0.0f, 1.0f,
                                                 (pos.x - plot.getX()) / plot.getWidth());
            const float hz = frequencyForFraction (fraction);

            for (size_t i = 0; i < guideZones.size(); ++i)
            {
                if (hz >= guideZones[i].low && hz <= guideZones[i].high)
                {
                    if (onGuideSolo)
                        onGuideSolo ((int) i);

                    return;
                }
            }
        };

        triggerGuide (e.position);
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        theme::drawPanel (g, bounds, theme::panelRadius, theme::backgroundAt (*this));

        auto area = bounds.reduced (12.0f);
        auto titleRow = area.removeFromTop (headerHeight);

        g.setFont (theme::detailFont (10.5f, uiScale));
        g.setColour (theme::textDim);
        g.drawText ("SPECTRUM  " + rangeText()
                        + (showStereoField && hasStereoField ? "   + STEREO" : juce::String()),
                    titleRow, juce::Justification::centredLeft);

        if (genreFeatureEnabled && showGenreChip)
            drawGenreChip (g);

        g.drawText ("dBFS", titleRow, juce::Justification::centredRight);

        const auto plot = area.withTrimmedBottom (14.0f).withTrimmedRight (24.0f);

        constexpr float minDb = -96.0f;
        constexpr float maxDb = 0.0f;

        const auto xFor = [&] (float fraction)
        {
            return plot.getX() + plot.getWidth() * juce::jlimit (0.0f, 1.0f, fraction);
        };

        const auto yFor = [&] (float db)
        {
            const float t = juce::jlimit (0.0f, 1.0f, (db - minDb) / (maxDb - minDb));
            return plot.getBottom() - plot.getHeight() * t;
        };

        g.setFont (theme::detailMonoFont (9.0f, uiScale));

        // Everything drawn over the plot (grid, guide zones, the stereo band)
        // is clipped to the plot's rounded corners. The clip is released with an
        // explicit restore below: a ScopedSaveState would live to the end of
        // paint() and clip away the fullscreen button, which sits in the panel
        // padding outside the plot.
        juce::Path plotClip;
        g.saveState();
        plotClip.addRoundedRectangle (plot, 6.0f * uiScale);
        g.reduceClipRegion (plotClip);

        // Note grid: octave C markers for tonal checks.
        if (showNoteGrid)
        {
            static const float noteHz[] = { 32.703f, 65.406f, 130.813f, 261.626f,
                                            523.251f, 1046.502f, 2093.005f, 4186.009f };

            g.setColour (theme::gridStrong.withAlpha (0.55f));

            for (const float hz : noteHz)
            {
                if (hz < rangeLow || hz > rangeHigh)
                    continue;

                const float x = xFor (fractionForHz (hz));
                g.drawVerticalLine ((int) std::round (x), plot.getY(), plot.getBottom());
            }
        }

        // The per-band stereo strip covers the bottom of the plot; everything
        // drawn near the bottom edge has to sit above it.
        const bool hasStereoStrip = showStereoField && hasStereoField;
        const float stereoStripHeight = hasStereoStrip
            ? juce::jlimit (6.0f, juce::jmax (6.0f, plot.getHeight() * 0.55f),
                            juce::jlimit (18.0f, 34.0f, 30.0f * uiScale))
            : 0.0f;

        // Placement guides: where the fundamental of each element usually sits.
        if (hasStereoStrip)
        {
            constexpr int corrSteps = 220;
            const float stripHeight = stereoStripHeight;
            const auto strip = plot.withTop (plot.getBottom() - stripHeight);

            g.setColour (theme::bg.withAlpha (0.35f));
            g.fillRect (strip);

            // Silhouette height reads side/mid in dB: the bottom is mono
            // (-30 dB), the 0 dB line means the band is as wide as it is mono.
            const auto widthToY = [&] (float fraction)
            {
                const float sideMid = levelAt (stereoSideMid, fraction);
                const float t = juce::jlimit (0.0f, 1.0f, (sideMid + 30.0f) / 40.0f);
                return strip.getBottom() - strip.getHeight() * t;
            };

            // Calm silhouette: the fill only says "this much side energy". The
            // correlation lives on the outline, so a red edge is immediately
            // readable against a neutral body.
            juce::Path body;
            body.startNewSubPath (strip.getX(), strip.getBottom());

            for (int c = 0; c <= corrSteps; ++c)
            {
                const float fraction = (float) c / (float) corrSteps;
                body.lineTo (strip.getX() + strip.getWidth() * fraction, widthToY (fraction));
            }

            body.lineTo (strip.getRight(), strip.getBottom());
            body.closeSubPath();

            g.setColour (theme::cold.withAlpha (0.22f));
            g.fillPath (body);

            const float zeroLineY = strip.getBottom() - strip.getHeight() * 0.75f;
            g.setColour (theme::textDim.withAlpha (0.40f));
            g.fillRect (strip.getX(), zeroLineY, strip.getWidth(), 1.0f);

            // Outline segment by segment: colour follows correlation, so the
            // band-mono-compatibility is read off the edge.
            for (int s2 = 1; s2 < corrSteps; ++s2)
            {
                const float f0 = (float) (s2 - 1) / (float) (corrSteps - 1);
                const float f1 = (float) s2 / (float) (corrSteps - 1);
                const float corr = 0.5f * (levelAt (stereoCorrelation, f0)
                                           + levelAt (stereoCorrelation, f1));

                g.setColour (colourForCorrelation (corr).withAlpha (0.95f));
                g.drawLine (strip.getX() + strip.getWidth() * f0, widthToY (f0),
                            strip.getX() + strip.getWidth() * f1, widthToY (f1), 1.4f);
            }

        }

        if (showGuides)
        {
            for (size_t zoneIndex = 0; zoneIndex < guideZones.size(); ++zoneIndex)
            {
                const auto& zone = guideZones[zoneIndex];

                const float low = juce::jmax (zone.low, rangeLow);
                const float high = juce::jmin (zone.high, rangeHigh);

                if (high <= low)
                    continue;

                const float x0 = xFor (fractionForHz (low));
                const float x1 = xFor (fractionForHz (high));
                const bool soloed = (int) zoneIndex == soloZone;

                g.setColour ((soloed ? theme::accent
                                     : (zoneIndex % 2 == 0 ? theme::cold : theme::accent))
                                 .withAlpha (soloed ? 0.10f : 0.035f));
                g.fillRect (juce::Rectangle<float> (x0, plot.getY(), x1 - x0, plot.getHeight()));

                g.setColour (soloed ? theme::accent.withAlpha (0.8f)
                                    : theme::panelLine.withAlpha (0.7f));
                g.drawVerticalLine ((int) std::round (x0), plot.getY(), plot.getBottom());

                if (soloed)
                    g.drawVerticalLine ((int) std::round (x1), plot.getY(), plot.getBottom());

                g.setFont (theme::detailFont (9.0f, uiScale));
                g.setColour (soloed ? theme::accent : theme::textDim.withAlpha (0.9f));
                g.drawText (zone.name,
                            juce::Rectangle<float> (x0, plot.getBottom() - stereoStripHeight - 12.0f,
                                                    x1 - x0, 11.0f),
                            juce::Justification::centred);
            }
        }

        for (float db = maxDb; db >= minDb; db -= 12.0f)
        {
            const float y = yFor (db);
            g.setColour (theme::grid);
            g.drawHorizontalLine ((int) std::round (y), plot.getX(), plot.getRight());
        }

        const float multipliers[] = { 1.0f, 2.0f, 5.0f };

        for (int decade = 1; decade <= 5; ++decade)
        {
            const float base = std::pow (10.0f, (float) decade);

            for (const float multiplier : multipliers)
            {
                const float hz = multiplier * base;

                if (hz < rangeLow * 0.999f || hz > rangeHigh * 1.001f)
                    continue;

                const float x = xFor (fractionForHz (hz));

                g.setColour (theme::grid);
                g.drawVerticalLine ((int) std::round (x), plot.getY(), plot.getBottom());
            }
        }

        const int steps = juce::jmax (2, (int) std::ceil (plot.getWidth()));

        juce::Path curve, filled;

        for (int s = 0; s < steps; ++s)
        {
            const float fraction = (float) s / (float) (steps - 1);
            const float x = xFor (fraction);
            const float y = yFor (levelAt (levels, fraction));

            if (s == 0)
            {
                curve.startNewSubPath (x, y);
                filled.startNewSubPath (x, plot.getBottom());
                filled.lineTo (x, y);
            }
            else
            {
                curve.lineTo (x, y);
                filled.lineTo (x, y);
            }
        }

        filled.lineTo (xFor (1.0f), plot.getBottom());
        filled.closeSubPath();

        g.setGradientFill (juce::ColourGradient::vertical (theme::accent.withAlpha (0.30f), plot.getY(),
                                                           theme::accent.withAlpha (0.01f), plot.getBottom()));
        g.fillPath (filled);

        drawGenreSleeve (g, plot, xFor, yFor, false);

        g.setColour (theme::accent.withAlpha (0.08f));
        g.strokePath (curve, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        g.setColour (theme::accent.withAlpha (0.18f));
        g.strokePath (curve, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        g.setColour (theme::accent);
        g.strokePath (curve, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        drawGenreSleeve (g, plot, xFor, yFor, true);

        juce::Path peakPath;

        for (int s = 0; s < steps; ++s)
        {
            const float fraction = (float) s / (float) (steps - 1);
            const float x = xFor (fraction);
            const float y = yFor (levelAt (peaks, fraction));

            if (s == 0) peakPath.startNewSubPath (x, y);
            else        peakPath.lineTo (x, y);
        }

        g.setColour (theme::accent2.withAlpha (0.55f));
        g.strokePath (peakPath, juce::PathStrokeType (1.0f));

        if (hasReference && showReferenceCurve)
        {
            if (hasReferenceBand)
            {
                juce::Path band;

                for (int s = 0; s < steps; ++s)
                {
                    const float fraction = (float) s / (float) (steps - 1);
                    const float x = xFor (fraction);
                    const float y = yFor (levelAt (referenceHigh, fraction));

                    if (s == 0) band.startNewSubPath (x, y);
                    else        band.lineTo (x, y);
                }

                for (int s = steps - 1; s >= 0; --s)
                {
                    const float fraction = (float) s / (float) (steps - 1);
                    band.lineTo (xFor (fraction), yFor (levelAt (referenceLow, fraction)));
                }

                band.closeSubPath();
                // The reference is neutral on purpose: the live curve is
                // already accent, and two cyan lines read as one. The legend
                // names both.
                g.setColour (theme::text.withAlpha (0.05f));
                g.fillPath (band);
            }

            juce::Path referencePath;

            for (int s = 0; s < steps; ++s)
            {
                const float fraction = (float) s / (float) (steps - 1);
                const float x = xFor (fraction);
                const float y = yFor (levelAt (reference, fraction));

                if (s == 0) referencePath.startNewSubPath (x, y);
                else        referencePath.lineTo (x, y);
            }

            const float dashes[] = { 5.0f, 4.0f };
            juce::Path dashed;
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, referencePath, dashes, 2);

            g.setColour (theme::text.withAlpha (0.85f));
            g.strokePath (dashed, juce::PathStrokeType (1.0f));
        }
        else if (referencePlaceholder.isNotEmpty())
        {
            const juce::Rectangle<float> hint (plot.getRight() - 250.0f, plot.getY() + 6.0f,
                                               250.0f, 18.0f);
            g.setColour (theme::panel.withAlpha (0.55f));
            g.fillRoundedRectangle (hint, 5.0f);
            g.setColour (theme::textDim);
            g.setFont (theme::detailFont (8.5f, uiScale));
            g.drawText (referencePlaceholder, hint, juce::Justification::centred);
        }

        if (hasTargetCurve)
        {
            juce::Path targetPath;

            for (int s = 0; s < steps; ++s)
            {
                const float fraction = (float) s / (float) (steps - 1);
                const float x = xFor (fraction);
                const float y = yFor (levelAt (targetCurve, fraction));

                if (s == 0) targetPath.startNewSubPath (x, y);
                else        targetPath.lineTo (x, y);
            }

            const float dashes[] = { 3.0f, 3.0f };
            juce::Path dashedTarget;
            juce::PathStrokeType (1.2f).createDashedStroke (dashedTarget, targetPath, dashes, 2);

            g.setColour (theme::accent2.withAlpha (0.9f));
            g.strokePath (dashedTarget, juce::PathStrokeType (1.2f));

            const juce::Rectangle<float> chip (plot.getCentreX() - 90.0f, plot.getY() + 6.0f,
                                               180.0f, 16.0f);
            g.setColour (theme::panel.withAlpha (0.85f));
            g.fillRoundedRectangle (chip, 4.0f);
            g.setColour (theme::accent2);
            g.setFont (theme::detailFont (8.5f, uiScale));
            g.drawText ("TARGET  " + targetCurveName.substring (0, 24), chip,
                        juce::Justification::centred);
        }

        for (int pass = 0; pass < 2; ++pass)
        {
            for (int slot = 0; slot < snapshotCount; ++slot)
            {
                if (! snapshotPresent[(size_t) slot])
                    continue;

                const bool selected = slot == selectedSnapshot;

                if ((pass == 0) == selected)
                    continue;

                juce::Path path;

                for (int s = 0; s < steps; ++s)
                {
                    const float fraction = (float) s / (float) (steps - 1);
                    const float x = xFor (fraction);
                    const float y = yFor (levelAt (snapshots[(size_t) slot], fraction));

                    if (s == 0) path.startNewSubPath (x, y);
                    else        path.lineTo (x, y);
                }

                const float dashes[] = { 4.0f, 4.0f };
                juce::Path dashed;
                juce::PathStrokeType (1.0f).createDashedStroke (dashed, path, dashes, 2);

                g.setColour (snapshotColour (slot).withAlpha (selected ? 0.95f : 0.45f));
                g.strokePath (dashed, juce::PathStrokeType (selected ? 1.3f : 0.9f));
            }
        }

        // Difference shading: A is the selected snapshot (or the live curve),
        // B depends on the selected source: next snapshot, REF FILE or live.
        if (showDifference)
        {
            const bool haveSnapshot = snapshotPresent[(size_t) selectedSnapshot];
            const float* curveB = nullptr;

            if (differenceSource == 1 && hasReference)
            {
                curveB = reference.data();
            }
            else if (differenceSource == 2)
            {
                curveB = levels.data();
            }
            else
            {
                if (haveSnapshot)
                {
                    for (int slot = 0; slot < snapshotCount; ++slot)
                    {
                        if (slot != selectedSnapshot && snapshotPresent[(size_t) slot])
                        {
                            curveB = snapshots[(size_t) slot].data();
                            break;
                        }
                    }
                }

                if (curveB == nullptr)
                    curveB = levels.data();
            }

            const int shadingSteps = juce::jmax (2, (int) std::ceil (plot.getWidth()));

            for (int s = 0; s < shadingSteps; ++s)
            {
                const float fraction = (float) s / (float) (shadingSteps - 1);
                const float x = xFor (fraction);
                const int bin = juce::jlimit (0, numBins - 1,
                                              (int) std::lround (fraction * (numBins - 1)));
                const float dbA = haveSnapshot
                    ? snapshots[(size_t) selectedSnapshot][(size_t) bin]
                    : levels[(size_t) bin];
                const float dbB = curveB[bin];

                const float yA = yFor (dbA);
                const float yB = yFor (dbB);

                g.setColour ((dbA >= dbB ? theme::accent : theme::hot).withAlpha (0.10f));
                g.fillRect (juce::Rectangle<float> (x, juce::jmin (yA, yB), 1.0f,
                                                    std::abs (yA - yB)));
            }
        }

        // Automatic markers on the strongest spectral peaks.
        if (showPeakMarkers)
        {
            struct Peak { int bin; float db; };

            std::vector<Peak> peaks;

            for (int i = 8; i < numBins - 8; ++i)
            {
                const float db = levels[(size_t) i];

                if (db < -84.0f)
                    continue;

                if (db >= levels[(size_t) (i - 1)] && db > levels[(size_t) (i + 1)])
                    peaks.push_back ({ i, db });
            }

            std::sort (peaks.begin(), peaks.end(),
                       [] (const Peak& a, const Peak& b) { return a.db > b.db; });

            std::vector<float> usedX;
            int drawn = 0;

            for (const auto& peak : peaks)
            {
                if (drawn >= 3)
                    break;

                const float fraction = (float) peak.bin / (float) (numBins - 1);
                const float hz = minFrequency * std::pow (maxFrequency / minFrequency, fraction);

                if (hz < rangeLow || hz > rangeHigh)
                    continue;

                const float x = xFor (fractionForHz (hz));

                bool crowded = false;

                for (const float other : usedX)
                {
                    if (std::abs (other - x) < 48.0f)
                        crowded = true;
                }

                if (crowded)
                    continue;

                usedX.push_back (x);
                ++drawn;

                const float y = yFor (peak.db);

                g.setColour (theme::accent2);
                g.fillEllipse (x - 2.0f, y - 2.0f, 4.0f, 4.0f);

                const juce::String label = formatHzShort (hz);
                const float labelY = (y - 18.0f < plot.getY() + 28.0f) ? y + 6.0f : y - 18.0f;

                g.setColour (theme::bg.withAlpha (0.7f));
                g.fillRoundedRectangle (x - 18.0f, labelY, 36.0f, 12.0f, 3.0f);

                g.setColour (theme::accent2);
                g.setFont (theme::detailMonoFont (8.5f, uiScale));
                g.drawText (label, juce::Rectangle<float> (x - 18.0f, labelY, 36.0f, 12.0f),
                            juce::Justification::centred);
            }
        }

        // Signature HUD: rough low / mid / high energy balance.
        {
            float bandPower[3] = {};

            for (int i = 0; i < numBins; ++i)
            {
                const float hz = minFrequency * std::pow (maxFrequency / minFrequency,
                                                          (float) i / (float) (numBins - 1));
                const float power = std::pow (10.0f, levels[(size_t) i] / 10.0f) * hz;
                const int band = hz < 250.0f ? 0 : (hz < 4000.0f ? 1 : 2);

                bandPower[band] += power;
            }

            const float total = bandPower[0] + bandPower[1] + bandPower[2];

            if (total > 1.0e-9f)
            {
                const char* labels[] = { "LOW", "MID", "HIGH" };
                const juce::Colour colours[] = { theme::cold, theme::accent, theme::accent2 };

                const float ps = uiScale;
                const float pillWidth = 74.0f * ps;
                const float pillHeight = 16.0f * ps;
                const float pillGap = 4.0f * ps;

                float x = plot.getX() + 8.0f * ps;
                const float y = plot.getY() + 6.0f * ps;

                for (int band = 0; band < 3; ++band)
                {
                    const juce::Rectangle<float> pill (x, y, pillWidth, pillHeight);

                    g.setColour (theme::bg.withAlpha (0.62f));
                    g.fillRoundedRectangle (pill, 7.0f * ps);
                    g.setColour (theme::panelLine.withAlpha (0.9f));
                    g.drawRoundedRectangle (pill, 7.0f * ps, 1.0f);

                    g.setColour (colours[band]);
                    g.fillEllipse (pill.getX() + 7.0f * ps, pill.getCentreY() - 1.5f * ps,
                                   3.0f * ps, 3.0f * ps);

                    g.setFont (theme::detailFont (8.5f, uiScale));
                    g.setColour (theme::textDim);
                    g.drawText (labels[band], pill.withTrimmedLeft (14.0f * ps),
                                juce::Justification::centredLeft);

                    g.setFont (theme::detailMonoFont (9.0f, uiScale));
                    g.setColour (theme::text);
                    g.drawText (juce::String (juce::roundToInt (100.0f * bandPower[band] / total)) + "%",
                                pill.withTrimmedRight (7.0f * ps), juce::Justification::centredRight);

                    x += pillWidth + pillGap;
                }
            }
        }

        // The M/S curve is drawn last: it used to sit under the difference
        // shading and under a strip, and its colour was close enough to the
        // live curve that "is it on?" was a fair question. Violet, thicker,
        // and on top.
        if (showSide && hasSide)
        {
            // A mono band has no side signal, and the analyser then sits on its
            // floor. Drawing that floor is a flat line along the bottom of the
            // plot that reads as a broken curve; leaving a gap says "nothing
            // wide here" instead.
            constexpr float silentSideDb = -92.0f;

            juce::Path sidePath;
            bool drawing = false;

            for (int s = 0; s < steps; ++s)
            {
                const float fraction = (float) s / (float) (steps - 1);
                const float level = levelAt (sideLevels, fraction);

                if (level <= silentSideDb)
                {
                    drawing = false;
                    continue;
                }

                const juce::Point<float> point (xFor (fraction), yFor (level));

                if (! drawing) { sidePath.startNewSubPath (point); drawing = true; }
                else           sidePath.lineTo (point);
            }

            g.setColour (juce::Colour (0xffc39bff));
            g.strokePath (sidePath, juce::PathStrokeType (1.7f));
        }

        drawSpectrumLegend (g, plot);

        // Suggested EQ: drawn after the curves and peak badges so its rows stay
        // readable, and low enough not to cover the LOW/MID/HIGH pills.
        if (showMatch && ! matchLines.isEmpty())
        {
            const int count = juce::jmin (4, matchLines.size());
            const float rowHeight = 11.0f * uiScale;
            const float headerHeight = 13.0f * uiScale;
            const juce::Rectangle<float> box (plot.getX() + 8.0f * uiScale,
                                              plot.getY() + 30.0f * uiScale,
                                              230.0f * uiScale,
                                              headerHeight + (float) count * rowHeight + 1.0f);
            g.setColour (theme::bg.withAlpha (0.92f));
            g.fillRoundedRectangle (box, 5.0f * uiScale);
            g.setColour (theme::panelLine);
            g.drawRoundedRectangle (box.reduced (0.5f), 5.0f * uiScale, 1.0f);

            g.setFont (theme::detailFont (8.0f, uiScale));
            g.setColour (theme::accent2);
            g.drawText (matchTitle,
                        box.reduced (7.0f * uiScale, 0.0f).removeFromTop (headerHeight),
                        juce::Justification::centredLeft);

            g.setFont (theme::detailFont (8.0f, uiScale));

            for (int i = 0; i < count; ++i)
            {
                g.setColour (theme::text);
                g.drawText (matchLines[i],
                            box.reduced (7.0f * uiScale, 0.0f)
                               .withTrimmedTop (headerHeight + (float) i * rowHeight)
                               .removeFromTop (rowHeight),
                            juce::Justification::centredLeft);
            }
        }

        g.restoreState();

        // The axis labels sit outside the plot rectangle, so they have to be
        // drawn after the rounded-corner clip is released. Drawn inside it they
        // were clipped away, which left the right and bottom margins empty.
        // Numeric scales read better in the monospaced face and the labels stop
        // jittering sideways when a digit changes.
        g.setFont (theme::detailMonoFont (9.0f, uiScale));
        g.setColour (theme::textDim);

        for (float db = maxDb; db >= minDb; db -= 12.0f)
        {
            const float y = yFor (db);
            // Centred in the narrow gutter; the y is clamped so the top "0" and
            // the bottom "-96" stay inside the plot instead of eating into the
            // title row above.
            const float labelY = juce::jlimit (plot.getY(), plot.getBottom() - 12.0f,
                                               y - 6.0f);
            g.drawText (juce::String ((int) db),
                        juce::Rectangle<float> (plot.getRight(), labelY,
                                                getWidth() - 12.0f - plot.getRight(), 12.0f),
                        juce::Justification::centred);
        }

        const float axisMultipliers[] = { 1.0f, 2.0f, 5.0f };

        for (int decade = 1; decade <= 5; ++decade)
        {
            const float base = std::pow (10.0f, (float) decade);

            for (const float multiplier : axisMultipliers)
            {
                const float hz = multiplier * base;

                if (hz < rangeLow * 0.999f || hz > rangeHigh * 1.001f)
                    continue;

                const float x = xFor (fractionForHz (hz));
                g.drawText (formatHzShort (hz),
                            juce::Rectangle<float> (x - 16.0f, plot.getBottom() + 1.0f, 32.0f, 12.0f),
                            juce::Justification::centred);
            }
        }

        if (cursorActive && plot.contains (cursorPosition))
        {
            const float fraction = juce::jlimit (0.0f, 1.0f,
                                                 (cursorPosition.x - plot.getX()) / plot.getWidth());
            const float hz = frequencyForFraction (fraction);

            const float levelDb = levelAt (levels, fraction);
            const float peakLevelDb = levelAt (peaks, fraction);
            const float referenceLevelDb = levelAt (reference, fraction);

            const bool hasSelectedSnapshot = snapshotPresent[(size_t) selectedSnapshot];
            const float snapshotLevelDb = hasSelectedSnapshot
                ? levelAt (snapshots[(size_t) selectedSnapshot], fraction)
                : 0.0f;

            const float x = xFor (fraction);
            const float y = yFor (levelDb);

            g.setColour (theme::text.withAlpha (0.45f));
            g.drawVerticalLine ((int) std::round (x), plot.getY(), plot.getBottom());

            g.setColour (theme::accent);
            g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);

            const int midi = (int) std::lround (69.0 + 12.0 * std::log2 (hz / 440.0));
            const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F",
                                        "F#", "G", "G#", "A", "A#", "B" };
            const juce::String note = juce::String (noteNames[((midi % 12) + 12) % 12])
                                      + juce::String (midi / 12 - 1);

            const juce::String line1 = formatHzLong (hz) + "  " + note + "   "
                                       + juce::String (levelDb, 1) + " dBFS";

            // Q of the nearest spectral peak, from its -3 dB width.
            float qValue = 0.0f;

            if (levelDb > -80.0f)
            {
                const int cursorBin = juce::jlimit (0, numBins - 1,
                    (int) std::lround (fraction * (float) (numBins - 1)));
                int peakBin = -1;

                for (int i = juce::jmax (1, cursorBin - 24);
                     i <= juce::jmin (numBins - 2, cursorBin + 24); ++i)
                {
                    if (levels[(size_t) i] >= levels[(size_t) (i - 1)]
                        && levels[(size_t) i] > levels[(size_t) (i + 1)]
                        && levels[(size_t) i] > -84.0f)
                    {
                        if (peakBin < 0 || levels[(size_t) i] > levels[(size_t) peakBin])
                            peakBin = i;
                    }
                }

                if (peakBin >= 0 && levels[(size_t) peakBin] - levelDb < 8.0f)
                {
                    const float threshold = levels[(size_t) peakBin] - 3.0f;
                    int left = peakBin;
                    int right = peakBin;

                    while (left > 0 && levels[(size_t) (left - 1)] > threshold)
                        --left;

                    while (right < numBins - 1 && levels[(size_t) (right + 1)] > threshold)
                        ++right;

                    const auto hzForBin = [] (int bin)
                    {
                        return minFrequency * std::pow (maxFrequency / minFrequency,
                                                        (float) bin / (float) (numBins - 1));
                    };

                    const float bandwidth = hzForBin (right) - hzForBin (left);
                    const float peakHz = hzForBin (peakBin);

                    if (bandwidth > 0.0f)
                        qValue = peakHz / bandwidth;
                }
            }

            juce::String line2 = "peak " + juce::String (peakLevelDb, 1) + " dBFS";

            if (qValue > 0.0f)
                line2 += "   Q " + juce::String (qValue, 1);

            const float difference = levelDb - referenceLevelDb;
            const juce::String line3 = "ref " + juce::String (referenceLevelDb, 1)
                                       + "   \xce\x94 " + (difference >= 0.0f ? "+" : "")
                                       + juce::String (difference, 1) + " dB";

            const float snapshotDifference = levelDb - snapshotLevelDb;
            const juce::String snapshotLine =
                juce::String::charToString ((juce::juce_wchar) ('A' + selectedSnapshot))
                + " " + juce::String (snapshotLevelDb, 1)
                + "   \xce\x94 " + (snapshotDifference >= 0.0f ? "+" : "")
                + juce::String (snapshotDifference, 1) + " dB";

            // Scaled with the font: at 125/150 % the fixed 196 px box cut the
            // values off with an ellipsis.
            const bool stereoReadout = showStereoField && hasStereoField;
            const float boxWidth = 196.0f * uiScale;
            const float lineHeight = 12.0f * uiScale;
            const float boxHeight = 34.0f * uiScale
                                    + (hasReference ? lineHeight : 0.0f)
                                    + (hasSelectedSnapshot ? lineHeight : 0.0f)
                                    + (stereoReadout ? lineHeight : 0.0f);

            const float gapX = 10.0f * uiScale;
            const float rawX = x > plot.getCentreX() ? x - boxWidth - gapX : x + gapX;
            const float boxX = juce::jlimit (plot.getX() + 4.0f * uiScale,
                                             plot.getRight() - boxWidth - 4.0f * uiScale, rawX);
            const juce::Rectangle<float> box (boxX, plot.getY() + 48.0f * uiScale + 4.0f,
                                              boxWidth, boxHeight);

            g.setColour (theme::bg.withAlpha (0.95f));
            g.fillRoundedRectangle (box, 7.0f);
            g.setColour (theme::text.withAlpha (0.14f));
            g.drawRoundedRectangle (box.reduced (0.5f), 7.0f, 1.0f);

            auto textArea = box.reduced (7.0f * uiScale, 4.0f * uiScale);

            g.setFont (theme::detailMonoFont (10.0f, uiScale));
            g.setColour (theme::text);
            g.drawText (line1, textArea.removeFromTop (lineHeight), juce::Justification::centredLeft);

            g.setColour (theme::textDim);
            g.drawText (line2, textArea.removeFromTop (lineHeight), juce::Justification::centredLeft);

            if (hasReference)
            {
                g.setColour (theme::text.withAlpha (0.8f));
                g.drawText (line3, textArea.removeFromTop (lineHeight),
                            juce::Justification::centredLeft);
            }

            if (hasSelectedSnapshot)
            {
                g.setColour (snapshotColour (selectedSnapshot));
                g.drawText (snapshotLine, textArea.removeFromTop (lineHeight),
                            juce::Justification::centredLeft);
            }

            if (stereoReadout)
            {
                const float corr = levelAt (stereoCorrelation, fraction);
                const float sideMid = levelAt (stereoSideMid, fraction);

                g.setColour (theme::textDim);
                g.drawText ("corr " + juce::String (corr, 2) + "   S/M "
                                + juce::String (sideMid, 1) + " dB",
                            textArea.removeFromTop (lineHeight),
                            juce::Justification::centredLeft);
            }
        }

    }

private:
    juce::Rectangle<float> plotArea() const
    {
        return getLocalBounds().toFloat()
            .reduced (12.0f)
            .withTrimmedTop (16.0f)
            .withTrimmedBottom (14.0f)
            .withTrimmedRight (24.0f);
    }

    // Hit areas must be valid before the first paint, otherwise the first
    // click on the GENRES chip is swallowed. The chip is centred like the
    // genre chips on a reference meter: arrows cycle, the name opens the list.
    void updateSnapshotAreas()
    {
        const auto titleRow = getLocalBounds().toFloat()
                                  .reduced (12.0f)
                                  .removeFromTop (headerHeight);
        const float s = uiScale;

        genreChipArea = {};
        genreChipLeftArea = {};
        genreChipRightArea = {};

        if (! genreFeatureEnabled || ! showGenreChip)
            return;

        // The chip is as wide as the longest genre name needs, so it never
        // resizes while you cycle through profiles, and it stays inside the
        // header band so growing it cannot push the plot down.
        const float arrowWidth = 20.0f * s;
        const auto chipFont = theme::labelFont (9.8f * s);
        float widestName = 0.0f;

        for (int i = 0; i < genreprofiles::count(); ++i)
        {
            const auto* profile = genreprofiles::all[i];

            if (profile != nullptr)
                widestName = juce::jmax (widestName,
                                         juce::GlyphArrangement::getStringWidth (
                                             chipFont, juce::String (profile->label).toUpperCase()));
        }

        const float maxWidth = juce::jmax (120.0f * s, titleRow.getWidth() * 0.55f);
        const float chipWidth = juce::jmin (widestName + 2.0f * arrowWidth + 16.0f * s, maxWidth);
        const float chipHeight = titleRow.getHeight();

        genreChipArea = juce::Rectangle<float> (titleRow.getCentreX() - chipWidth * 0.5f,
                                                titleRow.getY(),
                                                chipWidth,
                                                chipHeight);

        genreChipLeftArea = genreChipArea.withWidth (arrowWidth);
        genreChipRightArea = genreChipArea.withTrimmedLeft (genreChipArea.getWidth() - arrowWidth);
    }

    static constexpr float headerHeight = 16.0f;

    void drawGenreChip (juce::Graphics& g) const
    {
        if (genreChipArea.isEmpty())
            return;

        const float s = uiScale;
        const bool hover = cursorActive && genreChipArea.contains (cursorPosition);
        const bool hoverLeft = cursorActive && genreChipLeftArea.contains (cursorPosition);
        const bool hoverRight = cursorActive && genreChipRightArea.contains (cursorPosition);
        const auto* gp = genreIndex >= 0 && genreIndex < genreprofiles::count()
                             ? genreprofiles::all[genreIndex] : nullptr;

        const float radius = genreChipArea.getHeight() * 0.5f;

        g.setColour (hover ? theme::panelTop.brighter (0.14f)
                           : theme::panelTop.withAlpha (0.80f));
        g.fillRoundedRectangle (genreChipArea, radius);
        g.setColour ((gp != nullptr ? theme::accent2 : theme::panelLine)
                         .withAlpha (gp != nullptr ? 0.60f : 0.85f));
        g.drawRoundedRectangle (genreChipArea.reduced (0.5f), radius, 1.0f);

        const auto drawChevron = [&] (juce::Rectangle<float> area, bool pointsLeft, bool hot)
        {
            const float cx = area.getCentreX();
            const float cy = area.getCentreY();
            const float w = 3.0f * s;
            const float h = 4.4f * s;
            const float dir = pointsLeft ? -1.0f : 1.0f;

            juce::Path chevron;
            chevron.startNewSubPath (cx - dir * w, cy - h);
            chevron.lineTo (cx + dir * w, cy);
            chevron.lineTo (cx - dir * w, cy + h);

            g.setColour ((hot ? theme::accent : theme::textDim).withAlpha (hot ? 1.0f : 0.75f));
            g.strokePath (chevron, juce::PathStrokeType (1.3f * s,
                                                         juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
        };

        drawChevron (genreChipLeftArea, true, hoverLeft);
        drawChevron (genreChipRightArea, false, hoverRight);

        const auto text = genreChipArea.withTrimmedLeft (genreChipLeftArea.getWidth())
                                       .withTrimmedRight (genreChipRightArea.getWidth());

        const auto font = theme::labelFont (9.8f * s);
        const auto name = gp != nullptr ? juce::String (gp->label).toUpperCase()
                                        : juce::String ("GENRES OFF");
        const float nameWidth = juce::GlyphArrangement::getStringWidth (font, name);
        const float dot = 3.0f * s;
        const float gap = 6.0f * s;
        const float total = nameWidth + gap + dot;
        const float startX = text.getCentreX() - total * 0.5f;

        g.setColour ((gp != nullptr ? theme::accent2 : theme::textDim).withAlpha (0.9f));
        g.fillEllipse (startX, genreChipArea.getCentreY() - dot * 0.5f, dot, dot);

        g.setFont (font);
        g.setColour (gp != nullptr ? theme::text : theme::textDim);
        g.drawText (name,
                    juce::Rectangle<float> (startX + dot + gap, genreChipArea.getY(),
                                            nameWidth + 2.0f, genreChipArea.getHeight()),
                    juce::Justification::centredLeft);
    }

    float frequencyForFraction (float fraction) const noexcept
    {
        return rangeLow * std::pow (rangeHigh / rangeLow,
                                    juce::jlimit (0.0f, 1.0f, fraction));
    }

    float fractionForHz (float hz) const noexcept
    {
        return std::log (hz / rangeLow) / std::log (rangeHigh / rangeLow);
    }

    // Red when a band is anti-phase, amber near decorrelated, cyan when it is
    // fully mono-compatible.
    static juce::Colour colourForCorrelation (float corr) noexcept
    {
        if (corr <= 0.0f)
            return theme::hot;

        if (corr < 0.5f)
            return theme::hot.interpolatedWith (theme::accent2, corr / 0.5f);

        return theme::accent2.interpolatedWith (theme::accent, (corr - 0.5f) / 0.5f);
    }

    // The six metal profiles share one submenu instead of stretching the
    // top-level list. The labels are ASCII (the generated header guarantees
    // that), so the const char* constructor is safe here.
    static bool isMetalGenre (int index) noexcept
    {
        if (index < 0 || index >= genreprofiles::count())
            return false;

        const auto* gp = genreprofiles::all[index];

        if (gp == nullptr)
            return false;

        const juce::String label (gp->label);
        return label == "thrash" || label == "heavy" || label == "death"
            || label == "doom" || label == "core" || label == "black";
    }

    // Vinyl rips get their own profiles, labelled "<style> vinyl": the master
    // differs in the extremes and the menu should say which one you are picking.
    static bool isVinylGenre (int index) noexcept
    {
        if (index < 0 || index >= genreprofiles::count())
            return false;

        const auto* gp = genreprofiles::all[index];

        if (gp == nullptr)
            return false;

        return juce::String (gp->label).endsWith (" vinyl");
    }

    void showGenreMenu (juce::Component* target = nullptr)
    {
        const int count = genreprofiles::count();

        if (count <= 0)
            return;

        juce::PopupMenu metal;
        juce::PopupMenu vinyl;
        juce::PopupMenu menu;
        menu.addSectionHeader ("Genre profile");

        const int offId = count + 1;
        menu.addItem (offId, "Off - hide the corridor", true, genreIndex < 0);
        menu.addSeparator();

        for (int i = 0; i < count; ++i)
        {
            const auto* gp = genreprofiles::all[i];

            if (gp == nullptr || ! isMetalGenre (i) || isVinylGenre (i))
                continue;

            metal.addItem (i + 1,
                           juce::String (gp->label).toUpperCase()
                               + "   n=" + juce::String (gp->measured),
                           true, i == genreIndex);
        }

        bool metalAdded = false;

        for (int i = 0; i < count; ++i)
        {
            const auto* gp = genreprofiles::all[i];

            if (gp == nullptr)
                continue;

            if (isVinylGenre (i))
            {
                vinyl.addItem (i + 1,
                               juce::String (gp->label).toUpperCase()
                                   + "   n=" + juce::String (gp->measured),
                               true, i == genreIndex);
                continue;
            }

            if (isMetalGenre (i))
            {
                if (! metalAdded)
                {
                    if (metal.getNumItems() > 0)
                        menu.addSubMenu ("METAL", metal);

                    metalAdded = true;
                }

                continue;
            }

            menu.addItem (i + 1,
                          juce::String (gp->label).toUpperCase()
                              + "   n=" + juce::String (gp->measured),
                          true, i == genreIndex);
        }

        if (! metalAdded && metal.getNumItems() > 0)
            menu.addSubMenu ("METAL", metal);

        if (vinyl.getNumItems() > 0)
            menu.addSubMenu ("VINYL", vinyl);

        // The chip that used to open the sleeve panel is off, so the settings
        // need a home in the menu the button opens.
        const int sleeveSettingsId = count + 2;
        menu.addSeparator();
        menu.addItem (sleeveSettingsId, "Sleeve settings...", true, false);

        auto options = juce::PopupMenu::Options();

        if (target != nullptr && target != this)
            options = options.withTargetComponent (target);
        else if (! genreChipArea.isEmpty())
            options = options.withTargetScreenArea (localAreaToGlobal (genreChipArea.toNearestInt()));
        else
            options = options.withTargetComponent (this);

        juce::Component::SafePointer<SpectrumView> safe (this);

        menu.showMenuAsync (options, [safe, offId, sleeveSettingsId] (int result)
        {
            if (safe == nullptr || result <= 0)
                return;

            if (result == sleeveSettingsId)
            {
                if (safe->onSleeveSettings)
                {
                    const auto centre = safe->getScreenBounds().getCentre();
                    safe->onSleeveSettings (centre);
                }

                return;
            }

            if (result == offId)
            {
                if (safe->onGenreSelect)
                    safe->onGenreSelect (-1);
                else
                    safe->setGenreProfile (-1);

                return;
            }

            const int index = result - 1;

            if (index < 0 || index >= genreprofiles::count())
                return;

            if (safe->onGenreSelect)
                safe->onGenreSelect (index);
            else
                safe->setGenreProfile (index);
        });
    }

    // A tiny legend for the curves that share the plot. Without it the dashed
    // reference and the genre median are just two unexplained lines; the
    // reference placeholder owns this corner when the reference is not loaded.
    void drawSpectrumLegend (juce::Graphics& g, juce::Rectangle<float> plot) const
    {
        const bool sideRow = showSide && hasSide;

        if ((genreIndex < 0 && ! (hasReference && showReferenceCurve) && ! sideRow)
            || referencePlaceholder.isNotEmpty())
            return;

        const float s = uiScale;
        const bool refRow = hasReference && showReferenceCurve;
        const int rows = 1 + (genreIndex >= 0 ? 1 : 0) + (refRow ? 1 : 0) + (sideRow ? 1 : 0);
        const float rowHeight = 12.0f * s;
        const float width = 158.0f * s;
        const float height = 6.0f * s + rowHeight * (float) rows;
        juce::Rectangle<float> box (plot.getRight() - width - 6.0f * s,
                                    plot.getY() + 6.0f * s, width, height);

        g.setColour (theme::bg.withAlpha (0.62f));
        g.fillRoundedRectangle (box, 5.0f * s);
        g.setColour (theme::panelLine.withAlpha (0.8f));
        g.drawRoundedRectangle (box.reduced (0.5f), 5.0f * s, 1.0f);

        auto row = box.reduced (7.0f * s, 3.0f * s);

        const auto drawRow = [&] (const juce::String& label, juce::Colour colour,
                                  bool dashed)
        {
            auto r = row.removeFromTop (rowHeight);
            const float y = r.getCentreY();
            const float x0 = r.getX();
            const float x1 = r.getX() + 18.0f * s;

            g.setColour (colour);

            if (dashed)
            {
                for (float x = x0; x < x1; x += 7.0f * s)
                    g.fillRect (x, y - 0.6f * s, 4.0f * s, 1.2f * s);
            }
            else
            {
                g.fillRect (x0, y - 0.6f * s, x1 - x0, 1.2f * s);
            }

            g.setFont (theme::detailFont (8.0f, s));
            g.setColour (theme::textDim);
            g.drawText (label, r.withTrimmedLeft (23.0f * s),
                        juce::Justification::centredLeft);
        };

        drawRow ("LIVE", theme::accent, false);

        if (genreIndex >= 0)
        {
            const auto* gp = genreprofiles::all[juce::jlimit (0, genreprofiles::count() - 1,
                                                              genreIndex)];
            drawRow ("GENRE  " + (gp != nullptr ? juce::String (gp->label) : juce::String()),
                     theme::accent2, false);
        }

        if (refRow)
            drawRow ("REF", theme::text, true);

        // Without this the violet line is another unexplained curve.
        if (sideRow)
            drawRow ("SIDE  M/S", juce::Colour (0xffc39bff), false);
    }

    // Mean of a display curve over 100 Hz - 10 kHz. The REF and the sleeve
    // share this statistic, so the sleeve sits exactly on the REF's level.
    float medianCurveDb (const std::array<float, numBins>& data) const noexcept
    {
        double sum = 0.0;
        int count = 0;

        for (int i = 0; i < numBins; ++i)
        {
            const float hz = genresleeve::binFrequency (i, numBins);

            if (hz < genresleeve::anchorLowHz || hz > genresleeve::anchorHighHz)
                continue;

            sum += data[(size_t) i];
            ++count;
        }

        return count > 0 ? (float) (sum / (double) count) : -20.0f;
    }

    // Live placement without a REF: follow the mix, but slowly, so the sleeve
    // stays a stable target instead of dancing with the display ballistics.
    void updateLiveSleeveAnchor() noexcept
    {
        const float median = medianCurveDb (levels);

        if (median < -75.0f)
            return;

        if (! sleeveAnchorReady)
        {
            sleeveAnchorDb = median;
            sleeveAnchorReady = true;
            return;
        }

        sleeveAnchorDb += 0.08f * (median - sleeveAnchorDb);
    }

    // Moving average in log-frequency space (~1/3 octave radius). The profile
    // is built from 30 third-octave bands, so this removes the corners at the
    // band joints without changing the target's overall shape.
    static void smoothCurve (std::array<float, numBins>& data) noexcept
    {
        constexpr int radius = 20;
        const std::array<float, numBins> source = data;

        for (int i = 0; i < numBins; ++i)
        {
            const int from = juce::jmax (0, i - radius);
            const int to = juce::jmin (numBins - 1, i + radius);
            double sum = 0.0;

            for (int j = from; j <= to; ++j)
                sum += (double) source[(size_t) j];

            data[(size_t) i] = (float) (sum / (double) (to - from + 1));
        }
    }

    // Genre sleeve: the calibrated profile shape, converted to the display's
    // per-bin domain and anchored on the loaded REF (or the live average), so
    // the level matches the material while the shape stays the genre's. RANGE
    // trims the anchor, SLOPE tilts the sleeve around 1 kHz. The band is the
    // p10-p90 corridor, the line its median; either part can be hidden from the
    // right-click panel.
    template <typename XFor, typename YFor>
    void drawGenreSleeve (juce::Graphics& g, juce::Rectangle<float> plot,
                          XFor&& xFor, YFor&& yFor, bool outlinePass)
    {
        if (! genreFeatureEnabled || ! sleeveEnabled
            || (! sleeveCorridor && ! sleeveMedian)
            || genreIndex < 0 || genreprofiles::count() == 0)
            return;

        const auto* gp = genreprofiles::all[juce::jlimit (0, genreprofiles::count() - 1, genreIndex)];

        if (gp == nullptr)
            return;

        // The sleeve sits on the material: the loaded REF when "Sleeve on REF"
        // is enabled (OPTIONS -> Display), otherwise a slow average of the live
        // curve. The shape stays the genre profile and RANGE trims the level.
        const bool useReference = hasReference && sleeveOnReference;
        const float target = useReference ? medianCurveDb (reference) : sleeveAnchorDb;
        const float anchor = target - genresleeve::profileMeanDb (*gp);

        // Build the sleeve in the display domain, then smooth it: the profiles
        // are 30 third-octave bands, so raw interpolation has a corner at every
        // band centre. A ~1/3 octave moving average turns that into the
        // continuous target band the TBC-style sleeve reads as.
        std::array<float, numBins> medianDb {}, lowDb {}, highDb {};

        for (int i = 0; i < numBins; ++i)
        {
            const float hz = genresleeve::binFrequency (i, numBins);
            const float correction = genresleeve::bandToDisplayDb (hz);
            const float gain = genresleeve::gainDb (sleeveRangeIndex, sleeveSlopeIndex, hz);

            medianDb[(size_t) i] = gp->median[(size_t) i] + correction + anchor + gain;
            lowDb[(size_t) i] = gp->low[(size_t) i] + correction + anchor + gain;
            highDb[(size_t) i] = gp->high[(size_t) i] + correction + anchor + gain;
        }

        smoothCurve (medianDb);
        smoothCurve (lowDb);
        smoothCurve (highDb);

        // A sleeve, not a line: keep it at least +/-4.5 dB wide everywhere.
        for (int i = 0; i < numBins; ++i)
        {
            lowDb[(size_t) i] = juce::jmin (lowDb[(size_t) i], medianDb[(size_t) i] - 4.5f);
            highDb[(size_t) i] = juce::jmax (highDb[(size_t) i], medianDb[(size_t) i] + 4.5f);
        }

        // Draw the full calibrated profile range, not a shortened middle:
        // a curve that stops at 16 kHz reads as broken in a 20 kHz plot.
        // Draw from the bottom of the view: a sleeve cut at 25 Hz looked
        // truncated on a 20 Hz plot.
        const float fLow = rangeLow;
        const float fHigh = juce::jmin (rangeHigh, 20000.0f);

        if (fHigh <= fLow)
            return;

        const float startFraction = fractionForHz (fLow);
        const float endFraction = fractionForHz (fHigh);
        const int steps = juce::jmax (2, (int) std::ceil ((endFraction - startFraction) * plot.getWidth()));

        const auto makeMedian = [&]
        {
            juce::Path path;

            for (int s = 0; s < steps; ++s)
            {
                const float fraction = startFraction + (endFraction - startFraction)
                                                           * (float) s / (float) (steps - 1);
                const float x = xFor (fraction);
                const float y = yFor (levelAt (medianDb, fraction));

                if (s == 0) path.startNewSubPath (x, y);
                else        path.lineTo (x, y);
            }

            return path;
        };

        const auto makeBand = [&]
        {
            juce::Path path;

            for (int s = 0; s < steps; ++s)
            {
                const float fraction = startFraction + (endFraction - startFraction)
                                                           * (float) s / (float) (steps - 1);
                const float x = xFor (fraction);
                const float hi = yFor (levelAt (highDb, fraction));

                if (s == 0) path.startNewSubPath (x, hi);
                else        path.lineTo (x, hi);
            }

            for (int s = steps - 1; s >= 0; --s)
            {
                const float fraction = startFraction + (endFraction - startFraction)
                                                           * (float) s / (float) (steps - 1);
                path.lineTo (xFor (fraction), yFor (levelAt (lowDb, fraction)));
            }

            path.closeSubPath();
            return path;
        };

        // With a user reference loaded the sleeve stays on screen but fades
        // back: two competing references are unreadable.
        const float fade = hasReference ? 0.45f : 1.0f;

        if (! outlinePass)
        {
            if (sleeveCorridor)
            {
                const auto band = makeBand();

                // Amber, like the median line: a cyan band disappeared into
                // the cyan live curve and read as a smudge.
                g.setColour (theme::accent2.withAlpha (0.10f * fade));
                g.fillPath (band);
            }
            else if (sleeveMedian)
            {
                // The corridor off is the "single curtain" view: the median
                // line carries a soft fill so the target still reads as a body.
                juce::Path curtain = makeMedian();
                curtain.lineTo (xFor (endFraction), plot.getBottom());
                curtain.lineTo (xFor (startFraction), plot.getBottom());
                curtain.closeSubPath();

                g.setColour (theme::accent2.withAlpha (0.11f * fade));
                g.fillPath (curtain);
            }

            return;
        }

        if (sleeveCorridor)
        {
            const auto band = makeBand();
            g.setColour (theme::accent2.withAlpha (0.34f * fade));
            g.strokePath (band, juce::PathStrokeType (0.9f));
        }

        if (sleeveMedian)
        {
            const auto median = makeMedian();

            // A brighter line with a soft halo: the sleeve band alone reads as
            // a smudge, the median is what the eye follows.
            g.setColour (theme::accent2.withAlpha (0.20f * fade));
            g.strokePath (median, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));

            g.setColour (theme::accent2.withAlpha (0.98f * fade));
            g.strokePath (median, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
        }
    }

    float levelAt (const std::array<float, numBins>& data, float fraction) const noexcept
    {
        const float hz = frequencyForFraction (fraction);
        const float binF = std::log (hz / minFrequency)
                           / std::log (maxFrequency / minFrequency)
                           * (float) (numBins - 1);

        const int b0 = juce::jlimit (0, numBins - 1, (int) binF);
        const int b1 = juce::jmin (b0 + 1, numBins - 1);
        const float mix = juce::jlimit (0.0f, 1.0f, binF - (float) b0);

        const float v0 = data[(size_t) b0];
        const float v1 = data[(size_t) b1];

        if (hz >= 500.0f || b0 == b1)
            return v0 + mix * (v1 - v0);

        // Below 500 Hz a straight line between log bins still shows the
        // staircase as corners. A Catmull-Rom segment rounds those corners;
        // clamping to the two samples keeps it from ringing on sharp peaks.
        const int before = juce::jmax (0, b0 - 1);
        const int after  = juce::jmin (numBins - 1, b1 + 1);
        const float vm1 = data[(size_t) before];
        const float vp2 = data[(size_t) after];
        const float t2 = mix * mix;
        const float t3 = t2 * mix;
        const float rounded = 0.5f * ((2.0f * v0)
                                     + (-vm1 + v1) * mix
                                     + (2.0f * vm1 - 5.0f * v0 + 4.0f * v1 - vp2) * t2
                                     + (-vm1 + 3.0f * v0 - 3.0f * v1 + vp2) * t3);

        return juce::jlimit (juce::jmin (v0, v1), juce::jmax (v0, v1), rounded);
    }

    static juce::String formatHzShort (float hz)
    {
        if (hz >= 1000.0f)
        {
            const float k = hz / 1000.0f;
            return (k == std::floor (k) ? juce::String ((int) k) : juce::String (k, 1)) + "k";
        }

        return juce::String ((int) std::lround (hz));
    }

    static juce::String formatHzLong (float hz)
    {
        if (hz >= 1000.0f)
        {
            const float k = hz / 1000.0f;
            return (k == std::floor (k) ? juce::String ((int) k)
                                        : juce::String (k, k >= 10.0f ? 1 : 2)) + " kHz";
        }

        return juce::String ((int) std::lround (hz)) + " Hz";
    }

    static juce::Colour snapshotColour (int slot)
    {
        switch (slot)
        {
            case 0:  return theme::cold;
            case 1:  return theme::accent2;
            case 2:  return theme::hot;
            default: return theme::accent; // SNAP D follows the palette like A-C
        }
    }

    juce::String rangeText() const
    {
        const float octaves = std::log2 (rangeHigh / rangeLow);

        juce::String oct;

        if (octaves >= 9.9f)
            oct = "10 oct";
        else if (octaves < 2.0f)
            oct = juce::String (octaves, 1) + " oct";
        else
            oct = juce::String (juce::roundToInt (octaves)) + " oct";

        return formatHzLong (rangeLow) + " - " + formatHzLong (rangeHigh) + "  \xc2\xb7  " + oct;
    }

    std::array<float, numBins> levels {};
    std::array<float, numBins> peaks {};
    std::array<float, numBins> reference {};
    std::array<float, numBins> targetCurve {};
    std::array<float, numBins> sideLevels {};
    std::array<float, numBins> sidePeaks {};
    bool hasSide = false;
    bool showSide = false;

    std::array<float, numBins> stereoCorrelation {};
    std::array<float, numBins> stereoSideMid {};
    bool hasStereoField = false;
    bool showStereoField = false;

    std::array<std::array<float, numBins>, snapshotCount> snapshots {};
    std::array<bool, snapshotCount> snapshotPresent {};
    int selectedSnapshot = 0;
    juce::Rectangle<float> genreChipArea {};
    juce::Rectangle<float> genreChipLeftArea {};
    juce::Rectangle<float> genreChipRightArea {};
    bool genreFeatureEnabled = false;

    bool sleeveEnabled = true;
    bool sleeveCorridor = true;
    bool sleeveMedian = true;
    float sleeveAnchorDb = -20.0f;
    bool sleeveAnchorReady = false;
    bool sleeveOnReference = true;
    bool showReferenceCurve = true;
    int sleeveRangeIndex = genresleeve::defaultRangeIndex;
    int sleeveSlopeIndex = genresleeve::defaultSlopeIndex;

    bool hasReference = false;
    int genreIndex = 0;
    juce::String referencePlaceholder;
    bool hasTargetCurve = false;
    juce::String targetCurveName;
    bool cursorActive = false;
    bool showGuides = false;
    bool showGenreChip = true;
    std::vector<GuideZone> guideZones;
    int soloZone = -1;

    bool gainStaging = false;
    float vuZeroDbfs = -18.0f;
    bool hasReferenceBand = false;
    std::array<float, numBins> referenceLow {};
    std::array<float, numBins> referenceHigh {};
    bool showMatch = false;
    juce::StringArray matchLines;
    juce::String matchTitle { "REF MATCH  (mix vs reference)" };
    float uiScale = 1.0f;
    bool showPeakMarkers = true;
    bool showDifference = false;
    int differenceSource = 0;
    bool showNoteGrid = false;

    juce::Point<float> cursorPosition;

    float rangeLow = minFrequency;
    float rangeHigh = maxFrequency;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumView)
};
