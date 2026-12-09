#pragma once

#include <juce_core/juce_core.h>

#include <functional>
#include <memory>

// Captures what the computer itself is playing: the standalone app can then
// meter Spotify, a browser or a player without a DAW in between.
//
// The callback runs on the capture thread with separate stereo float frames at
// the requested sample rate, resampled when the device runs at another rate.
//
// Platforms differ:
//  - macOS 14.2+ uses a Core Audio process tap. It needs only the "System Audio
//    Recording" permission (the audio-only list in System Settings), never the
//    screen recording one, and it does not silence the app being metered.
//  - macOS 13 falls back to ScreenCaptureKit, which needs "Screen & System
//    Audio Recording" and is the reason the old backend asked to restart.
//  - Windows (WASAPI loopback) and Linux (JACK/PipeWire already exposes the
//    system capture as a regular device) have no backend of their own yet.
class SystemAudioCapture
{
public:
    using Callback = std::function<void (const float* left, const float* right, int numFrames)>;

    SystemAudioCapture();
    ~SystemAudioCapture();

    // False when the platform has no supported capture backend at runtime.
    static bool isPlatformSupported();

    // Explains what is missing, for tooltips and error boxes.
    static juce::String platformNote();

    // True once the OS has granted audio capture, when the platform lets us ask.
    // A false answer is a hint for the menu text, never a hard gate: start()
    // always tries, because macOS keeps the audio grant out of reach of some
    // query APIs.
    static bool hasPermission();

    // Opens the OS pane where the permission is granted, when there is one.
    static void openPermissionSettings();

    // Text for the settings dialog: what to switch on and whether to restart.
    static juce::String permissionHelp();

    // Requests permission if the OS requires it. Returns false and fills
    // `error` when the user declines or the stream cannot start; `error` is
    // "permission" when the cause is the OS permission rather than hardware.
    bool start (double sampleRate, Callback callback, juce::String& error);

    void stop();
    bool isRunning() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;

    bool startTap (double sampleRate, Callback callback, juce::String& error);
    bool startScreenCapture (double sampleRate, Callback callback, juce::String& error);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SystemAudioCapture)
};
