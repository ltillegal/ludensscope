#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>

#include "Theme.h"

// Full-width reference strip: waveform, loop, transport and A-D slots.
class ReferenceStrip : public juce::Component,
                       public juce::SettableTooltipClient
{
public:
    struct State
    {
        std::vector<float> waveform; // min/max pairs
        double duration = 0.0, position = 0.0, loopStart = 0.0, loopEnd = 0.0;
        bool playing = false, looping = false;
        bool match = false, mirror = false, referenceSource = false;
        int activeSlot = 0;
        std::array<bool, 4> filled { false, false, false, false };
        juce::String name;
        float lufs = -100.0f;
    };

    ReferenceStrip()
    {
        setOpaque (true);
    }

    // Returns true only when the strip actually changed, so the timer can
    // leave a static reference panel alone instead of repainting it forever.
    bool setState (State s)
    {
        if (sameState (state, s))
            return false;

        state = std::move (s);
        repaint();
        return true;
    }

    void setLocked (bool shouldBeLocked)
    {
        if (locked == shouldBeLocked)
            return;

        locked = shouldBeLocked;
        setTooltip (locked
            ? "Reference analysis, transport and A-D slots are a PRO feature - press UNLOCK"
            : juce::String());
        repaint();
    }

    void setUiScale (float scale) noexcept
    {
        const float next = juce::jlimit (0.75f, 1.5f, scale);

        if (std::abs (next - uiScale) < 0.001f)
            return;

        uiScale = next;
        repaint();
    }

    float getUiScale() const noexcept { return uiScale; }

    std::function<void()> onPlay, onLoop, onStop, onMatch, onMirror, onRefFile;
    std::function<void (double)> onSeek;
    std::function<void (double, double)> onLoopRange;

    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    static bool sameState (const State& a, const State& b) noexcept
    {
        return a.waveform.size() == b.waveform.size()
            && std::equal (a.waveform.begin(), a.waveform.end(), b.waveform.begin())
            && a.duration == b.duration
            && a.position == b.position
            && a.loopStart == b.loopStart
            && a.loopEnd == b.loopEnd
            && a.playing == b.playing
            && a.looping == b.looping
            && a.match == b.match
            && a.mirror == b.mirror
            && a.referenceSource == b.referenceSource
            && a.activeSlot == b.activeSlot
            && a.filled == b.filled
            && a.name == b.name
            && a.lufs == b.lufs;
    }

    static juce::String formatTime (double seconds)
    {
        const int total = juce::jmax (0, (int) std::floor (seconds));
        return juce::String (total / 60) + ":" + juce::String (total % 60).paddedLeft ('0', 2);
    }

    float xAtTime (double seconds) const
    {
        if (state.duration <= 0.0)
            return waveArea.getX();

        return waveArea.getX() + (float) juce::jlimit (0.0, 1.0, seconds / state.duration)
                                    * waveArea.getWidth();
    }

    double timeAtX (float x) const
    {
        if (waveArea.getWidth() <= 0.0f || state.duration <= 0.0)
            return 0.0;

        return juce::jlimit (0.0, 1.0, (double) (x - waveArea.getX()) / waveArea.getWidth())
                   * state.duration;
    }

    State state;
    bool locked = false;
    float uiScale = 1.0f;
    juce::Rectangle<float> waveArea, playArea, loopArea, stopArea, matchArea, mirrorArea;
    juce::Rectangle<float> refFileArea, nameArea;

    bool draggingLoop = false, draggingStart = false, draggingEnd = false;
    double dragAnchor = 0.0;
};

inline void ReferenceStrip::resized()
{
    const float s = juce::jlimit (0.8f, 1.5f, (float) getHeight() / 100.0f);
    // Same slim inset as the waterfall block: equal margins on every side, no
    // reserved time row under the wave (the times live in the right column).
    auto b = getLocalBounds().toFloat().reduced (8.0f * s);
    auto right = b.removeFromRight (230.0f * s);
    b.removeFromRight (8.0f * s);

    waveArea = b;

    auto row = right.removeFromTop (30.0f * s);
    const float btnW = 42.0f * s;
    const float gap = 4.0f * s;

    playArea = row.removeFromLeft (btnW);
    row.removeFromLeft (gap);
    stopArea = row.removeFromLeft (btnW);
    row.removeFromLeft (gap);
    loopArea = row.removeFromLeft (btnW);
    row.removeFromLeft (gap);
    matchArea = row.removeFromLeft (btnW);
    row.removeFromLeft (gap);
    mirrorArea = row.removeFromLeft (btnW);

    right.removeFromTop (12.0f * s); // time
    right.removeFromTop (12.0f * s); // name
    refFileArea = right.removeFromTop (14.0f * s);
}

inline void ReferenceStrip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    theme::drawPanel (g, b, theme::panelRadius, theme::backgroundAt (*this));

    const float s = juce::jlimit (0.8f, 1.5f, (float) getHeight() / 100.0f);
    // Same insets as resized(): the time, name and LUFS lines must line up with
    // the REF FILE field that resized() placed.
    auto area = b.reduced (8.0f * s);
    auto right = area.removeFromRight (230.0f * s);

    // Waveform.
    g.setColour (theme::bg.withAlpha (0.55f));
    g.fillRoundedRectangle (waveArea, 6.0f * s);
    g.setColour (theme::panelLine);
    g.drawRoundedRectangle (waveArea.reduced (0.5f), 6.0f * s, 1.0f);

    if (state.duration > 0.0 && ! state.waveform.empty())
    {
        const int columns = (int) state.waveform.size() / 2;
        const float midY = waveArea.getCentreY();
        // Scale the envelope to its own peak and use the whole block: a quiet
        // reference used to draw as a thin line in the middle of a tall frame.
        float peak = 0.0f;

        for (const float value : state.waveform)
            peak = juce::jmax (peak, std::abs (value));

        const float norm = peak > 1.0e-4f ? 1.0f / peak : 0.0f;
        const float amp = waveArea.getHeight() * 0.5f;

        g.setColour (theme::textDim.withAlpha (0.2f));
        g.drawHorizontalLine ((int) midY, waveArea.getX(), waveArea.getRight());

        // Min/max envelope with a filled body and a stroke, the same way the
        // oscilloscope draws its trace - the per-column vertical lines read as a
        // barcode rather than a waveform.
        const int width = juce::jmax (2, (int) waveArea.getWidth());
        std::vector<float> topY ((size_t) width), bottomY ((size_t) width);

        for (int x = 0; x < width; ++x)
        {
            const int c = juce::jlimit (0, columns - 1,
                                        x * columns / juce::jmax (1, width));
            const float high = juce::jmax (0.0f, state.waveform[(size_t) (c * 2 + 1)]);
            const float low = juce::jmin (0.0f, state.waveform[(size_t) (c * 2)]);

            topY[(size_t) x] = midY - high * norm * amp;
            bottomY[(size_t) x] = midY - low * norm * amp;
        }

        // One column per pixel leaves the peak jumping between neighbouring
        // columns on a multi-tone file, which reads as a comb. Widening the
        // envelope by a couple of columns on each side smooths the outline the
        // way a waveform overview in a DAW does.
        {
            const std::vector<float> rawTop = topY;
            const std::vector<float> rawBottom = bottomY;
            constexpr int window = 2;

            for (int x = 0; x < width; ++x)
            {
                float top = rawTop[(size_t) x];
                float bottom = rawBottom[(size_t) x];

                for (int d = -window; d <= window; ++d)
                {
                    const int i = juce::jlimit (0, width - 1, x + d);
                    top = juce::jmin (top, rawTop[(size_t) i]);
                    bottom = juce::jmax (bottom, rawBottom[(size_t) i]);
                }

                topY[(size_t) x] = top;
                bottomY[(size_t) x] = bottom;
            }
        }

        juce::Path envelope;
        envelope.startNewSubPath (waveArea.getX(), topY[0]);

        for (int x = 1; x < width; ++x)
            envelope.lineTo (waveArea.getX() + (float) x, topY[(size_t) x]);

        for (int x = width - 1; x >= 0; --x)
            envelope.lineTo (waveArea.getX() + (float) x, bottomY[(size_t) x]);

        envelope.closeSubPath();

        // Flat fill: a vertical gradient faded the lower half of the envelope to
        // nothing, so the wave read as two thin outlines instead of one shape.
        g.setColour (theme::cold.withAlpha (0.20f));
        g.fillPath (envelope);

        g.setColour (theme::cold.withAlpha (0.9f));
        g.strokePath (envelope, juce::PathStrokeType (1.0f));

        const float loopX = xAtTime (state.loopStart);
        const float loopRight = xAtTime (state.loopEnd);

        if (state.looping && loopRight > loopX + 1.0f)
        {
            g.setColour (theme::accent.withAlpha (0.10f));
            g.fillRect (juce::Rectangle<float> (loopX, waveArea.getY(),
                                                loopRight - loopX, waveArea.getHeight()));
            g.setColour (theme::accent.withAlpha (0.7f));
            g.drawVerticalLine ((int) loopX, waveArea.getY(), waveArea.getBottom());
            g.drawVerticalLine ((int) loopRight, waveArea.getY(), waveArea.getBottom());
        }

        const float playX = xAtTime (state.position);
        g.setColour (theme::accent2);
        g.drawVerticalLine ((int) playX, waveArea.getY(), waveArea.getBottom());

        // The REF source is selected, but the player is stopped: the meters are
        // still on the dry input. Say so instead of leaving a lit REF button
        // with no visible change.
        if (state.referenceSource && ! state.playing && state.duration > 0.0)
        {
            const float s = uiScale;
            const juce::String hint = state.mirror ? "MIRROR - START DAW"
                                                   : "REF READY - PRESS PLAY";
            const auto hintArea = juce::Rectangle<float> (
                waveArea.getX() + 8.0f * s, waveArea.getY() + 8.0f * s,
                165.0f * s, 18.0f * s);

            g.setColour (theme::bg.withAlpha (0.82f));
            g.fillRoundedRectangle (hintArea, 4.0f * s);
            g.setColour (theme::accent2.withAlpha (0.85f));
            g.drawRoundedRectangle (hintArea.reduced (0.5f), 4.0f * s, 1.0f);
            g.setFont (theme::labelFont (8.0f * s));
            g.setColour (theme::accent2);
            g.drawText (hint, hintArea.reduced (6.0f * s, 0.0f),
                        juce::Justification::centredLeft);
        }
    }
    else
    {
        g.setFont (theme::detailFont (8.5f, uiScale));
        g.setColour (theme::textDim);
        g.drawText ("load a reference file to see its waveform and loop",
                    waveArea, juce::Justification::centred);
    }

    // Transport: a round play button and rounded pills, evenly spaced.
    const auto playPill = [&]
    {
        const float corner = juce::jmin (playArea.getHeight() * 0.23f, 8.0f * uiScale);
        g.setColour (state.playing ? theme::accent.withAlpha (0.16f) : theme::bg.withAlpha (0.5f));
        g.fillRoundedRectangle (playArea, corner);
        g.setColour (state.playing ? theme::accent : theme::panelLine);
        g.drawRoundedRectangle (playArea.reduced (0.5f), corner, 1.0f);
    };

    playPill();
    g.setColour (state.playing ? theme::accent : theme::accent2);

    if (state.playing)
    {
        g.fillRect (playArea.getCentreX() - 3.5f, playArea.getCentreY() - 3.5f, 7.0f, 7.0f);
    }
    else
    {
        juce::Path triangle;
        triangle.addTriangle (playArea.getCentreX() - 3.0f, playArea.getCentreY() - 4.5f,
                              playArea.getCentreX() - 3.0f, playArea.getCentreY() + 4.5f,
                              playArea.getCentreX() + 5.0f, playArea.getCentreY());
        g.fillPath (triangle);
    }

    const auto pill = [&] (juce::Rectangle<float> r, bool on, const juce::String& text)
    {
        const float corner = juce::jmin (r.getHeight() * 0.23f, 8.0f * uiScale);
        g.setColour (on ? theme::accent.withAlpha (0.16f) : theme::bg.withAlpha (0.5f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (on ? theme::accent : theme::panelLine);
        g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
        g.setFont (theme::detailFont (8.5f, uiScale));
        g.setColour (on ? theme::accent : theme::textDim);
        g.drawText (text, r, juce::Justification::centred);
    };

    pill (loopArea, state.looping, "LOOP");
    pill (stopArea, false, "STOP");
    // STOP is an action, not a toggle: keep its label readable instead of
    // drawing it in the same dim colour as the unlit LOOP/MATCH/MIRROR pills.
    g.setFont (theme::detailFont (8.5f, uiScale));
    g.setColour (theme::text);
    g.drawText ("STOP", stopArea, juce::Justification::centred);
    pill (matchArea, state.match, "MATCH");
    pill (mirrorArea, state.mirror, "MIRROR");

    right.removeFromTop (30.0f * s); // transport row, drawn from the areas above
    g.setFont (theme::detailMonoFont (8.0f, uiScale));
    g.setColour (theme::textDim);
    g.drawText (state.duration > 0.0
                    ? formatTime (state.position) + " / " + formatTime (state.duration)
                    : "--:--",
                right.removeFromTop (12.0f * s), juce::Justification::centredRight);

    g.setFont (theme::detailFont (8.0f, uiScale));
    g.setColour (state.name.isNotEmpty() ? theme::text : theme::textDim);
    g.drawText (state.name.isEmpty() ? "no reference" : state.name,
                right.removeFromTop (12.0f * s), juce::Justification::centredRight, true);

    const float fileCorner = juce::jmin (refFileArea.getHeight() * 0.23f, 8.0f * uiScale);
    g.setColour (theme::bg.withAlpha (0.5f));
    g.fillRoundedRectangle (refFileArea, fileCorner);
    g.setColour (theme::panelLine);
    g.drawRoundedRectangle (refFileArea.reduced (0.5f), fileCorner, 1.0f);
    g.setFont (theme::detailFont (8.0f, uiScale));
    g.setColour (theme::textDim);
    g.drawText ("REF FILE", refFileArea, juce::Justification::centred);

    right.removeFromTop (14.0f * s);
    g.setFont (theme::detailFont (8.0f, uiScale));
    g.setColour (theme::textDim.withAlpha (0.85f));
    g.drawText (state.lufs > -99.0f
                    ? juce::String (state.lufs, 1) + " LUFS"
                    : "-inf LUFS",
                right.removeFromTop (10.0f * s), juce::Justification::centredRight);

    g.setFont (theme::detailFont (9.0f, uiScale));
    g.setColour (theme::textDim.withAlpha (0.7f));
    g.drawText ("REFERENCE", right.removeFromTop (10.0f * s), juce::Justification::centredRight);

    if (locked)
    {
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        g.fillRoundedRectangle (b, theme::panelRadius);

        const auto badge = juce::Rectangle<float> (b.getCentreX() - 34.0f * s,
                                                   b.getCentreY() - 11.0f * s,
                                                   68.0f * s, 22.0f * s);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (badge, badge.getHeight() * 0.5f);
        g.setColour (theme::accent);
        g.drawRoundedRectangle (badge, badge.getHeight() * 0.5f, 1.0f);
        g.setFont (theme::detailFont (9.0f, uiScale));
        g.drawText ("PRO", badge, juce::Justification::centred);
    }
}

inline void ReferenceStrip::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;

    if (refFileArea.contains (p)) { if (onRefFile) onRefFile(); return; }
    if (playArea.contains (p))    { if (onPlay) onPlay(); return; }
    if (loopArea.contains (p))    { if (onLoop) onLoop(); return; }
    if (stopArea.contains (p))    { if (onStop) onStop(); return; }
    if (matchArea.contains (p))   { if (onMatch) onMatch(); return; }
    if (mirrorArea.contains (p))  { if (onMirror) onMirror(); return; }

    if (waveArea.contains (p) && state.duration > 0.0)
    {
        const double t = timeAtX (p.x);

        // A loop region is only selectable while LOOP is on. With LOOP off a
        // click just seeks; the whole file keeps looping until STOP.
        if (! state.looping)
        {
            if (onSeek)
                onSeek (t);

            return;
        }

        if (std::abs (p.x - xAtTime (state.loopStart)) <= 5.0f)
        {
            draggingStart = true;
            return;
        }

        if (std::abs (p.x - xAtTime (state.loopEnd)) <= 5.0f)
        {
            draggingEnd = true;
            return;
        }

        draggingLoop = true;
        dragAnchor = t;

        if (onSeek)
            onSeek (t);
    }
}

inline void ReferenceStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingLoop && ! draggingStart && ! draggingEnd)
        return;

    const double t = timeAtX (e.position.x);

    if (draggingStart)
    {
        if (onLoopRange)
            onLoopRange (juce::jmin (t, state.loopEnd), state.loopEnd);
    }
    else if (draggingEnd)
    {
        if (onLoopRange)
            onLoopRange (state.loopStart, juce::jmax (t, state.loopStart));
    }
    else if (draggingLoop)
    {
        if (onLoopRange)
            onLoopRange (juce::jmin (dragAnchor, t), juce::jmax (dragAnchor, t));
    }
}

inline void ReferenceStrip::mouseUp (const juce::MouseEvent&)
{
    draggingLoop = draggingStart = draggingEnd = false;
}

inline void ReferenceStrip::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (state.looping && waveArea.contains (e.position)
        && state.duration > 0.0 && onLoopRange)
        onLoopRange (0.0, state.duration);
}

inline void ReferenceStrip::mouseMove (const juce::MouseEvent& e)
{
    const auto p = e.position;

    const auto setHand = [this] (const juce::String& tip)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip (tip);
    };

    if (refFileArea.contains (p))
        setHand ("Load a reference file");
    else if (playArea.contains (p))
        setHand ("Play or pause the reference; STOP keeps the position");
    else if (loopArea.contains (p))
        setHand ("Loop the reference");
    else if (stopArea.contains (p))
        setHand ("Stop the reference; PLAY resumes from the same position");
    else if (matchArea.contains (p))
        setHand ("Level-match the reference");
    else if (mirrorArea.contains (p))
        setHand ("Mirror the reference curve");
    else if (waveArea.contains (p) && state.duration > 0.0)
    {
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
        setTooltip (state.looping
                        ? "Click: seek. Drag: loop range. Double-click: full loop."
                        : "Click: seek. Turn LOOP on to select a loop range.");
    }
    else
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        setTooltip (juce::String());
    }
}

inline void ReferenceStrip::mouseExit (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
    setTooltip (juce::String());
}
