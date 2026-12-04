#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Theme.h"
#include "UpdateChecker.h"

// A small startup banner: title, up to four "what's new" lines and a direct
// installer link for the current OS. It is an overlay, not a modal dialog, so
// the plugin stays usable while it is open.
class UpdateBanner : public juce::Component
{
public:
    UpdateBanner()
    {
        setOpaque (false);

        styleButton (downloadButton, true);
        styleButton (notesButton, false);
        styleButton (laterButton, false);

        downloadButton.onClick = [this] { if (onDownload) onDownload(); };
        notesButton.onClick = [this] { if (onNotes) onNotes(); };
        laterButton.onClick = [this] { if (onClose) onClose(); };

        addAndMakeVisible (downloadButton);
        addAndMakeVisible (notesButton);
        addAndMakeVisible (laterButton);
    }

    void setInfo (const UpdateInfo& newInfo, float scale)
    {
        info = newInfo;
        uiScale = juce::jlimit (0.75f, 2.0f, scale);

        downloadButton.setButtonText (downloadLabel());
        downloadButton.setEnabled (info.downloadUrl.isNotEmpty());
        notesButton.setEnabled (info.releasePage.isNotEmpty());

        resized();
        repaint();
    }

    const UpdateInfo& getInfo() const noexcept { return info; }

    int getPreferredHeight() const noexcept
    {
        const int lines = juce::jlimit (1, 4, info.highlights.size());
        return juce::roundToInt ((12.0f + 18.0f + 9.0f + 8.0f
                                  + (float) lines * 14.0f + 10.0f
                                  + 26.0f + 10.0f) * uiScale);
    }

    std::function<void()> onDownload, onNotes, onClose;

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float r = 8.0f * uiScale;

        g.setColour (theme::bg.withAlpha (0.97f));
        g.fillRoundedRectangle (bounds, r);
        g.setColour (theme::accent.withAlpha (0.75f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), r, 1.0f);

        auto area = getLocalBounds().toFloat().reduced (14.0f * uiScale, 10.0f * uiScale);

        g.setFont (theme::boldFont (14.0f * uiScale));
        g.setColour (theme::text);
        g.drawText ("Update available  -  LudensScope " + info.latestVersion,
                    area.removeFromTop (18.0f * uiScale).toNearestInt(),
                    juce::Justification::centredLeft);

        g.setFont (theme::detailFont (8.5f, uiScale));
        g.setColour (theme::textDim);
        g.drawText ("You have " + info.currentVersion
                        + "  -  download the installer for this OS below.",
                    area.removeFromTop (9.0f * uiScale).toNearestInt(),
                    juce::Justification::centredLeft);

        area.removeFromTop (8.0f * uiScale);

        g.setFont (theme::detailFont (8.5f, uiScale));

        for (const auto& line : info.highlights)
        {
            g.setColour (theme::text.withAlpha (0.92f));
            g.drawText ("-  " + line,
                        area.removeFromTop (14.0f * uiScale).toNearestInt(),
                        juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (juce::roundToInt (14.0f * uiScale),
                                              juce::roundToInt (10.0f * uiScale));
        const int lines = juce::jlimit (1, 4, info.highlights.size());
        area.removeFromTop (juce::roundToInt ((18.0f + 9.0f + 8.0f
                                              + (float) lines * 14.0f + 10.0f) * uiScale));

        const int buttonHeight = juce::roundToInt (26.0f * uiScale);
        auto row = area.removeFromBottom (buttonHeight);

        laterButton.setBounds (row.removeFromRight (juce::jmin (row.getWidth(),
                                                                juce::roundToInt (62.0f * uiScale))));
        row.removeFromRight (juce::roundToInt (8.0f * uiScale));
        notesButton.setBounds (row.removeFromRight (juce::jmin (row.getWidth(),
                                                                juce::roundToInt (112.0f * uiScale))));
        row.removeFromRight (juce::roundToInt (8.0f * uiScale));
        downloadButton.setBounds (row.removeFromRight (juce::jmin (row.getWidth(),
                                                                   juce::roundToInt (138.0f * uiScale))));
    }

private:
    juce::String downloadLabel() const
    {
        if (info.assetName.endsWithIgnoreCase (".pkg"))
            return "Download for macOS";

        if (info.assetName.endsWithIgnoreCase (".exe"))
            return "Download for Windows";

        if (info.assetName.endsWithIgnoreCase (".deb"))
            return "Download for Linux";

       #if JUCE_MAC
        return "Download for macOS";
       #elif JUCE_WINDOWS
        return "Download for Windows";
       #else
        return "Download for Linux";
       #endif
    }

    void styleButton (juce::TextButton& button, bool primary)
    {
        button.setColour (juce::TextButton::buttonColourId,
                          primary ? theme::accent : theme::panel);
        button.setColour (juce::TextButton::textColourOffId,
                          primary ? theme::bg : theme::text);
    }

    UpdateInfo info;
    float uiScale = 1.0f;

    juce::TextButton downloadButton { "Download" };
    juce::TextButton notesButton { "Release notes" };
    juce::TextButton laterButton { "Later" };
};
