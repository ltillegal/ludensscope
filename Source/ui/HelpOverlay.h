#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <BinaryData.h>

#include "Theme.h"

// The help page behind OPTIONS -> About. It is a full-window child component
// rather than a dialog so it stays inside the plug-in window, follows the
// theme and shows up in the UI snapshot.
//
// The text itself lives in Source/assets/help-en.txt and help-ru.txt and is
// compiled into BinaryData: that keeps the wording editable as plain text and
// avoids putting Cyrillic in C++ string literals, which MSVC would read as the
// local code page.
class HelpOverlay : public juce::Component
{
public:
    HelpOverlay (juce::String versionTextIn, float scaleIn)
        : versionText (std::move (versionTextIn)),
          uiScale (juce::jlimit (0.75f, 1.5f, scaleIn))
    {
        setOpaque (false);
        setWantsKeyboardFocus (true);
    }

    std::function<void()> onClose;
    std::function<void()> onLanguageChanged;

    static constexpr int english = 0;
    static constexpr int russian = 1;

    void setLanguage (int language)
    {
        const int next = language == russian ? russian : english;

        if (next == languageIndex)
            return;

        languageIndex = next;
        layoutDirty = true;
        scroll = 0.0f;
        repaint();
    }

    int getLanguage() const noexcept { return languageIndex; }

    void resized() override
    {
        layoutDirty = true;
    }

    void paint (juce::Graphics& g) override
    {
        ensureLayout();

        const auto area = getLocalBounds().toFloat();

        // Dim the editor behind the page: it is a layer, not a popup.
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRect (area);

        const auto panel = panelBounds();

        for (int i = 8; i >= 1; --i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.05f));
            g.fillRoundedRectangle (panel.expanded ((float) i * uiScale * 0.8f)
                                            .translated (0.0f, 2.0f * uiScale), 12.0f * uiScale);
        }

        g.setColour (theme::panel);
        g.fillRoundedRectangle (panel, 12.0f * uiScale);
        g.setColour (theme::accent2.withAlpha (0.35f));
        g.drawRoundedRectangle (panel.reduced (0.5f), 12.0f * uiScale, 1.0f);

        const auto header = headerBounds();

        g.setFont (theme::labelFont (12.0f * uiScale));
        g.setColour (theme::text);
        g.drawText ("HELP", header, juce::Justification::centredLeft);

        g.setFont (theme::detailFont (8.0f, uiScale));
        g.setColour (theme::textDim);
        g.drawText (versionText, header, juce::Justification::centred);

        drawChip (g, englishBounds(), "EN", languageIndex == english);
        drawChip (g, russianBounds(), "RU", languageIndex == russian);

        const auto close = closeBounds();

        g.setColour (theme::textDim);
        g.drawLine (close.getX(), close.getY(), close.getRight(), close.getBottom(), 1.4f * uiScale);
        g.drawLine (close.getX(), close.getBottom(), close.getRight(), close.getY(), 1.4f * uiScale);

        g.setColour (theme::accent2.withAlpha (0.30f));
        g.drawHorizontalLine (juce::roundToInt (header.getBottom() + 6.0f * uiScale),
                              panel.getX() + 14.0f * uiScale, panel.getRight() - 14.0f * uiScale);

        // Body, clipped to the page.
        const auto body = bodyBounds();
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (body.toNearestInt());

        if (bodyLayout.getHeight() > 0.0f)
            bodyLayout.draw (g, juce::Rectangle<float> (body.getCentreX() - layoutWidth * 0.5f,
                                                        body.getY() - scroll,
                                                        layoutWidth,
                                                        bodyLayout.getHeight()));

        drawScrollBar (g, body);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        const auto pos = event.position;

        if (closeBounds().contains (pos))
        {
            if (onClose)
                onClose();

            return;
        }

        if (englishBounds().contains (pos))
        {
            setLanguage (english);

            if (onLanguageChanged)
                onLanguageChanged();

            return;
        }

        if (russianBounds().contains (pos))
        {
            setLanguage (russian);

            if (onLanguageChanged)
                onLanguageChanged();

            return;
        }

        if (! panelBounds().contains (pos) && onClose)
        {
            onClose();
            return;
        }

        dragStartY = event.getPosition().y;
        dragStartScroll = scroll;
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        const auto body = bodyBounds();
        const float maxScroll = maxScrollAmount();

        if (maxScroll <= 0.0f)
            return;

        scroll = juce::jlimit (0.0f, maxScroll,
                               dragStartScroll - (float) (event.getPosition().y - dragStartY));
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        const float maxScroll = maxScrollAmount();

        if (maxScroll <= 0.0f)
            return;

        scroll = juce::jlimit (0.0f, maxScroll, scroll - wheel.deltaY * bodyBounds().getHeight() * 0.8f);
        repaint();
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey && onClose)
        {
            onClose();
            return true;
        }

        const auto body = bodyBounds();
        const float step = body.getHeight() * 0.25f;

        if (key.getKeyCode() == juce::KeyPress::upKey)   { scroll = juce::jmax (0.0f, scroll - step); repaint(); return true; }
        if (key.getKeyCode() == juce::KeyPress::downKey)  { scroll = juce::jmin (maxScrollAmount(), scroll + step); repaint(); return true; }

        return false;
    }

private:
    void drawChip (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text, bool on) const
    {
        g.setColour (on ? theme::accent : theme::bg.withAlpha (0.55f));
        g.fillRoundedRectangle (area, 5.0f * uiScale);

        if (! on)
        {
            g.setColour (theme::accent2.withAlpha (0.35f));
            g.drawRoundedRectangle (area.reduced (0.5f), 5.0f * uiScale, 1.0f);
        }

        g.setFont (theme::detailFont (7.6f, uiScale));
        g.setColour (on ? theme::bg : theme::textDim);
        g.drawText (text, area, juce::Justification::centred);
    }

    void drawScrollBar (juce::Graphics& g, juce::Rectangle<float> body) const
    {
        const float maxScroll = maxScrollAmount();

        if (maxScroll <= 0.0f)
            return;

        const float visibleFraction = body.getHeight() / bodyLayout.getHeight();
        const float thumbHeight = juce::jmax (18.0f * uiScale, body.getHeight() * visibleFraction);
        const float trackHeight = body.getHeight() - thumbHeight;
        const float y = body.getY() + trackHeight * (maxScroll > 0.0f ? scroll / maxScroll : 0.0f);
        const float x = body.getRight() + 4.0f * uiScale;

        g.setColour (theme::textDim.withAlpha (0.22f));
        g.fillRoundedRectangle (x, y, 2.4f * uiScale, thumbHeight, 1.2f * uiScale);
    }

    juce::Rectangle<float> panelBounds() const
    {
        const auto area = getLocalBounds().toFloat();
        const float marginX = juce::jmin (area.getWidth() * 0.10f, 120.0f * uiScale);
        const float marginY = juce::jmin (area.getHeight() * 0.07f, 64.0f * uiScale);

        return area.reduced (marginX, marginY);
    }

    juce::Rectangle<float> headerBounds() const
    {
        const auto panel = panelBounds();
        return panel.withHeight (34.0f * uiScale).reduced (14.0f * uiScale, 6.0f * uiScale);
    }

    juce::Rectangle<float> englishBounds() const
    {
        const auto header = headerBounds();
        return { header.getRight() - 116.0f * uiScale, header.getCentreY() - 9.0f * uiScale,
                 26.0f * uiScale, 18.0f * uiScale };
    }

    juce::Rectangle<float> russianBounds() const
    {
        const auto header = headerBounds();
        return { header.getRight() - 86.0f * uiScale, header.getCentreY() - 9.0f * uiScale,
                 26.0f * uiScale, 18.0f * uiScale };
    }

    juce::Rectangle<float> closeBounds() const
    {
        const auto header = headerBounds();
        return { header.getRight() - 44.0f * uiScale, header.getCentreY() - 7.0f * uiScale,
                 14.0f * uiScale, 14.0f * uiScale };
    }

    juce::Rectangle<float> bodyBounds() const
    {
        const auto panel = panelBounds();
        return { panel.getX() + 16.0f * uiScale,
                 panel.getY() + 48.0f * uiScale,
                 panel.getWidth() - 32.0f * uiScale,
                 panel.getHeight() - 62.0f * uiScale };
    }

    float maxScrollAmount() const
    {
        return juce::jmax (0.0f, bodyLayout.getHeight() - bodyBounds().getHeight());
    }

    void ensureLayout()
    {
        const auto body = bodyBounds();
        const float columnWidth = juce::jmin (body.getWidth(), 760.0f * uiScale);

        if (! layoutDirty && std::abs (columnWidth - layoutWidth) < 0.5f)
            return;

        layoutWidth = columnWidth;
        layoutDirty = false;
        scroll = 0.0f;

        const auto& data = languageIndex == russian
                               ? BinaryData::helpru_txt
                               : BinaryData::helpen_txt;
        const auto size = languageIndex == russian
                              ? BinaryData::helpru_txtSize
                              : BinaryData::helpen_txtSize;

        const auto text = juce::String::fromUTF8 (data, (int) size);

        juce::AttributedString attributed;
        attributed.setJustification (juce::Justification::topLeft);

        juce::StringArray lines;
        lines.addLines (text);

        const auto headingFont = theme::labelFont (11.5f * uiScale);
        const auto bulletFont = theme::detailFont (9.8f, uiScale);
        const auto bodyFont = theme::detailFont (9.8f, uiScale);
        const auto gapFont = theme::detailFont (4.6f, uiScale);

        for (auto line : lines)
        {
            line = line.trim();

            if (line.isEmpty())
            {
                const int start = (int) attributed.getText().length();
                attributed.append ("\n");
                attributed.setFont ({ start, start + 1 }, gapFont);
                continue;
            }

            const bool isHeading = line.startsWith ("## ");
            const bool isBullet = line.startsWith ("- ");

            if (isHeading)
                line = line.substring (3).trim();
            else if (isBullet)
                line = juce::String::fromUTF8 ("\u2022 ") + line.substring (2).trim();

            if (isHeading)
            {
                const int gap = (int) attributed.getText().length();
                attributed.append ("\n");
                attributed.setFont ({ gap, gap + 1 }, gapFont);
            }

            const int start = (int) attributed.getText().length();
            attributed.append (line + "\n");
            attributed.setFont ({ start, start + line.length() },
                                isHeading ? headingFont : (isBullet ? bulletFont : bodyFont));
            attributed.setColour ({ start, start + line.length() },
                                  isHeading ? theme::accent : (isBullet ? theme::text : theme::text.withAlpha (0.86f)));
        }

        bodyLayout.createLayout (attributed, juce::jmax (80.0f, layoutWidth));
    }

    juce::String versionText;
    float uiScale = 1.0f;
    int languageIndex = english;
    bool layoutDirty = true;
    float layoutWidth = 0.0f;
    float scroll = 0.0f;
    int dragStartY = 0;
    float dragStartScroll = 0.0f;
    juce::TextLayout bodyLayout;
};
