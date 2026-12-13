#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "Theme.h"
#include "dsp/LoudnessMeter.h"

class OscilloscopeView : public juce::Component,
                          public juce::SettableTooltipClient
{
public:
    OscilloscopeView()
    {
        setTooltip ("Wheel: time window (speed). Shift+wheel: amplitude. Double-click: reset.");
        setOpaque (true);
    }

    void setData (const float* leftSamples, const float* rightSamples,
                  int numSamples, bool frozen)
    {
        left.assign (leftSamples, leftSamples + numSamples);
        right.assign (rightSamples, rightSamples + numSamples);
        isFrozen = frozen;
    }

    void setMomentaryLufs (float lufs) noexcept { momentaryLufs = lufs; }

    void setGainStaging (bool enabled, float zeroDbfs) noexcept
    {
        gainStaging = enabled;
        vuZeroDbfs = zeroDbfs;
    }

    void setSampleRate (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
    }

    int getWindowSamples() const noexcept { return windowSamples; }
    float getVerticalGain() const noexcept { return verticalGain; }

    void setUiScale (float scale) noexcept
    {
        const float next = juce::jlimit (0.75f, 1.5f, scale);

        if (std::abs (next - uiScale) < 0.001f)
            return;

        uiScale = next;
        repaint();
    }

    float getUiScale() const noexcept { return uiScale; }

    void setWindowSamples (int samples) noexcept
    {
        windowSamples = juce::jlimit (0, 1 << 20, samples);
        repaint();
    }

    void setVerticalGain (float gain) noexcept
    {
        verticalGain = juce::jlimit (0.25f, 8.0f, gain);
        repaint();
    }

    std::function<void()> onSettingsChanged;

    void mouseWheelMove (const juce::MouseEvent& e,
                         const juce::MouseWheelDetails& wheel) override
    {
        if (std::abs (wheel.deltaY) < 1.0e-4f)
            return;

        if (e.mods.isShiftDown())
        {
            verticalGain = juce::jlimit (0.25f, 8.0f,
                                         verticalGain * std::pow (2.0f, wheel.deltaY * 0.5f));
        }
        else
        {
            const int count = (int) left.size();

            if (count < 32)
                return;

            const int base = windowSamples > 0 ? windowSamples : count;
            const float factor = std::pow (2.0f, -wheel.deltaY * 0.5f);

            windowSamples = juce::jlimit (32, count, (int) std::lround ((float) base * factor));
        }

        repaint();

        if (onSettingsChanged)
            onSettingsChanged();
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        windowSamples = 0;
        verticalGain = 2.0f;
        repaint();

        if (onSettingsChanged)
            onSettingsChanged();
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        theme::drawPanel (g, bounds, theme::panelRadius, theme::backgroundAt (*this));

        auto area = bounds.reduced (12.0f * uiScale);

        const float us = juce::jmax (1.0f, uiScale);

        const int count = (int) juce::jmin (left.size(), right.size());
        const int window = windowSamples > 0
            ? juce::jmin (windowSamples, count)
            : count;

        const double milliseconds = 1000.0 * (double) window / sampleRate;
        const juce::String windowText = milliseconds >= 1000.0
            ? juce::String (milliseconds / 1000.0, 2) + " s"
            : juce::String (milliseconds, milliseconds < 10.0 ? 2 : 1) + " ms";

        const auto plot = area;

        g.setColour (theme::grid);
        g.drawHorizontalLine ((int) plot.getCentreY(), plot.getX(), plot.getRight());

        for (int i = 1; i < 4; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / 4.0f;
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        }

        if (count < 4)
            return;

        // The newest sample sits at the right edge, so the window ends there and
        // the trigger only nudges its start back to a rising zero crossing to
        // stop the waveform crawling. Searching from the front of the buffer
        // instead threw away up to half the window: the label said 3.2 s while
        // the drawn span was often half of that.
        int start = juce::jmax (0, count - window);
        const int triggerSpan = juce::jmin (start,
                                            juce::roundToInt (0.05 * sampleRate));

        for (int i = start; i > start - triggerSpan && i > 0; --i)
        {
            if (left[(size_t) (i - 1)] <= 0.0f && left[(size_t) i] > 0.0f)
            {
                start = i;
                break;
            }
        }

        const int drawCount = juce::jmin (count - start, window);
        const int columns = juce::jlimit (2, (int) juce::jmax (2.0f, plot.getWidth()), drawCount);

        const auto yFor = [&] (float sample)
        {
            return plot.getCentreY()
                   - juce::jlimit (-1.0f, 1.0f, sample * verticalGain) * plot.getHeight() * 0.46f;
        };

        if (gainStaging)
        {
            const float levels[] = { 0.0f, -6.0f, -12.0f, vuZeroDbfs };

            for (const float level : levels)
            {
                const float amplitude = juce::Decibels::decibelsToGain (level);
                const float y = yFor (amplitude);
                const bool zero = std::abs (level - vuZeroDbfs) < 0.01f;

                g.setColour (zero ? theme::accent2.withAlpha (0.60f)
                                  : theme::textDim.withAlpha (0.25f));
                g.drawHorizontalLine ((int) std::round (y), plot.getX(), plot.getRight());

                g.setFont (theme::detailFont (8.0f, uiScale));
                g.setColour (zero ? theme::accent2 : theme::textDim);
                // At the top reference line there is no room above: put the
                // label below it instead of spilling into the panel padding.
                const float labelY = y - 9.0f * us >= plot.getY()
                                         ? y - 9.0f * us
                                         : y + 1.0f * us;
                g.drawText (zero ? "0 VU" : juce::String ((int) level) + " dB",
                            juce::Rectangle<float> (plot.getX() + 4.0f * us, labelY,
                                                    56.0f * us, 9.0f * us),
                            juce::Justification::centredLeft);
            }
        }

        // One filled envelope from both channels, smoothed across a few
        // columns: the stereo pair is usually nearly identical, and drawing two
        // translucent bodies on top of each other read as stripes rather than
        // as a waveform. The thin per-channel lines keep the stereo difference.
        const auto xAt = [&] (int c)
        {
            return plot.getX() + plot.getWidth() * (float) c / (float) (columns - 1);
        };

        const auto buildEnvelope = [&] (const std::vector<float>& a,
                                        const std::vector<float>& b,
                                        std::vector<float>& tops,
                                        std::vector<float>& bottoms)
        {
            tops.assign ((size_t) columns, 0.0f);
            bottoms.assign ((size_t) columns, 0.0f);

            for (int c = 0; c < columns; ++c)
            {
                const int from = start + (int) ((juce::int64) c * drawCount / columns);
                int to = start + (int) ((juce::int64) (c + 1) * drawCount / columns);

                if (to <= from)
                    to = from + 1;

                float lo = a[(size_t) from];
                float hi = lo;

                for (int i = from + 1; i < to && i < start + drawCount; ++i)
                {
                    lo = juce::jmin (lo, a[(size_t) i], b[(size_t) i]);
                    hi = juce::jmax (hi, a[(size_t) i], b[(size_t) i]);
                }

                tops[(size_t) c] = hi;
                bottoms[(size_t) c] = lo;
            }

            // Average across a few columns so the outline reads as a shape
            // instead of a comb. The radius follows the packing: when a column
            // holds many samples (zoomed out) a wide window is what smooths the
            // cycles, when it holds one or two (zoomed in) it would blur the
            // waveform itself.
            const int radius = drawCount / juce::jmax (1, columns) >= 2 ? 8 : 2;
            const auto smoothed = [&] (const std::vector<float>& in)
            {
                std::vector<float> out (in.size(), 0.0f);

                for (size_t c = 0; c < in.size(); ++c)
                {
                    const size_t from = c < (size_t) radius ? 0 : c - (size_t) radius;
                    const size_t to = juce::jmin (in.size() - 1, c + (size_t) radius);
                    float sum = 0.0f;

                    for (size_t i = from; i <= to; ++i)
                        sum += in[i];

                    out[c] = sum / (float) (to - from + 1);
                }

                return out;
            };

            tops = smoothed (tops);
            bottoms = smoothed (bottoms);
        };

        std::vector<float> tops, bottoms;
        buildEnvelope (left, right, tops, bottoms);

        juce::Path envelope;
        envelope.startNewSubPath (xAt (0), yFor (tops[0]));

        for (int c = 1; c < columns; ++c)
            envelope.lineTo (xAt (c), yFor (tops[(size_t) c]));

        for (int c = columns - 1; c >= 0; --c)
            envelope.lineTo (xAt (c), yFor (bottoms[(size_t) c]));

        envelope.closeSubPath();

        g.setGradientFill (juce::ColourGradient::vertical (theme::accent.withAlpha (0.55f), plot.getY(),
                                                           theme::accent.withAlpha (0.12f), plot.getBottom()));
        g.fillPath (envelope);
        g.setColour (theme::accent.withAlpha (0.95f));
        g.strokePath (envelope, juce::PathStrokeType (1.2f));

        // Drawn last, on top of the waveform: a bare "3.20 s" in the corner read
        // as an artefact and did not say what it was. The window length only
        // matters while you are changing it, so it is a labelled badge, and only
        // while the pointer is over the scope.
        if (isMouseOver())
        {
            const juce::String badge ("WINDOW  " + windowText);
            const float badgeWidth = (float) badge.length() * 4.9f * us + 10.0f * us;
            const juce::Rectangle<float> chip (plot.getRight() - badgeWidth - 2.0f * us,
                                               plot.getY() + 2.0f * us,
                                               badgeWidth, 11.0f * us);

            g.setColour (theme::bg.withAlpha (0.85f));
            g.fillRoundedRectangle (chip, 3.0f * us);
            g.setColour (theme::text.withAlpha (0.92f));
            g.setFont (theme::detailMonoFont (8.0f, uiScale));
            g.drawText (badge, chip.reduced (3.0f * us, 0.0f),
                        juce::Justification::centredRight);
        }

    }

private:
    std::vector<float> left, right;
    bool isFrozen = false;
    int windowSamples = 0;
    float verticalGain = 2.0f;
    double sampleRate = 48000.0;

    float uiScale = 1.0f;
    float momentaryLufs = -100.0f;
    bool gainStaging = false;
    float vuZeroDbfs = -18.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OscilloscopeView)
};
