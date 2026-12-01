#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>

#include "Theme.h"

class MeterPanel : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    MeterPanel()
    {
        setOpaque (true);
    }

    void setUiScale (float scale) noexcept
    {
        const float newScale = juce::jlimit (0.60f, 1.50f, scale);

        if (std::abs (newScale - uiScale) < 0.001f)
            return;

        uiScale = newScale;
        repaint();
    }

    // Returns true when a displayed value changed. The editor repaints only
    // then, so an idle meter does not invalidate its buffer every timer tick.
    bool setValues (float newMomentary, float newShortTerm, float newIntegrated,
                    float newTruePeak, float newSamplePeak, float newCorrelation,
                    float newTruePeakHold, float newLra, float newPlr,
                    std::uint64_t newClipSamples, int newTruePeakOvers) noexcept
    {
        bool changed = false;
        const auto assign = [&changed] (auto& target, auto value)
        {
            if (target != value)
            {
                target = value;
                changed = true;
            }
        };

        assign (momentary, newMomentary);
        assign (shortTerm, newShortTerm);
        assign (integrated, newIntegrated);
        assign (truePeak, newTruePeak);
        assign (samplePeak, newSamplePeak);
        assign (correlation, newCorrelation);
        assign (truePeakHold, newTruePeakHold);
        assign (lra, newLra);
        assign (plr, newPlr);
        assign (clipSamples, newClipSamples);
        assign (truePeakOvers, newTruePeakOvers);

        if (++historyTick >= 3)
        {
            historyTick = 0;

            if (historyValues[(size_t) historyWrite] != newShortTerm)
                changed = true;

            historyValues[(size_t) historyWrite] = newShortTerm;
            historyWrite = (historyWrite + 1) % historyCapacity;

            const int nextCount = juce::jmin (historyCapacity, historyCount + 1);

            if (nextCount != historyCount)
            {
                historyCount = nextCount;
                changed = true;
            }
        }

        return changed;
    }

    // Measured integrated loudness target in LUFS; values below -90 disable it.
    void clearHistory() noexcept
    {
        historyCount = 0;
        historyWrite = 0;
        repaint();
    }

    void setTarget (float lufs) noexcept
    {
        targetEnabled = lufs > -90.0f;
        targetLufs = targetEnabled ? lufs : -14.0f;
    }

    float getTarget() const noexcept { return targetEnabled ? targetLufs : -100.0f; }

    std::function<void (float)> onTargetChange;
    std::function<void()> onResetIntegrated;

    void mouseMove (const juce::MouseEvent& e) override
    {
        if (resetArea.contains (e.getPosition()))
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setTooltip ("Reset the integrated loudness and the 60 s history");
        }
        else if (targetArea.contains (e.getPosition()))
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setTooltip ("Integrated loudness target");
        }
        else
        {
            setMouseCursor (juce::MouseCursor::NormalCursor);
            setTooltip (juce::String());
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        setTooltip (juce::String());
    }

    void paint (juce::Graphics& g) override
    {
        juce::Graphics::ScopedSaveState saved (g);
        g.addTransform (juce::AffineTransform::scale (uiScale));

        const auto bounds = juce::Rectangle<float> (
            0.0f, 0.0f, (float) getWidth() / uiScale, (float) getHeight() / uiScale);

        theme::drawPanel (g, bounds, theme::panelRadius, theme::backgroundAt (*this));

        auto area = bounds.reduced (14.0f);

        auto header = area.removeFromTop (16.0f);
        g.setFont (theme::labelFont (10.5f));
        g.setColour (theme::textDim);
        g.drawText ("LOUDNESS", header, juce::Justification::centredLeft);

        g.setFont (theme::labelFont (9.0f));
        g.drawText ("BS.1770-4", header.withTrimmedLeft (62.0f),
                    juce::Justification::centredLeft);

        auto resetRect = header.removeFromRight (30.0f);
        resetArea = resetRect.transformedBy (juce::AffineTransform::scale (uiScale))
                             .toNearestInt();
        g.setFont (theme::labelFont (8.0f));
        g.setColour (theme::textDim);
        g.drawText ("RESET", resetRect, juce::Justification::centredRight);

        auto targetRect = header.removeFromRight (86.0f);
        targetArea = targetRect.transformedBy (juce::AffineTransform::scale (uiScale))
                                 .toNearestInt();

        g.setFont (theme::labelFont (10.0f));
        g.setColour (targetEnabled ? theme::accent2 : theme::textDim);
        g.drawText (targetEnabled ? "TGT " + juce::String (targetLufs, 1) : "TARGET",
                    targetRect.withTrimmedRight (12.0f), juce::Justification::centredRight);

        auto chevron = targetRect.removeFromRight (12.0f).withSizeKeepingCentre (7.0f, 4.0f);
        juce::Path chevronPath;
        chevronPath.addTriangle (chevron.getX(), chevron.getY(),
                                 chevron.getRight(), chevron.getY(),
                                 chevron.getCentreX(), chevron.getBottom());
        g.fillPath (chevronPath);

        drawLoudnessRow (g, area.removeFromTop (40.0f), "MOMENTARY", momentary, false);
        drawLoudnessRow (g, area.removeFromTop (40.0f), "SHORT-TERM", shortTerm, false);
        drawLoudnessRow (g, area.removeFromTop (40.0f), "INTEGRATED", integrated, true);

        area.removeFromTop (6.0f);

        // Everything below the history is a fixed readout (163 px in total), so
        // the history graph takes whatever is left: without this the panel ended
        // with an empty band in Lite, where the right column is ~150 px taller.
        constexpr float fixedBelowHistory = 6.0f + 1.0f + 8.0f + 14.0f + 30.0f + 16.0f
                                            + 6.0f + 15.0f * 3.0f + 6.0f + 1.0f + 8.0f
                                            + 14.0f + 8.0f;
        drawHistory (g, area.removeFromTop (juce::jmax (28.0f,
                                                       area.getHeight() - fixedBelowHistory)));

        area.removeFromTop (6.0f);
        g.setColour (theme::panelLine);
        g.fillRect (area.removeFromTop (1.0f));
        area.removeFromTop (8.0f);

        g.setFont (theme::labelFont (10.0f));
        g.setColour (theme::textDim);
        g.drawText ("TRUE PEAK", area.removeFromTop (14.0f), juce::Justification::centredLeft);

        auto peakRow = area.removeFromTop (30.0f);
        g.setFont (theme::monoFont (27.0f));
        g.setColour (theme::peakColour (truePeak));
        g.drawText (truePeak > -99.0f ? juce::String (truePeak, 1) : juce::String ("--"),
                    peakRow.removeFromLeft (peakRow.getWidth() * 0.58f),
                    juce::Justification::centredLeft);
        g.setFont (theme::labelFont (11.0f));
        g.setColour (theme::textDim);
        g.drawText ("dBTP", peakRow, juce::Justification::bottomLeft);

        g.setFont (theme::monoFont (9.5f));
        g.setColour (theme::textDim);
        g.drawText (truePeakHold > -99.0f ? "max " + juce::String (truePeakHold, 1)
                                          : juce::String ("max --"),
                    area.removeFromTop (12.0f), juce::Justification::centredRight);

        auto sampleRow = area.removeFromTop (16.0f);
        g.setFont (theme::labelFont (10.0f));
        g.setColour (theme::textDim);
        g.drawText ("SAMPLE PEAK", sampleRow, juce::Justification::centredLeft);
        g.setFont (theme::monoFont (11.0f));
        g.setColour (theme::text);
        g.drawText (samplePeak > -99.0f ? juce::String (samplePeak, 1) + " dBFS"
                                        : juce::String ("-- dBFS"),
                    sampleRow, juce::Justification::centredRight);

        area.removeFromTop (6.0f);
        drawInfoRow (g, area.removeFromTop (15.0f), "LRA",
                     lra >= 0.0f ? juce::String (lra, 1) + " LU" : juce::String ("--"),
                     theme::text);
        drawInfoRow (g, area.removeFromTop (15.0f), "PLR",
                     plr > -99.0f ? juce::String (plr, 1) + " dB" : juce::String ("--"),
                     theme::text);
        drawInfoRow (g, area.removeFromTop (15.0f), "CLIP",
                     juce::String ((juce::int64) clipSamples) + " smp / "
                         + juce::String (truePeakOvers) + " TP",
                     (clipSamples > 0 || truePeakOvers > 0) ? theme::hot : theme::textDim);

        area.removeFromTop (6.0f);
        g.setColour (theme::panelLine);
        g.fillRect (area.removeFromTop (1.0f));
        area.removeFromTop (8.0f);

        auto corrHeader = area.removeFromTop (14.0f);
        g.setFont (theme::labelFont (10.0f));
        g.setColour (theme::textDim);
        g.drawText ("CORRELATION", corrHeader, juce::Justification::centredLeft);
        g.setFont (theme::monoFont (11.0f));
        g.setColour (theme::text);
        g.drawText (juce::String (correlation, 2), corrHeader, juce::Justification::centredRight);

        auto bar = area.removeFromTop (8.0f);
        g.setColour (theme::grid);
        g.fillRoundedRectangle (bar, 4.0f);

        const float centreX = bar.getCentreX();
        const float halfWidth = bar.getWidth() * 0.5f;
        const float value = juce::jlimit (-1.0f, 1.0f, correlation);

        g.setColour (theme::gridStrong);
        g.drawVerticalLine ((int) centreX, bar.getY() - 2.0f, bar.getBottom() + 2.0f);

        juce::Rectangle<float> filled;

        if (value >= 0.0f)
            filled = { centreX, bar.getY(), halfWidth * value, bar.getHeight() };
        else
            filled = { centreX + halfWidth * value, bar.getY(), -halfWidth * value, bar.getHeight() };

        // Clip the fill to the rounded track, otherwise its ends stay square
        // inside a pill-shaped bar.
        juce::Path track;
        track.addRoundedRectangle (bar, 4.0f);

        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (track, {});

        g.setColour (value < -0.1f ? theme::hot : theme::accent);
        g.fillRect (filled);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (resetArea.contains (e.getPosition()))
        {
            if (onResetIntegrated)
                onResetIntegrated();

            return;
        }

        if (! targetArea.contains (e.getPosition()))
            return;

        juce::PopupMenu menu;
        menu.addItem (1, "-14.0 LUFS  (streaming)");
        menu.addItem (2, "-16.0 LUFS  (podcast)");
        menu.addItem (3, "-18.0 LUFS");
        menu.addItem (4, "-23.0 LUFS  (EBU R128)");
        menu.addSeparator();
        menu.addItem (5, "Target: off");

        juce::Component::SafePointer<MeterPanel> safe (this);

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                            [safe] (int result)
                            {
                                if (safe == nullptr || result <= 0)
                                    return;

                                const float values[] = { -14.0f, -16.0f, -18.0f, -23.0f, -100.0f };
                                const float chosen = values[juce::jlimit (0, 4, result - 1)];

                                safe->setTarget (chosen);

                                if (safe->onTargetChange)
                                    safe->onTargetChange (chosen);

                                safe->repaint();
                            });
    }

private:
    void drawLoudnessRow (juce::Graphics& g, juce::Rectangle<float> row,
                          const juce::String& label, float value, bool withTarget) const
    {
        auto textRow = row.removeFromTop (15.0f);

        g.setFont (theme::labelFont (10.0f));
        g.setColour (theme::text);
        g.drawText (label, textRow.removeFromLeft (textRow.getWidth() * 0.5f),
                    juce::Justification::centredLeft);

        const bool inTarget = withTarget && targetEnabled
                              && std::abs (value - targetLufs) <= 0.5f;

        const bool hasValue = value > -99.0f;

        g.setFont (theme::monoFont (12.0f));
        g.setColour (inTarget ? theme::accent : theme::text);
        g.drawText (hasValue ? juce::String (value, 1) + " LUFS" : juce::String ("--"),
                    textRow, juce::Justification::centredRight);

        auto bar = row.removeFromTop (7.0f);
        g.setColour (theme::grid);
        g.fillRoundedRectangle (bar, 3.5f);

        const float t = juce::jlimit (0.0f, 1.0f, (value + 60.0f) / 60.0f);

        if (t > 0.002f)
        {
            const auto colour = theme::levelColour (value);
            auto filled = bar.withWidth (bar.getWidth() * t);

            g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.55f), bar.getX(), bar.getY(),
                                                     colour, bar.getRight(), bar.getY(), false));
            g.fillRoundedRectangle (filled, 3.5f);
        }

        if (withTarget && targetEnabled)
        {
            const float targetT = juce::jlimit (0.0f, 1.0f, (targetLufs + 60.0f) / 60.0f);
            const float x = bar.getX() + bar.getWidth() * targetT;

            g.setColour (theme::text);
            g.fillRect (juce::Rectangle<float> (x - 0.75f, bar.getY() - 2.0f,
                                                1.5f, bar.getHeight() + 4.0f));

            if (hasValue)
            {
                const float delta = value - targetLufs;
                const juce::String deltaText = (delta >= 0.0f ? "+" : "")
                                               + juce::String (delta, 1) + " LU";

                g.setFont (theme::monoFont (9.0f));
                g.setColour (inTarget ? theme::accent : theme::textDim);
                g.drawText (deltaText, row.removeFromTop (10.0f),
                            juce::Justification::centredRight);
            }
        }
    }

    void drawHistory (juce::Graphics& g, juce::Rectangle<float> area) const
    {
        g.setColour (theme::grid);
        g.fillRoundedRectangle (area, 4.0f);

        if (historyCount < 2)
            return;

        constexpr float minDb = -60.0f;
        constexpr float maxDb = 0.0f;

        const auto yFor = [&] (float db)
        {
            const float t = juce::jlimit (0.0f, 1.0f, (db - minDb) / (maxDb - minDb));
            return area.getBottom() - area.getHeight() * t;
        };

        juce::Path path, filled;

        for (int k = 0; k < historyCount; ++k)
        {
            const int index = (historyWrite - historyCount + k + historyCapacity) % historyCapacity;
            const float x = area.getX() + area.getWidth() * (float) k
                            / (float) (historyCount - 1);
            const float y = yFor (historyValues[(size_t) index]);

            if (k == 0)
            {
                path.startNewSubPath (x, y);
                filled.startNewSubPath (x, area.getBottom());
                filled.lineTo (x, y);
            }
            else
            {
                path.lineTo (x, y);
                filled.lineTo (x, y);
            }
        }

        filled.lineTo (area.getRight(), area.getBottom());
        filled.closeSubPath();

        g.setGradientFill (juce::ColourGradient::vertical (theme::accent.withAlpha (0.25f), area.getY(),
                                                           theme::accent.withAlpha (0.02f), area.getBottom()));
        g.fillPath (filled);

        g.setColour (theme::accent.withAlpha (0.9f));
        g.strokePath (path, juce::PathStrokeType (1.2f));

        if (targetEnabled)
        {
            const float y = yFor (targetLufs);
            g.setColour (theme::accent2.withAlpha (0.6f));
            g.drawHorizontalLine ((int) std::round (y), area.getX(), area.getRight());
        }

        g.setFont (theme::labelFont (8.0f));
        g.setColour (theme::textDim);
        g.drawText ("60 s", area.reduced (5.0f, 2.0f), juce::Justification::topLeft);
        g.drawText ("-60.0", area.reduced (5.0f, 2.0f), juce::Justification::bottomRight);
    }

    void drawInfoRow (juce::Graphics& g, juce::Rectangle<float> row,
                      const juce::String& label, const juce::String& value,
                      juce::Colour valueColour) const
    {
        g.setFont (theme::labelFont (9.5f));
        g.setColour (theme::textDim);
        g.drawText (label, row, juce::Justification::centredLeft);

        g.setFont (theme::monoFont (10.5f));
        g.setColour (valueColour);
        g.drawText (value, row, juce::Justification::centredRight);
    }

    static constexpr int historyCapacity = 600;
    std::array<float, historyCapacity> historyValues {};
    int historyWrite = 0;
    int historyCount = 0;
    int historyTick = 0;

    float momentary = -100.0f;
    float shortTerm = -100.0f;
    float integrated = -100.0f;
    float truePeak = -100.0f;
    float samplePeak = -100.0f;
    float correlation = 0.0f;
    float truePeakHold = -100.0f;
    float lra = -1.0f;
    float plr = -100.0f;
    std::uint64_t clipSamples = 0;
    int truePeakOvers = 0;

    bool targetEnabled = true;
    float targetLufs = -14.0f;
    float uiScale = 1.0f;

    juce::Rectangle<int> targetArea, resetArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeterPanel)
};
