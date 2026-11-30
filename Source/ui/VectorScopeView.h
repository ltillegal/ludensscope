#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "Theme.h"

class VectorScopeView : public juce::Component
{
public:
    VectorScopeView()
    {
        // Not opaque: the panel only paints a rounded rectangle, so the
        // pixels outside the corner radius must come from the parent. With
        // setOpaque(true) JUCE skips that and the corners show whatever was
        // in the buffer, which is what made them look chipped.
    }

public:
    void setData (const float* leftSamples, const float* rightSamples, int numSamples)
    {
        left.assign (leftSamples, leftSamples + numSamples);
        right.assign (rightSamples, rightSamples + numSamples);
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

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        theme::drawPanel (g, bounds);

        auto area = bounds.reduced (12.0f * uiScale);

        g.setFont (theme::detailFont (10.5f, uiScale));
        g.setColour (theme::textDim);
        g.drawFittedText ("STEREO IMAGE", area.removeFromTop (14.0f * uiScale).toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);

        const float side = juce::jmin (area.getWidth(), area.getHeight());
        const auto square = area.withSizeKeepingCentre (side, side);

        const float radius = side * 0.5f - 2.0f;
        const auto centre = square.getCentre();

        g.setGradientFill (juce::ColourGradient (theme::accent.withAlpha (0.05f),
                                                 centre.x, centre.y,
                                                 juce::Colours::transparentBlack,
                                                 centre.x + radius, centre.y, true));
        g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

        g.setColour (theme::grid);
        g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 1.0f);

        g.setColour (theme::gridStrong);
        g.drawVerticalLine ((int) centre.x, centre.y - radius, centre.y + radius);
        g.drawHorizontalLine ((int) centre.y, centre.x - radius, centre.x + radius);

        const float diagonal = radius * 0.7071f;
        g.setColour (theme::grid);
        g.drawLine (centre.x - diagonal, centre.y - diagonal,
                    centre.x + diagonal, centre.y + diagonal, 1.0f);
        g.drawLine (centre.x - diagonal, centre.y + diagonal,
                    centre.x + diagonal, centre.y - diagonal, 1.0f);

        const int count = (int) juce::jmin (left.size(), right.size());
        const int step = juce::jmax (1, count / 2000);

        const int imageWidth = juce::jmax (1, (int) std::ceil (square.getWidth()));
        const int imageHeight = juce::jmax (1, (int) std::ceil (square.getHeight()));

        if (trail.getWidth() != imageWidth || trail.getHeight() != imageHeight)
        {
            trail = juce::Image (juce::Image::ARGB, imageWidth, imageHeight, true);
        }
        else
        {
            // Phosphor-style decay: older points fade out instead of vanishing.
            trail.multiplyAllAlphas (0.90f);
        }

        {
            juce::Graphics trailGraphics (trail);

            for (int i = 0; i < count; i += step)
            {
                const float sideValue = (left[(size_t) i] - right[(size_t) i]) * 0.7071f;
                const float midValue  = (left[(size_t) i] + right[(size_t) i]) * 0.7071f;

                const float x = centre.x + juce::jlimit (-1.0f, 1.0f, sideValue) * radius
                                - square.getX();
                const float y = centre.y - juce::jlimit (-1.0f, 1.0f, midValue) * radius
                                - square.getY();

                trailGraphics.setColour (theme::accent.withAlpha (0.10f));
                trailGraphics.fillRect (x - 0.75f, y - 0.75f, 1.5f, 1.5f);
            }
        }

        g.drawImageAt (trail, (int) square.getX(), (int) square.getY());

        // Current points stay bright on top of the decay trail.
        g.setColour (theme::accent.withAlpha (0.55f));

        for (int i = 0; i < count; i += step)
        {
            const float sideValue = (left[(size_t) i] - right[(size_t) i]) * 0.7071f;
            const float midValue  = (left[(size_t) i] + right[(size_t) i]) * 0.7071f;

            const float x = centre.x + juce::jlimit (-1.0f, 1.0f, sideValue) * radius;
            const float y = centre.y - juce::jlimit (-1.0f, 1.0f, midValue) * radius;

            g.fillRect (x - 0.75f, y - 0.75f, 1.5f, 1.5f);
        }

        g.setFont (theme::detailFont (9.0f, uiScale));
        g.setColour (theme::textDim);
        g.drawText ("L", juce::Rectangle<float> (centre.x - radius - 12.0f, centre.y - 6.0f, 9.0f, 12.0f),
                    juce::Justification::centredRight);
        g.drawText ("R", juce::Rectangle<float> (centre.x + radius + 3.0f, centre.y - 6.0f, 9.0f, 12.0f),
                    juce::Justification::centredLeft);
    }

private:
    std::vector<float> left, right;
    juce::Image trail;
    float uiScale = 1.0f;
};
