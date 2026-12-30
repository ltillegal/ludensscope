#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

#include "GenreLoudness.h"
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

            if (historyShortTerm[(size_t) historyWrite] != newShortTerm
                || historyMomentary[(size_t) historyWrite] != newMomentary
                || historyIntegrated[(size_t) historyWrite] != newIntegrated)
                changed = true;

            historyMomentary[(size_t) historyWrite] = newMomentary;
            historyShortTerm[(size_t) historyWrite] = newShortTerm;
            historyIntegrated[(size_t) historyWrite] = newIntegrated;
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
        hoverHistory = false;
        hoverHistoryIndex = -1;
        repaint();
    }

    void setGenreInfo (int index) noexcept
    {
        genreInfo = (index >= 0 && index < genreLoudness::count())
                        ? genreLoudness::all[index] : nullptr;
    }

    void setTarget (float lufs) noexcept
    {
        targetEnabled = lufs > -90.0f;
        targetLufs = targetEnabled ? lufs : -14.0f;
        selectedPreset = targetEnabled ? targetPresetIndex (targetLufs) : -1;
    }

    float getTarget() const noexcept { return targetEnabled ? targetLufs : -100.0f; }

    // Index into targetPresets() for the selected platform, or -1 for a custom
    // target / target off. Two platforms can share the same LUFS value (-14 is
    // Spotify, YouTube and Tidal), so the index is persisted next to the value.
    int getSelectedPreset() const noexcept { return targetEnabled ? selectedPreset : -1; }

    void setTargetPreset (int index) noexcept
    {
        const auto& presets = targetPresets();

        if (index < 0 || index >= (int) presets.size())
        {
            selectedPreset = -1;
            return;
        }

        targetEnabled = true;
        targetLufs = presets[(size_t) index].lufs;
        selectedPreset = index;
    }

    // Integrated loudness targets offered by the stepper and the menu. The
    // platform entries follow the documented reference levels and true-peak
    // ceilings; Spotify and Apple Music are modelled as also lifting quiet
    // masters (with a -1 dBTP ceiling), the rest only lower loud ones.
    struct TargetPreset
    {
        const char* name;
        const char* tag;
        float lufs;
        bool boosts;
    };

    static const std::vector<TargetPreset>& targetPresets()
    {
        static const std::vector<TargetPreset> presets = {
            { "SPOTIFY",     "SPOTIFY",  -14.0f, true  },
            { "APPLE MUSIC", "APPLE",    -16.0f, true  },
            { "YOUTUBE",     "YOUTUBE",  -14.0f, false },
            { "TIDAL",       "TIDAL",    -14.0f, false },
            { "PODCAST",     "PODCAST",  -16.0f, false },
            { "EBU R128",    "EBU R128", -23.0f, false },
            { "CLUB",        "CLUB",      -9.0f, false },
        };

        return presets;
    }

    static int targetPresetIndex (float lufs) noexcept
    {
        const auto& presets = targetPresets();

        for (size_t i = 0; i < presets.size(); ++i)
            if (std::abs (presets[i].lufs - lufs) < 0.05f)
                return (int) i;

        return -1;
    }

    // Gain a platform applies to this programme. Platforms that only lower
    // loud masters clamp the difference at zero; Spotify also lifts quiet
    // masters, but stops 1 dB below full scale to leave headroom for lossy
    // encoding (their documented example: -20 LUFS with a -5 dBTP peak is
    // lifted to -16, not -14). Positive result = the platform raises the mix.
    static float platformGain (float integrated, float truePeak, float target,
                               bool boosts) noexcept
    {
        if (integrated <= -99.0f)
            return 0.0f;

        const float gain = target - integrated;

        if (! boosts || gain <= 0.0f)
            return juce::jmin (0.0f, gain);

        // A quiet master is lifted only as far as the -1 dBTP headroom
        // allows; it is never lowered just because its peaks are high.
        if (truePeak > -99.0f)
            return juce::jmax (0.0f, juce::jmin (gain, -1.0f - truePeak));

        return gain;
    }

    static int steppedTargetIndex (int current, int step) noexcept
    {
        const int count = (int) targetPresets().size();

        // From "off" or a custom value either arrow lands on the first preset.
        if (current < 0)
            return 0;

        return ((current + step) % count + count) % count;
    }

    std::function<void (float)> onTargetChange;
    std::function<void()> onResetIntegrated;

    void mouseMove (const juce::MouseEvent& e) override
    {
        if (resetArea.contains (e.getPosition()))
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setTooltip ("Reset the integrated loudness and the 60 s history");
        }
        else if (prevArea.contains (e.getPosition()))
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setTooltip ("Previous loudness target");
        }
        else if (nextArea.contains (e.getPosition()))
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setTooltip ("Next loudness target");
        }
        else if (targetArea.contains (e.getPosition()))
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setTooltip ("Loudness target preset. The readout on the right is the gain the"
                        " platform applies and the true peak after it: Spotify and Apple"
                        " Music also lift quiet masters, but stop 1 dB below full scale;"
                        " YouTube, Tidal, Podcast, EBU R128 and Club only lower.");
        }
        else if (historyArea.contains (e.getPosition()) && historyCount >= 2)
        {
            setMouseCursor (juce::MouseCursor::CrosshairCursor);
            const int k = historyIndexAt (e.getPosition().x);

            if (k >= 0)
            {
                hoverHistory = true;

                if (hoverHistoryIndex != k)
                {
                    hoverHistoryIndex = k;
                    repaint();
                }

                const int slot = historySlot (k);
                const float seconds = (float) (historyCount - 1 - k)
                                      * (historySeconds / (float) (historyCapacity - 1));

                setTooltip ("Loudness history  -  " + juce::String (seconds, 1) + " s ago\n"
                            + "M " + juce::String (historyMomentary[(size_t) slot], 1)
                            + "   S " + juce::String (historyShortTerm[(size_t) slot], 1)
                            + "   I " + juce::String (historyIntegrated[(size_t) slot], 1)
                            + " LUFS");
            }
        }
        else
        {
            setMouseCursor (juce::MouseCursor::NormalCursor);
            setTooltip (juce::String());
        }

        const bool prevHot = prevArea.contains (e.getPosition());
        const bool nextHot = nextArea.contains (e.getPosition());
        const bool targetHot = targetArea.contains (e.getPosition());

        if (prevHot != hoverPrev || nextHot != hoverNext || targetHot != hoverTarget)
        {
            hoverPrev = prevHot;
            hoverNext = nextHot;
            hoverTarget = targetHot;
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        setTooltip (juce::String());

        if (hoverPrev || hoverNext || hoverTarget)
        {
            hoverPrev = hoverNext = hoverTarget = false;
            repaint();
        }

        if (hoverHistory)
        {
            hoverHistory = false;
            hoverHistoryIndex = -1;
            repaint();
        }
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

        // The preset stepper lives above the headline number: it explains
        // which target the big number is judged against, and what the
        // platform will do to a louder mix.
        area.removeFromTop (5.0f);
        drawTargetRow (g, area.removeFromTop (18.0f));

        // The integrated value is the headline of the whole panel: one big
        // number, a status pill, a genre reference line, and only then the
        // supporting meters.
        area.removeFromTop (5.0f);
        drawHero (g, area.removeFromTop (81.0f));
        area.removeFromTop (8.0f);

        auto meterRow = area.removeFromTop (44.0f);
        auto shortTermRow = meterRow.removeFromRight ((meterRow.getWidth() - 8.0f) * 0.5f);
        meterRow.removeFromRight (8.0f);
        drawCompactMeter (g, meterRow, "MOMENTARY", momentary);
        drawCompactMeter (g, shortTermRow, "SHORT-TERM", shortTerm);

        area.removeFromTop (8.0f);
        drawHistory (g, area.removeFromTop (juce::jlimit (34.0f, 160.0f, area.getHeight() - 146.0f)));

        area.removeFromTop (6.0f);
        g.setColour (theme::panelLine);
        g.fillRect (area.removeFromTop (1.0f));
        area.removeFromTop (6.0f);

        auto peakLabel = area.removeFromTop (12.0f);
        g.setFont (theme::labelFont (9.0f));
        g.setColour (theme::textDim);
        g.drawText ("TRUE PEAK", peakLabel, juce::Justification::centredLeft);

        auto peakCaption = peakLabel;
        g.setFont (theme::labelFont (9.0f));
        g.drawText ("dBTP", peakCaption.withTrimmedLeft (56.0f),
                    juce::Justification::centredLeft);
        g.setFont (theme::monoFont (9.0f));
        g.drawText (truePeakHold > -99.0f ? "max " + juce::String (truePeakHold, 1)
                                          : juce::String ("max --"),
                    peakLabel, juce::Justification::centredRight);

        auto peakRow = area.removeFromTop (30.0f);
        const bool peakValid = truePeak > -99.0f;

        auto peakState = theme::peakStatus (truePeak);

        // Spotify asks loud masters for -2 dBTP, not -1: show that as amber
        // even though the absolute ceiling itself is fine.
        if (peakState == theme::Status::good && targetEnabled && peakValid
            && integrated > targetLufs + 0.1f && truePeak > -2.0f)
            peakState = theme::Status::warn;

        g.setFont (theme::monoFont (26.0f));
        g.setColour (peakValid ? theme::statusColour (peakState) : theme::textDim);
        g.drawText (peakValid ? juce::String (truePeak, 1) : juce::String ("--"),
                    peakRow, juce::Justification::centredLeft);

        drawInfoRow (g, area.removeFromTop (14.0f), "SAMPLE PEAK",
                     samplePeak > -99.0f ? juce::String (samplePeak, 1) + " dBFS"
                                         : juce::String ("-- dBFS"),
                     theme::text);
        drawInfoRow (g, area.removeFromTop (14.0f), "LRA",
                     lra >= 0.0f ? juce::String (lra, 1) + " LU" : juce::String ("--"),
                     theme::text);
        drawInfoRow (g, area.removeFromTop (14.0f), "PLR",
                     plr > -99.0f ? juce::String (plr, 1) + " dB" : juce::String ("--"),
                     theme::text);
        drawInfoRow (g, area.removeFromTop (14.0f), "CLIP",
                     juce::String ((juce::int64) clipSamples) + " smp / "
                         + juce::String (truePeakOvers) + " TP",
                     (clipSamples > 0 || truePeakOvers > 0) ? theme::hot : theme::textDim);

        area.removeFromTop (6.0f);
        g.setColour (theme::panelLine);
        g.fillRect (area.removeFromTop (1.0f));
        area.removeFromTop (6.0f);

        // Without signal the correlation sits at 0, which would read as
        // "narrow" on a silent meter: keep it neutral until audio arrives.
        const bool corrValid = integrated > -99.0f;
        const auto corrStatus = corrValid ? theme::correlationStatus (correlation)
                                          : theme::Status::neutral;
        const auto corrColour = theme::statusColour (corrStatus);

        auto corrHeader = area.removeFromTop (14.0f);
        g.setFont (theme::labelFont (9.0f));
        g.setColour (theme::textDim);
        g.drawText ("CORRELATION", corrHeader, juce::Justification::centredLeft);

        auto corrValue = corrHeader.removeFromRight (40.0f);
        g.setFont (theme::monoFont (11.0f));
        g.setColour (corrColour);
        g.drawText (corrValid ? juce::String (correlation, 2) : juce::String ("--"),
                    corrValue, juce::Justification::centredRight);

        g.setFont (theme::boldFont (8.0f));
        g.setColour (corrColour.withAlpha (0.85f));
        g.drawText (correlationTag (corrStatus), corrHeader.withTrimmedRight (4.0f),
                    juce::Justification::centredRight);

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

        g.setColour (corrColour);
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

        if (prevArea.contains (e.getPosition()))
        {
            stepTarget (-1);
            return;
        }

        if (nextArea.contains (e.getPosition()))
        {
            stepTarget (1);
            return;
        }

        if (! targetArea.contains (e.getPosition()))
            return;

        const auto& presets = targetPresets();
        const int current = targetEnabled ? targetPresetIndex (targetLufs) : -1;

        juce::PopupMenu menu;
        menu.addSectionHeader ("Integrated loudness target");

        for (size_t i = 0; i < presets.size(); ++i)
            menu.addItem ((int) i + 1,
                          juce::String (presets[i].name) + "   "
                              + juce::String (presets[i].lufs, 1) + " LUFS",
                          true, (int) i == current);

        menu.addSeparator();
        menu.addItem (100, "-18.0 LUFS", true, std::abs (targetLufs + 18.0f) < 0.05f);
        menu.addItem (101, "Target: off", true, ! targetEnabled);

        juce::Component::SafePointer<MeterPanel> safe (this);

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                            [safe] (int result)
                            {
                                if (safe == nullptr || result <= 0)
                                    return;

                                float chosen = -100.0f;

                                if (result >= 1 && result <= (int) targetPresets().size())
                                {
                                    safe->setTargetPreset (result - 1);
                                    chosen = targetPresets()[(size_t) (result - 1)].lufs;
                                }
                                else if (result == 100)
                                {
                                    safe->setTarget (-18.0f);
                                    chosen = -18.0f;
                                }
                                else
                                {
                                    safe->setTarget (-100.0f);
                                }

                                if (safe->onTargetChange)
                                    safe->onTargetChange (chosen);

                                safe->repaint();
                            });
    }

private:
    static juce::String correlationTag (theme::Status status)
    {
        switch (status)
        {
            case theme::Status::bad:  return "OUT OF PHASE";
            case theme::Status::warn: return "NARROW";
            case theme::Status::good: return "STABLE";
            case theme::Status::cold: return "QUIET";
            case theme::Status::neutral: break;
        }

        return {};
    }

    void stepTarget (int delta)
    {
        const int current = targetEnabled ? selectedPreset : -1;
        const int next = steppedTargetIndex (current, delta);
        const float chosen = targetPresets()[(size_t) next].lufs;

        setTargetPreset (next);

        if (onTargetChange)
            onTargetChange (chosen);

        repaint();
    }

    static void drawArrow (juce::Graphics& g, juce::Rectangle<float> area,
                           bool pointsLeft, bool hovered)
    {
        const auto tri = area.withSizeKeepingCentre (6.0f, 9.0f);
        juce::Path path;

        if (pointsLeft)
            path.addTriangle (tri.getRight(), tri.getY(), tri.getRight(), tri.getBottom(),
                              tri.getX(), tri.getCentreY());
        else
            path.addTriangle (tri.getX(), tri.getY(), tri.getX(), tri.getBottom(),
                              tri.getRight(), tri.getCentreY());

        g.setColour (hovered ? theme::text : theme::textDim.withAlpha (0.8f));
        g.fillPath (path);
    }

    // One-line answer to "what will the platform do to this mix": the gain
    // a normalising service applies, or the plain distance to the reference.
    // The genre reference has its own line under the status pill, so the
    // target hint stays platform-only.
    const GenreLoudness* genreInfo = nullptr;

    juce::String targetHint (juce::Colour& colour) const
    {
        colour = theme::textDim;

        if (! targetEnabled || integrated <= -99.0f)
            return {};

        const int index = selectedPreset >= 0 && selectedPreset < (int) targetPresets().size()
                              ? selectedPreset : targetPresetIndex (targetLufs);
        const bool boosts = index >= 0 && targetPresets()[(size_t) index].boosts;
        const juce::String tag = index >= 0 ? juce::String (targetPresets()[(size_t) index].tag)
                                            : juce::String ("TGT");
        const float raw = integrated - targetLufs;
        const float gain = platformGain (integrated, truePeakHold, targetLufs, boosts);

        // The gain the platform applies, then what that gain does to the true
        // peak: the post-normalisation peak is the number to watch against the
        // -1 dBTP ceiling.
        const auto withPeak = [&] (juce::String text)
        {
            if (truePeakHold > -99.0f && std::abs (gain) > 0.05f)
            {
                const float peak = truePeakHold + gain;

                if (peak > -1.0f)
                {
                    colour = theme::hot;
                    text += "  TP +" + juce::String (peak, 1);
                }
                else
                {
                    text += juce::String::fromUTF8 ("  \u2192 TP ") + juce::String (peak, 1);
                }
            }

            return text;
        };

        if (boosts)
        {
            if (std::abs (gain) < 0.1f)
            {
                colour = theme::good;
                return tag + " on target";
            }

            if (gain < 0.0f)
            {
                colour = gain < -1.5f ? theme::hot : theme::accent2;
                return withPeak (tag + " " + juce::String (gain, 1) + " dB");
            }

            colour = theme::cold;
            return withPeak (tag + " +" + juce::String (gain, 1) + " dB");
        }

        colour = theme::statusColour (theme::lufsStatus (integrated, targetLufs, true));

        return withPeak (tag + " " + (raw >= 0.0f ? "+" : "") + juce::String (raw, 1) + " dB");
    }

    void drawTargetRow (juce::Graphics& g, juce::Rectangle<float> row)
    {
        const auto toScreen = [this] (juce::Rectangle<float> r)
        {
            return r.transformedBy (juce::AffineTransform::scale (uiScale)).toNearestInt();
        };

        auto prev = row.removeFromLeft (12.0f);
        prevArea = toScreen (prev);
        drawArrow (g, prev, true, hoverPrev);

        row.removeFromLeft (6.0f);

        const int index = targetEnabled ? selectedPreset : -1;
        const juce::String name = ! targetEnabled ? juce::String ("TARGET OFF")
                                  : index >= 0 ? juce::String (targetPresets()[(size_t) index].name)
                                               : juce::String ("CUSTOM");

        // The arrows frame the preset; the normalisation readout sits apart
        // on the right so it never reads as part of the control. Both the
        // name and the value are measured, so "-23.0" and "BROADCAST" fit
        // without a magic column width.
        const auto nameFont = theme::boldFont (8.2f);
        const float nameWidth = juce::jmin (row.getWidth() * 0.55f,
                                            juce::GlyphArrangement::getStringWidth (nameFont, name));
        auto nameRect = row.removeFromLeft (nameWidth);

        g.setFont (nameFont);
        g.setColour (! targetEnabled ? theme::textDim
                    : hoverTarget ? theme::accent : theme::text);
        g.drawText (name, nameRect, juce::Justification::centredLeft);

        const juce::String valueText = targetEnabled ? juce::String (targetLufs, 1)
                                                     : juce::String();
        const auto valueFont = theme::monoFont (10.0f);
        const float valueWidth = targetEnabled
                                    ? juce::GlyphArrangement::getStringWidth (valueFont, valueText)
                                    : 0.0f;
        auto valueRect = row.removeFromLeft (valueWidth + 6.0f);

        if (targetEnabled)
        {
            g.setFont (valueFont);
            g.setColour (theme::accent2);
            g.drawText (valueText, valueRect.withTrimmedLeft (6.0f),
                        juce::Justification::centredLeft);
        }

        targetArea = toScreen (nameRect.getUnion (valueRect));

        row.removeFromLeft (6.0f);

        auto next = row.removeFromLeft (12.0f);
        nextArea = toScreen (next);
        drawArrow (g, next, false, hoverNext);

        juce::Colour hintColour;
        const auto hint = targetHint (hintColour);

        if (hint.isNotEmpty())
        {
            g.setFont (theme::labelFont (8.0f));
            g.setColour (hintColour);
            g.drawText (hint, row.withTrimmedRight (2.0f), juce::Justification::centredRight);
        }
    }

    static void drawStatusPill (juce::Graphics& g, juce::Rectangle<float> area,
                                const juce::String& text, juce::Colour colour)
    {
        const float radius = area.getHeight() * 0.5f;

        g.setColour (colour.withAlpha (0.16f));
        g.fillRoundedRectangle (area, radius);
        g.setColour (colour.withAlpha (0.45f));
        g.drawRoundedRectangle (area.reduced (0.5f), radius, 1.0f);
        g.setColour (colour);
        g.setFont (theme::boldFont (8.0f));
        g.drawText (text, area, juce::Justification::centred);
    }

    void drawLevelBar (juce::Graphics& g, juce::Rectangle<float> bar, float value,
                       juce::Colour colour, bool withTarget) const
    {
        const float radius = bar.getHeight() * 0.5f;

        g.setColour (theme::grid);
        g.fillRoundedRectangle (bar, radius);

        juce::Path track;
        track.addRoundedRectangle (bar, radius);

        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (track, {});

        const float t = juce::jlimit (0.0f, 1.0f, (value + 60.0f) / 60.0f);

        if (value > -99.0f && t > 0.002f)
        {
            auto filled = bar.withWidth (bar.getWidth() * t);

            g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.45f), bar.getX(), bar.getY(),
                                                     colour, bar.getRight(), bar.getY(), false));
            g.fillRoundedRectangle (filled, radius);
        }

        // The tolerance window around the target is drawn on top of the fill:
        // "in target" stays visible even on a loud mix.
        if (withTarget && targetEnabled)
        {
            const auto xFor = [&] (float lufs)
            {
                return bar.getX() + bar.getWidth()
                                 * juce::jlimit (0.0f, 1.0f, (lufs + 60.0f) / 60.0f);
            };

            const float bandX = xFor (targetLufs - 0.7f);
            const float bandW = juce::jmax (4.0f, xFor (targetLufs + 0.7f) - bandX);
            g.setColour (theme::good.withAlpha (0.22f));
            g.fillRect (juce::Rectangle<float> (bandX, bar.getY(), bandW, bar.getHeight()));

            const float x = xFor (targetLufs);
            g.setColour (theme::text);
            g.fillRect (juce::Rectangle<float> (x - 0.75f, bar.getY() - 2.0f,
                                                1.5f, bar.getHeight() + 4.0f));
        }
    }

    void drawHero (juce::Graphics& g, juce::Rectangle<float> area) const
    {
        const bool valid = integrated > -99.0f;
        const auto status = theme::lufsStatus (integrated, targetLufs, targetEnabled);
        const auto colour = status == theme::Status::neutral ? theme::text
                                                             : theme::statusColour (status);
        const juce::String value = valid ? juce::String (integrated, 1) : juce::String ("--");

        auto valueRow = area.removeFromTop (43.0f);

        const auto heroFont = theme::monoFont (40.0f);
        g.setFont (heroFont);
        g.setColour (colour);
        g.drawText (value, valueRow, juce::Justification::topLeft);

        // The unit sits on the baseline of the big number, not under it: the
        // number keeps the visual weight and the unit stays a hint. The width
        // comes from the glyphs themselves, not from an average character.
        const float numberWidth = juce::GlyphArrangement::getStringWidth (heroFont, value);
        g.setFont (theme::labelFont (9.0f));
        g.setColour (theme::textDim);
        g.drawText ("LUFS", valueRow.withTrimmedLeft (numberWidth + 7.0f)
                                     .withTrimmedBottom (6.0f),
                    juce::Justification::bottomLeft);

        auto metaRow = area.removeFromTop (14.0f);

        if (targetEnabled && valid)
        {
            const float delta = integrated - targetLufs;
            juce::String text;

            switch (status)
            {
                case theme::Status::good: text = "IN TARGET"; break;
                case theme::Status::warn: text = delta >= 0.0f ? "HOT " : "QUIET "; break;
                case theme::Status::bad:  text = "OVER "; break;
                case theme::Status::cold: text = "QUIET "; break;
                case theme::Status::neutral: break;
            }

            if (status != theme::Status::good)
                text += (delta >= 0.0f ? "+" : "") + juce::String (delta, 1);

            const float pillWidth = juce::jmax (
                62.0f, juce::GlyphArrangement::getStringWidth (theme::boldFont (8.0f), text)
                           + 18.0f);

            drawStatusPill (g, metaRow.removeFromLeft (pillWidth)
                                        .withSizeKeepingCentre (pillWidth, 14.0f),
                            text, colour);
        }

        // The genre reference sits directly under the status pill: the pill
        // judges the mix against the platform target, this line against the
        // measured corridor of the selected genre. With no genre (Lite, or
        // GENRES -> Off) the row is omitted instead of leaving a blank gap.
        if (genreInfo != nullptr)
        {
            area.removeFromTop (2.0f);
            drawGenreRow (g, area.removeFromTop (11.0f));
            area.removeFromTop (2.0f);
        }

        drawLevelBar (g, area.removeFromTop (9.0f), integrated, colour, true);
    }

    // A dot, the genre name and the genre median. The dot is green while the
    // integrated reading is inside the measured [lufsLow, lufsHigh] corridor
    // and amber otherwise; the line itself has no frame or background.
    void drawGenreRow (juce::Graphics& g, juce::Rectangle<float> row) const
    {
        if (genreInfo == nullptr)
            return;

        const bool inCorridor = integrated > -99.0f
                                && integrated >= genreInfo->lufsLow
                                && integrated <= genreInfo->lufsHigh;

        auto dot = row.removeFromLeft (7.0f).withSizeKeepingCentre (5.0f, 5.0f);
        g.setColour (inCorridor ? theme::good : theme::accent2);
        g.fillEllipse (dot);
        row.removeFromLeft (4.0f);

        g.setFont (theme::labelFont (8.0f));
        g.setColour (theme::textDim);
        g.drawText (juce::String (genreInfo->label), row, juce::Justification::centredLeft);

        // The genre labels themselves stay ASCII; only the caption needs
        // UTF-8, so build it through fromUTF8 instead of the const char*
        // constructor. A proper minus sign reads better at this size than
        // the ASCII hyphen the number formatting produces.
        const juce::String value = juce::String (genreInfo->lufsMedian, 1)
                                       .replace ("-", juce::String::fromUTF8 ("\u2212"));

        g.setColour (theme::text.withAlpha (0.8f));
        g.drawText (juce::String::fromUTF8 ("типично ") + value,
                    row, juce::Justification::centredRight);
    }

    void drawCompactMeter (juce::Graphics& g, juce::Rectangle<float> area,
                           const juce::String& label, float value) const
    {
        auto textRow = area.removeFromTop (17.0f);

        g.setFont (theme::labelFont (8.5f));
        g.setColour (theme::textDim);
        g.drawText (label, textRow, juce::Justification::centredLeft);

        const bool valid = value > -99.0f;
        const auto status = theme::lufsStatus (value, targetLufs, targetEnabled);
        const auto colour = status == theme::Status::neutral ? theme::text
                                                             : theme::statusColour (status);

        g.setFont (theme::monoFont (13.0f));
        g.setColour (valid ? colour : theme::textDim);
        g.drawText (valid ? juce::String (value, 1) : juce::String ("--"),
                    textRow, juce::Justification::centredRight);

        area.removeFromTop (6.0f);
        drawLevelBar (g, area.removeFromTop (7.0f), value, valid ? colour : theme::gridStrong, false);
    }

    void drawHistory (juce::Graphics& g, juce::Rectangle<float> area)
    {
        historyArea = area.transformedBy (juce::AffineTransform::scale (uiScale))
                          .toNearestInt();

        // On the light palette the grid colour is a heavy grey: keep the plot
        // a light wash there so the curve stays the brightest thing.
        g.setColour (theme::isLight() ? theme::grid.withAlpha (0.30f) : theme::grid);
        g.fillRoundedRectangle (area, 4.0f);

        if (historyCount < 2)
            return;

        // Keep the target line in the middle of the plot: a window of
        // +/-12 LU around it shows the usual musical dynamics.
        const float minDb = targetEnabled ? targetLufs - 12.0f : -60.0f;
        const float maxDb = targetEnabled ? targetLufs + 12.0f : -6.0f;

        const auto yFor = [&] (float db)
        {
            const float t = juce::jlimit (0.0f, 1.0f, (db - minDb) / (maxDb - minDb));
            return area.getBottom() - area.getHeight() * t;
        };

        const auto xFor = [&] (int k)
        {
            return area.getX() + area.getWidth() * (float) k
                   / (float) (historyCount - 1);
        };

        const auto pathFor = [&] (const std::array<float, historyCapacity>& values)
        {
            juce::Path path;

            for (int k = 0; k < historyCount; ++k)
            {
                const float x = xFor (k);
                const float y = yFor (values[(size_t) historySlot (k)]);

                if (k == 0)
                    path.startNewSubPath (x, y);
                else
                    path.lineTo (x, y);
            }

            return path;
        };

        // The short-term fill is the body of the plot; momentary is the fast
        // reading, short-term the one the fill belongs to, and integrated the
        // long-term line the target is judged against.
        juce::Path shortPath = pathFor (historyShortTerm);
        juce::Path filled;

        for (int k = 0; k < historyCount; ++k)
        {
            const float x = xFor (k);
            const float y = yFor (historyShortTerm[(size_t) historySlot (k)]);

            if (k == 0)
            {
                filled.startNewSubPath (x, area.getBottom());
                filled.lineTo (x, y);
            }
            else
            {
                filled.lineTo (x, y);
            }
        }

        filled.lineTo (area.getRight(), area.getBottom());
        filled.closeSubPath();

        g.setGradientFill (juce::ColourGradient::vertical (theme::accent.withAlpha (0.10f), area.getY(),
                                                           theme::accent.withAlpha (0.0f), area.getBottom()));
        g.fillPath (filled);

        g.setColour (theme::cold.withAlpha (0.55f));
        g.strokePath (pathFor (historyMomentary), juce::PathStrokeType (0.9f));

        // Two soft passes under one crisp line: a cheap glow that keeps the
        // history readable over the panel gradient without blurring it.
        g.setColour (theme::accent.withAlpha (0.18f));
        g.strokePath (shortPath, juce::PathStrokeType (3.0f));
        g.setColour (theme::accent.withAlpha (0.95f));
        g.strokePath (shortPath, juce::PathStrokeType (1.4f));

        g.setColour (theme::accent2.withAlpha (0.95f));
        g.strokePath (pathFor (historyIntegrated), juce::PathStrokeType (1.3f));

        if (targetEnabled)
        {
            const float y = yFor (targetLufs);
            g.setColour (theme::good.withAlpha (0.6f));
            g.drawHorizontalLine ((int) std::round (y), area.getX(), area.getRight());
        }

        // Hover: a vertical line and a dot on the short-term curve; the
        // numbers themselves stay in the tooltip.
        if (hoverHistory && hoverHistoryIndex >= 0 && hoverHistoryIndex < historyCount)
        {
            const float x = xFor (hoverHistoryIndex);
            g.setColour (theme::text.withAlpha (0.35f));
            g.drawVerticalLine ((int) std::round (x), area.getY(), area.getBottom());

            const float y = yFor (historyShortTerm[(size_t) historySlot (hoverHistoryIndex)]);
            g.setColour (theme::accent);
            g.fillEllipse (juce::Rectangle<float> (x - 2.0f, y - 2.0f, 4.0f, 4.0f));
        }

        // Tiny colour key for the three readings.
        {
            auto legend = area.reduced (5.0f, 2.0f);
            g.setFont (theme::labelFont (7.0f));

            const auto chip = [&] (const char* text, juce::Colour colour)
            {
                const float w = juce::GlyphArrangement::getStringWidth (theme::labelFont (7.0f), text);
                g.setColour (colour);
                g.drawText (text, legend.removeFromLeft (w + 3.0f), juce::Justification::topLeft);
            };

            chip ("M", theme::cold.withAlpha (0.85f));
            chip ("S", theme::accent.withAlpha (0.95f));
            chip ("I", theme::accent2.withAlpha (0.95f));
        }

        g.setFont (theme::labelFont (7.5f));
        g.setColour (theme::textDim);
        g.drawText ("60 s", area.reduced (5.0f, 2.0f), juce::Justification::bottomLeft);
        g.drawText (juce::String (minDb, 0), area.reduced (5.0f, 2.0f),
                    juce::Justification::bottomRight);
    }

    void drawInfoRow (juce::Graphics& g, juce::Rectangle<float> row,
                      const juce::String& label, const juce::String& value,
                      juce::Colour valueColour) const
    {
        g.setFont (theme::labelFont (9.0f));
        g.setColour (theme::textDim);
        g.drawText (label, row, juce::Justification::centredLeft);

        g.setFont (theme::monoFont (10.5f));
        g.setColour (valueColour);
        g.drawText (value, row, juce::Justification::centredRight);
    }

    // Ring buffer slot for the k-th visible history sample (0 = oldest).
    int historySlot (int k) const noexcept
    {
        return (historyWrite - historyCount + k + historyCapacity) % historyCapacity;
    }

    // Maps a screen x coordinate to a visible sample index, or -1 when the
    // pointer is outside the plot.
    int historyIndexAt (int screenX) const noexcept
    {
        if (historyArea.getWidth() <= 0 || historyCount < 2)
            return -1;

        const float t = juce::jlimit (
            0.0f, 1.0f,
            (float) (screenX - historyArea.getX()) / (float) historyArea.getWidth());

        return juce::jlimit (0, historyCount - 1,
                             juce::roundToInt (t * (float) (historyCount - 1)));
    }

    static constexpr int historyCapacity = 600;
    static constexpr float historySeconds = 60.0f;
    std::array<float, historyCapacity> historyMomentary {};
    std::array<float, historyCapacity> historyShortTerm {};
    std::array<float, historyCapacity> historyIntegrated {};
    int historyWrite = 0;
    int historyCount = 0;
    int historyTick = 0;
    juce::Rectangle<int> historyArea;
    int hoverHistoryIndex = -1;
    bool hoverHistory = false;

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
    int selectedPreset = 0;
    float uiScale = 1.0f;

    juce::Rectangle<int> prevArea, nextArea, targetArea, resetArea;
    bool hoverPrev = false, hoverNext = false, hoverTarget = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeterPanel)
};
