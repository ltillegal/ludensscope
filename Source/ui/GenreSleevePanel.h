#pragma once

#include <array>

#include <juce_gui_basics/juce_gui_basics.h>

#include "GenreSleeve.h"
#include "Theme.h"

// Floating settings panel for the static genre sleeve. It is an ordinary child
// component of the editor (not a CallOutBox) so it stays inside the plugin
// window and is captured by the UI snapshot.
class GenreSleevePanel : public juce::Component
{
public:
    struct Values
    {
        bool enabled = true;
        bool corridor = true;
        bool median = true;
        int rangeIndex = genresleeve::defaultRangeIndex;
        int slopeIndex = genresleeve::defaultSlopeIndex;
        int anchorIndex = 0; // 0 = auto (REF when loaded, else MIX), 1 = REF, 2 = MIX
    };

    GenreSleevePanel()
    {
        setOpaque (false);
        setRepaintsOnMouseActivity (true);
    }

    void setValues (Values next) noexcept
    {
        values = next;
        repaint();
    }

    Values getValues() const noexcept { return values; }

    std::function<void (const Values&)> onChange;
    std::function<void()> onReset;

    static juce::Point<int> preferredSize (float scale)
    {
        const float s = juce::jlimit (0.75f, 1.5f, scale);
        return { juce::roundToInt (300.0f * s), juce::roundToInt (234.0f * s) };
    }

    void paint (juce::Graphics& g) override
    {
        const auto layout = computeLayout();
        const float s = layout.scale;

        // Soft drop shadow so the panel reads as a layer above the FFT.
        for (int i = 7; i >= 1; --i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.045f));
            g.fillRoundedRectangle (layout.panel.expanded ((float) i * s * 0.9f)
                                                   .translated (0.0f, 2.0f * s), 10.0f * s);
        }

        g.setColour (theme::bg);
        g.fillRoundedRectangle (layout.panel, 10.0f * s);
        g.setColour (theme::accent2.withAlpha (0.30f));
        g.drawRoundedRectangle (layout.panel.reduced (0.5f), 10.0f * s, 1.0f);

        g.setFont (theme::labelFont (9.0f * s));
        g.setColour (theme::text);
        g.drawText ("GENRE SLEEVE", layout.title, juce::Justification::centredLeft);

        g.setFont (theme::detailFont (7.4f, s));
        g.setColour (theme::accent2.withAlpha (0.65f));
        g.drawText ("SHAPE FIXED", layout.title, juce::Justification::centredRight);

        for (int i = 0; i < 6; ++i)
            drawRow (g, layout, (Row) i);

        g.setColour (theme::panelLine.withAlpha (0.55f));
        g.fillRect (layout.reset.getX(), layout.reset.getY() - 2.0f * s,
                    juce::jmax (0.0f, layout.panel.getRight() - 14.0f * s
                                          - layout.reset.getX()),
                    1.0f);

        g.setFont (theme::labelFont (7.8f * s));
        g.setColour (hoverReset ? theme::accent : theme::textDim.withAlpha (0.9f));
        g.drawText ("RESET DEFAULTS", layout.reset, juce::Justification::centredLeft);

        g.setFont (theme::detailFont (7.2f, s));
        g.setColour (theme::textDim.withAlpha (0.70f));
        g.drawText ("CLICK OUTSIDE TO CLOSE",
                    layout.hint, juce::Justification::centredRight);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto layout = computeLayout();

        if (layout.reset.contains (e.position))
        {
            if (onReset)
                onReset();

            return;
        }

        for (int i = 0; i < 6; ++i)
        {
            if (! layout.rows[(size_t) i].contains (e.position))
                continue;

            const auto control = controlFor (layout.rows[(size_t) i]);
            const int count = optionCount ((Row) i);

            if (! control.contains (e.position) || count <= 0)
                return;

            const int index = juce::jlimit (0, count - 1,
                                            (int) ((e.position.x - control.getX())
                                                   / juce::jmax (1.0f, control.getWidth())
                                                   * (float) count));

            applyOption ((Row) i, index);
            return;
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto layout = computeLayout();
        int row = -1;
        int option = -1;

        for (int i = 0; i < 6; ++i)
        {
            if (! layout.rows[(size_t) i].contains (e.position))
                continue;

            row = i;
            const auto control = controlFor (layout.rows[(size_t) i]);
            const int count = optionCount ((Row) i);

            if (control.contains (e.position) && count > 0)
                option = juce::jlimit (0, count - 1,
                                       (int) ((e.position.x - control.getX())
                                              / juce::jmax (1.0f, control.getWidth())
                                              * (float) count));
        }

        const bool reset = layout.reset.contains (e.position);
        setMouseCursor (row >= 0 || reset ? juce::MouseCursor::PointingHandCursor
                                          : juce::MouseCursor::NormalCursor);

        if (row != hoverRow || option != hoverOption || reset != hoverReset)
        {
            hoverRow = row;
            hoverOption = option;
            hoverReset = reset;
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (hoverRow != -1 || hoverReset)
        {
            hoverRow = -1;
            hoverOption = -1;
            hoverReset = false;
            repaint();
        }
    }

private:
    enum class Row { sleeve = 0, corridor, median, anchor, range, slope };

    struct Layout
    {
        float scale = 1.0f;
        juce::Rectangle<float> panel;
        juce::Rectangle<float> title;
        std::array<juce::Rectangle<float>, 6> rows {};
        juce::Rectangle<float> reset;
        juce::Rectangle<float> hint;
        float labelWidth = 0.0f;
    };

    Layout computeLayout() const
    {
        Layout layout;
        layout.scale = juce::jlimit (0.75f, 1.5f, (float) getWidth() / 300.0f);

        const float s = layout.scale;
        layout.panel = getLocalBounds().toFloat().reduced (4.0f * s);

        auto content = layout.panel.reduced (14.0f * s);
        layout.title = content.removeFromTop (22.0f * s);
        content.removeFromTop (2.0f * s);

        auto footer = content.removeFromBottom (22.0f * s);
        layout.reset = footer.withWidth (92.0f * s);
        layout.hint = footer.withTrimmedLeft (92.0f * s);

        layout.labelWidth = 88.0f * s;

        const float rowHeight = content.getHeight() / 6.0f;

        for (auto& row : layout.rows)
            row = content.removeFromTop (rowHeight);

        return layout;
    }

    juce::Rectangle<float> controlFor (juce::Rectangle<float> row) const
    {
        const float s = juce::jlimit (0.75f, 1.5f, (float) getWidth() / 300.0f);
        auto control = row.withTrimmedLeft (88.0f * s).reduced (0.0f, (row.getHeight() - 19.0f * s) * 0.5f);
        control.setHeight (19.0f * s);
        return control;
    }

    static int optionCount (Row row) noexcept
    {
        if (row == Row::range || row == Row::slope)
            return 5;

        return row == Row::anchor ? 3 : 2;
    }

    static juce::StringArray optionLabels (Row row)
    {
        switch (row)
        {
            case Row::range:
                return { "-12", "-6", "0", "+6", "+12" };
            case Row::slope:
                return { "0", "1.5", "3", "4.5", "6" };
            case Row::anchor:
                return { "Auto", "REF", "MIX" };
            default:
                return { "Off", "On" };
        }
    }

    static juce::String rowLabel (Row row)
    {
        switch (row)
        {
            case Row::sleeve:   return "SLEEVE";
            case Row::corridor: return "CORRIDOR";
            case Row::median:   return "MEDIAN";
            case Row::anchor:   return "ANCHOR";
            case Row::range:    return "RANGE dB";
            case Row::slope:    return "SLOPE dB/oct";
        }

        return {};
    }

    static int selectedOption (const Values& v, Row row) noexcept
    {
        switch (row)
        {
            case Row::sleeve:   return v.enabled ? 1 : 0;
            case Row::corridor: return v.corridor ? 1 : 0;
            case Row::median:   return v.median ? 1 : 0;
            case Row::range:    return genresleeve::clampRange (v.rangeIndex);
            case Row::slope:    return genresleeve::clampSlope (v.slopeIndex);
            case Row::anchor:   return juce::jlimit (0, 2, v.anchorIndex);
        }

        return 0;
    }

    void drawRow (juce::Graphics& g, const Layout& layout, Row row)
    {
        const float s = layout.scale;
        const int index = (int) row;
        const auto bounds = layout.rows[(size_t) index];

        g.setFont (theme::labelFont (8.2f * s));
        g.setColour (theme::textDim);
        g.drawText (rowLabel (row), bounds.withWidth (layout.labelWidth),
                    juce::Justification::centredLeft);

        const auto control = controlFor (bounds);
        const auto labels = optionLabels (row);
        const int selected = selectedOption (values, row);
        const int count = labels.size();

        if (count <= 0 || control.getWidth() <= 0.0f)
            return;

        g.setColour (theme::bg.withAlpha (0.35f));
        g.fillRoundedRectangle (control, control.getHeight() * 0.5f);
        g.setColour (theme::panelLine.withAlpha (0.55f));
        g.drawRoundedRectangle (control.reduced (0.5f), control.getHeight() * 0.5f, 1.0f);

        const float cellWidth = control.getWidth() / (float) count;

        for (int i = 0; i < count; ++i)
        {
            auto cell = juce::Rectangle<float> (control.getX() + cellWidth * (float) i,
                                                control.getY(), cellWidth,
                                                control.getHeight())
                            .reduced (1.5f * s, 1.5f * s);

            if (i == selected)
            {
                g.setColour (theme::accent2.withAlpha (0.92f));
                g.fillRoundedRectangle (cell, cell.getHeight() * 0.5f);
            }
            else if (hoverRow == index && hoverOption == i)
            {
                g.setColour (theme::panelLine.withAlpha (0.45f));
                g.fillRoundedRectangle (cell, cell.getHeight() * 0.5f);
            }

            g.setFont (theme::labelFont (7.8f * s));
            g.setColour (i == selected ? theme::bg
                                       : theme::textDim.withAlpha (0.92f));
            g.drawText (labels[i], cell, juce::Justification::centred);
        }
    }

    void applyOption (Row row, int index)
    {
        Values next = values;

        switch (row)
        {
            case Row::sleeve:   next.enabled = index != 0; break;
            case Row::corridor: next.corridor = index != 0; break;
            case Row::median:   next.median = index != 0; break;
            case Row::range:    next.rangeIndex = index; break;
            case Row::slope:    next.slopeIndex = index; break;
            case Row::anchor:   next.anchorIndex = index; break;
        }

        values = next;

        if (onChange)
            onChange (values);

        repaint();
    }

    Values values;
    int hoverRow = -1;
    int hoverOption = -1;
    bool hoverReset = false;
};

// Full-editor transparent layer behind the panel: any click outside the panel
// closes it.
class GenreSleeveDismissLayer : public juce::Component
{
public:
    std::function<void()> onDismiss;

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.28f));
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        if (onDismiss)
            onDismiss();
    }
};
