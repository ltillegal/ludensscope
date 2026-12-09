#include "SystemAudioCapture.h"

#if JUCE_MAC

#import <Foundation/Foundation.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreAudio/CoreAudio.h>

#include <objc/message.h>
#include <objc/runtime.h>

#include <dlfcn.h>

#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace
{
    // Shared by the capture object and SystemAudioCapture so a callback already
    // queued on the sample handler queue cannot outlive the C++ object.
    struct CallbackState
    {
        std::mutex mutex;
        SystemAudioCapture::Callback callback;
        std::atomic<bool> active { true };
    };

    using Deliver = void (*) (CallbackState*, const float*, const float*, int);

    void deliverAudio (CallbackState* state, const float* left, const float* right, int frames)
    {
        if (state == nullptr)
            return;

        SystemAudioCapture::Callback callbackCopy;

        {
            std::lock_guard<std::mutex> lock (state->mutex);

            if (! state->active)
                return;

            callbackCopy = state->callback;
        }

        if (callbackCopy)
            callbackCopy (left, right, frames);
    }

    char kCaptureQueueKey = 0;
    char kTapQueueKey = 0;

    //==============================================================================
    // TCC. The screen-recording preflight says nothing about the audio-only
    // grant macOS 26 hands out for taps, so ask TCC directly for the audio
    // service. Both symbols live in the private TCC framework; a missing
    // framework just means "cannot tell", never "denied".
    using TccPreflightFn = int (*) (CFStringRef, CFDictionaryRef);
    using TccRequestFn = void (*) (CFStringRef, CFDictionaryRef, void (^) (bool));

    struct TccBridge
    {
        TccPreflightFn preflight = nullptr;
        TccRequestFn request = nullptr;

        TccBridge()
        {
            if (void* handle = dlopen ("/System/Library/PrivateFrameworks/TCC.framework/Versions/A/TCC", RTLD_NOW))
            {
                preflight = (TccPreflightFn) dlsym (handle, "TCCAccessPreflight");
                request   = (TccRequestFn) dlsym (handle, "TCCAccessRequest");
            }
        }
    };

    TccBridge& tccBridge()
    {
        static TccBridge bridge;
        return bridge;
    }

    // 0 = granted, 1 = denied, 2 = unknown, -1 = the SPI is not available.
    int audioCapturePreflight()
    {
        auto& bridge = tccBridge();

        if (bridge.preflight == nullptr)
            return -1;

        return bridge.preflight (CFSTR ("kTCCServiceAudioCapture"), nullptr);
    }

    bool requestAudioCapture()
    {
        auto& bridge = tccBridge();

        // Without the SPI the only thing we can do is try the tap and let the
        // HAL prompt or fail.
        if (bridge.request == nullptr)
            return true;

        __block bool granted = false;
        dispatch_semaphore_t semaphore = dispatch_semaphore_create (0);

        bridge.request (CFSTR ("kTCCServiceAudioCapture"), nullptr, ^(bool ok)
        {
            granted = ok;
            dispatch_semaphore_signal (semaphore);
        });

        dispatch_semaphore_wait (semaphore, dispatch_time (DISPATCH_TIME_NOW, 120ll * NSEC_PER_SEC));
        return granted;
    }

    //==============================================================================
    // The tap API and its dictionary keys are newer than the deployment target.
    // Resolving both through dlsym keeps them out of the load commands, so the
    // app still launches on macOS 13 where they do not exist.
    // FourCC selectors from AudioHardware.h, spelled out so that no symbol
    // newer than the deployment target ends up in the load commands.
    constexpr AudioObjectPropertySelector kTapFormatSelector = 0x74666d74;     // 'tfmt'
    constexpr AudioObjectPropertySelector kTapUIDSelector    = 0x74756964;     // 'tuid'
    constexpr AudioObjectPropertySelector kTapListSelector   = 0x74617023;     // 'tap#'

    using CreateTapFn  = OSStatus (*) (id, AudioObjectID*);
    using DestroyTapFn = OSStatus (*) (AudioObjectID);

    struct TapApi
    {
        CreateTapFn create = nullptr;
        DestroyTapFn destroy = nullptr;
        Class descriptionClass = nil;

        TapApi()
        {
            create = (CreateTapFn) dlsym (RTLD_DEFAULT, "AudioHardwareCreateProcessTap");
            destroy = (DestroyTapFn) dlsym (RTLD_DEFAULT, "AudioHardwareDestroyProcessTap");
            descriptionClass = (Class) objc_getClass ("CATapDescription");
        }

        bool isAvailable() const noexcept
        {
            return create != nullptr && destroy != nullptr && descriptionClass != nil;
        }
    };

    TapApi& tapApi()
    {
        static TapApi api;
        return api;
    }

    //==============================================================================
    // State shared with the IOProc block. Everything the audio thread touches
    // lives here, so stopping only has to deactivate it and drain the queue.
    struct TapRenderer
    {
        static constexpr int maxFrames = 16384;

        std::mutex mutex;
        SystemAudioCapture::Callback callback;
        std::atomic<bool> active { true };

        int channels = 2;
        double speed = 1.0;

        juce::LagrangeInterpolator interpolator[2];
        std::vector<float> pending[2];

        juce::AudioBuffer<float> planar;
        juce::AudioBuffer<float> output;

        void prepare (int inputChannels, double inputRate, double outputRate)
        {
            channels = juce::jlimit (1, 2, inputChannels);
            speed = (inputRate > 0.0 && outputRate > 0.0) ? inputRate / outputRate : 1.0;

            for (auto& buffer : pending)
                buffer.reserve ((size_t) maxFrames * 4);

            planar.setSize (2, maxFrames, false, true, false);
            output.setSize (2, maxFrames, false, true, false);
        }
    };

    void deliverTap (const std::shared_ptr<TapRenderer>& renderer,
                     const float* left, const float* right, int frames)
    {
        SystemAudioCapture::Callback callbackCopy;

        {
            std::lock_guard<std::mutex> lock (renderer->mutex);

            if (! renderer->active)
                return;

            callbackCopy = renderer->callback;
        }

        if (callbackCopy)
            callbackCopy (left, right, frames);
    }
}

//==============================================================================
// ScreenCaptureKit fallback (macOS 13).
@interface LudensScopeSystemAudioOutput : NSObject <SCStreamOutput>
{
@public
    Deliver deliver;
    std::shared_ptr<CallbackState> state;
    std::vector<float> leftScratch;
    std::vector<float> rightScratch;
}
@end

@implementation LudensScopeSystemAudioOutput

- (void)stream:(SCStream*)stream
    didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer
    ofType:(SCStreamOutputType)type
{
    juce::ignoreUnused (stream);

    const Deliver deliverFn = deliver;
    const auto callbackState = state;

    if (type != SCStreamOutputTypeAudio || deliverFn == nullptr || callbackState == nullptr)
        return;

    CMFormatDescriptionRef format = CMSampleBufferGetFormatDescription (sampleBuffer);

    if (format == nullptr)
        return;

    const AudioStreamBasicDescription* asbd =
        CMAudioFormatDescriptionGetStreamBasicDescription (format);

    if (asbd == nullptr || (asbd->mFormatFlags & kAudioFormatFlagIsFloat) == 0)
        return;

    const int frames = (int) CMSampleBufferGetNumSamples (sampleBuffer);

    if (frames <= 0)
        return;

    const bool interleaved = (asbd->mFormatFlags & kAudioFormatFlagIsNonInterleaved) == 0;
    const int channels = (int) asbd->mChannelsPerFrame;

    // AudioBufferList has a trailing array; reserve room for two buffers.
    AudioBufferList* list =
        (AudioBufferList*) malloc (sizeof (AudioBufferList) + sizeof (AudioBuffer));

    if (list == nullptr)
        return;

    CMBlockBufferRef block = nullptr;

    const OSStatus status = CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer (
        sampleBuffer, nullptr, list, sizeof (AudioBufferList) + sizeof (AudioBuffer),
        nullptr, nullptr, kCMSampleBufferFlag_AudioBufferList_Assure16ByteAlignment, &block);

    if (status == noErr && list->mNumberBuffers > 0)
    {
        const float* left = nullptr;
        const float* right = nullptr;

        if (! interleaved && list->mNumberBuffers >= 2)
        {
            left  = (const float*) list->mBuffers[0].mData;
            right = (const float*) list->mBuffers[1].mData;
        }
        else if (channels >= 1)
        {
            // Interleaved: split into scratch buffers for the caller.
            const float* source = (const float*) list->mBuffers[0].mData;

            if (source != nullptr)
            {
                leftScratch.resize ((size_t) frames);
                rightScratch.resize ((size_t) frames);

                for (int i = 0; i < frames; ++i)
                {
                    leftScratch[(size_t) i] = source[i * channels];
                    rightScratch[(size_t) i] = channels > 1 ? source[i * channels + 1]
                                                            : source[i * channels];
                }

                left = leftScratch.data();
                right = rightScratch.data();
            }
        }

        if (left != nullptr)
            deliverFn (callbackState.get(), left, right != nullptr ? right : left, frames);
    }

    if (block != nullptr)
        CFRelease (block);

    free (list);
}

@end

//==============================================================================
struct SystemAudioCapture::Impl
{
    // Core Audio process tap (macOS 14.2+).
    AudioObjectID tapID = kAudioObjectUnknown;
    AudioObjectID aggregateID = kAudioObjectUnknown;
    AudioDeviceIOProcID tapProc = nullptr;
    dispatch_queue_t tapQueue = nullptr;
    std::shared_ptr<TapRenderer> tapRenderer;

    // ScreenCaptureKit (macOS 13).
    std::shared_ptr<CallbackState> state;
    LudensScopeSystemAudioOutput* output = nil;
    SCStream* stream = nil;
    dispatch_queue_t queue = nullptr;

    bool running = false;
};

SystemAudioCapture::SystemAudioCapture() : impl (std::make_unique<Impl>()) {}

SystemAudioCapture::~SystemAudioCapture()
{
    stop();
}

bool SystemAudioCapture::isPlatformSupported()
{
    if (@available (macOS 14.2, *))
        return tapApi().isAvailable();

    if (@available (macOS 13.0, *))
        return true;

    return false;
}

bool SystemAudioCapture::hasPermission()
{
    if (@available (macOS 14.2, *))
    {
        const int state = audioCapturePreflight();

        // Without the SPI the only honest answer is "try it": the audio grant
        // is invisible to every public query API.
        return state >= 0 ? state == 0 : true;
    }

    if (@available (macOS 10.15, *))
        return CGPreflightScreenCaptureAccess();

    return false;
}

void SystemAudioCapture::openPermissionSettings()
{
    juce::URL ("x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture")
        .launchInDefaultBrowser();
}

juce::String SystemAudioCapture::permissionHelp()
{
    if (@available (macOS 14.2, *))
        return "macOS has to allow audio capture before LudensScope can listen to the "
               "system output.\n\n"
               "Turn on LudensScope under System Settings -> Privacy & Security -> "
               "System Audio Recording Only, then press Try again. If the switch was "
               "already off, quit and reopen the app after changing it.";

    return "macOS has to allow audio capture before LudensScope can listen to the "
           "system output.\n\n"
           "Turn on LudensScope under System Settings -> Privacy & Security -> "
           "Screen & System Audio Recording, then press Try again. If the switch was "
           "already off, kill and reopen the app after changing it.";
}

juce::String SystemAudioCapture::platformNote()
{
    if (@available (macOS 14.2, *))
        return "System audio needs the \"System Audio Recording\" permission: "
               "System Settings -> Privacy & Security.";

    if (@available (macOS 13.0, *))
        return "System audio needs the \"Screen & System Audio Recording\" permission: "
               "System Settings -> Privacy & Security.";

    return "System audio capture needs macOS 13.0 or newer.";
}

//==============================================================================
bool SystemAudioCapture::start (double sampleRate, Callback callbackIn, juce::String& error)
{
    stop();

    if (@available (macOS 14.2, *))
    {
        // A refused tap must not quietly fall back to the screen-recording
        // permission: the user asked for the audio-only route.
        if (tapApi().isAvailable())
            return startTap (sampleRate, callbackIn, error);
    }

    if (@available (macOS 13.0, *))
        return startScreenCapture (sampleRate, callbackIn, error);

    error = platformNote();
    return false;
}

bool SystemAudioCapture::startTap (double sampleRate, Callback callbackIn, juce::String& error)
{
    if (! tapApi().isAvailable())
    {
        error = "This macOS version cannot tap the system audio.";
        return false;
    }

    const double outputRate = sampleRate > 0.0 ? sampleRate : 48000.0;

    // Ask TCC first so the prompt appears before anything else happens. The
    // answer is only a hint: on some systems the HAL prompts by itself when the
    // tap is created, so a refused request is still worth a try.
    if (audioCapturePreflight() != 0)
        requestAudioCapture();

    // CATapDescription is only linked at runtime: referring to the class
    // directly would stop the app from launching on macOS 13.
    id allocated = ((id (*)(id, SEL)) objc_msgSend) ((id) tapApi().descriptionClass,
                                                    sel_registerName ("alloc"));
    NSArray* excludeNothing = @[];
    id description = ((id (*)(id, SEL, NSArray*)) objc_msgSend) (
        allocated, sel_registerName ("initStereoGlobalTapButExcludeProcesses:"), excludeNothing);

    if (description == nil)
    {
        error = "Could not describe the system audio tap.";
        return false;
    }

    // The uuid property is read-only on some macOS versions, so the tap is left
    // to generate its own and the UID is read back from the tap object below.
    @try
    {
        ((void (*)(id, SEL, BOOL)) objc_msgSend) (description, sel_registerName ("setPrivate:"), YES);
        ((void (*)(id, SEL, id)) objc_msgSend) (description, sel_registerName ("setName:"),
                                                @"LudensScope System Audio");
    }
    @catch (NSException* exception)
    {
        error = "Could not configure the system audio tap: "
                    + juce::String (exception.reason != nil ? exception.reason.UTF8String
                                                            : "unknown reason");
        return false;
    }

    AudioObjectID tapID = kAudioObjectUnknown;
    OSStatus status = tapApi().create (description, &tapID);

    if (status != noErr || tapID == kAudioObjectUnknown)
    {
        error = audioCapturePreflight() == 1
                    ? juce::String ("permission")
                    : "Could not tap the system audio (Core Audio error "
                          + juce::String ((int) status) + ").";
        return false;
    }

    // Aggregate device, following the pattern that works on macOS 26 (audiotee):
    // no sub-devices, an explicit clock master and the tap attached after
    // creation. The Core Audio key constants are macros in the SDK, so the
    // dictionary carries their literal strings.
    NSMutableDictionary* aggregate = [NSMutableDictionary dictionary];
    aggregate[@"name"] = @"LudensScope System Audio";
    aggregate[@"uid"] = [[NSUUID UUID] UUIDString];
    aggregate[@"private"] = @YES;
    aggregate[@"stacked"] = @NO;
    aggregate[@"subdevices"] = @[];
    aggregate[@"master"] = @0;

    AudioObjectID aggregateID = kAudioObjectUnknown;
    status = AudioHardwareCreateAggregateDevice ((__bridge CFDictionaryRef) aggregate, &aggregateID);

    if (status != noErr || aggregateID == kAudioObjectUnknown)
    {
        tapApi().destroy (tapID);
        error = "Could not create the system audio device (Core Audio error "
                    + juce::String ((int) status) + ").";
        return false;
    }

    // The tap list is a CFArray<CFString> of tap UIDs, set on the live device.
    AudioObjectPropertyAddress tapUIDAddress { kTapUIDSelector,
                                               kAudioObjectPropertyScopeGlobal,
                                               kAudioObjectPropertyElementMain };

    CFStringRef tapUID = nullptr;
    UInt32 tapUIDSize = sizeof (tapUID);
    const OSStatus uidStatus = AudioObjectGetPropertyData (tapID, &tapUIDAddress, 0, nullptr,
                                                           &tapUIDSize, &tapUID);

    if (uidStatus != noErr || tapUID == nullptr)
    {
        AudioHardwareDestroyAggregateDevice (aggregateID);
        tapApi().destroy (tapID);
        error = "Could not identify the system audio tap (Core Audio error "
                    + juce::String ((int) uidStatus) + ").";
        return false;
    }

    const void* listValue = (const void*) tapUID;
    CFArrayRef tapList = CFArrayCreate (nullptr, &listValue, 1, &kCFTypeArrayCallBacks);

    AudioObjectPropertyAddress tapListAddress { kTapListSelector,
                                                kAudioObjectPropertyScopeGlobal,
                                                kAudioObjectPropertyElementMain };

    status = AudioObjectSetPropertyData (aggregateID, &tapListAddress, 0, nullptr,
                                         sizeof (tapList), &tapList);

    CFRelease (tapList);
    CFRelease (tapUID);

    if (status != noErr)
    {
        AudioHardwareDestroyAggregateDevice (aggregateID);
        tapApi().destroy (tapID);
        error = "Could not attach the system audio tap (Core Audio error "
                    + juce::String ((int) status) + ").";
        return false;
    }

    // The aggregate exposes the tap's stream as its input; the rate is the
    // hardware rate and rarely the one the analyser was prepared for.
    AudioStreamBasicDescription format {};
    AudioObjectPropertyAddress formatAddress { kAudioDevicePropertyStreamFormat,
                                               kAudioObjectPropertyScopeInput,
                                               kAudioObjectPropertyElementMain };
    UInt32 formatSize = sizeof (format);

    bool hasFormat = AudioObjectGetPropertyData (aggregateID, &formatAddress,
                                                 0, nullptr, &formatSize, &format) == noErr;

    if (! hasFormat)
    {
        // The aggregate reports its input format lazily; the tap itself always
        // knows it, so ask the tap object directly.
        AudioObjectPropertyAddress tapFormatAddress { kTapFormatSelector,
                                                       kAudioObjectPropertyScopeGlobal,
                                                       kAudioObjectPropertyElementMain };
        formatSize = sizeof (format);
        hasFormat = AudioObjectGetPropertyData (tapID, &tapFormatAddress, 0, nullptr,
                                                &formatSize, &format) == noErr;
    }

    const int inputChannels = hasFormat && format.mChannelsPerFrame > 0
                                  ? (int) format.mChannelsPerFrame : 2;
    const double inputRate = hasFormat && format.mSampleRate > 0.0
                                 ? format.mSampleRate : outputRate;

    auto renderer = std::make_shared<TapRenderer>();
    renderer->callback = std::move (callbackIn);
    renderer->prepare (inputChannels, inputRate, outputRate);

    dispatch_queue_t tapQueue = dispatch_queue_create ("ludensscope.systemaudio.tap",
                                                       DISPATCH_QUEUE_SERIAL);
    dispatch_queue_set_specific (tapQueue, &kTapQueueKey, &kTapQueueKey, nullptr);

    // The renderer is captured by value: the block keeps it alive even if the
    // capture object is destroyed while the HAL is still running the proc.
    AudioDeviceIOProcID procID = nullptr;

    status = AudioDeviceCreateIOProcIDWithBlock (&procID, aggregateID, tapQueue,
        ^(const AudioTimeStamp* now, const AudioBufferList* inputData, const AudioTimeStamp* inputTime,
          AudioBufferList* outputData, const AudioTimeStamp* outputTime)
        {
            juce::ignoreUnused (now, inputTime, outputData, outputTime);

            if (inputData == nullptr || inputData->mNumberBuffers == 0)
                return;

            auto& state = *renderer;

            if (! state.active)
                return;

            const AudioBuffer& first = inputData->mBuffers[0];

            if (first.mData == nullptr)
                return;

            // Either one interleaved buffer or one buffer per channel.
            const int channels = inputData->mNumberBuffers >= 2
                                     ? 1 : juce::jlimit (1, 2, (int) first.mNumberChannels);
            const int bytesPerFrame = (int) sizeof (float) * channels;
            const int frames = bytesPerFrame > 0
                                   ? (int) (first.mDataByteSize / (UInt32) bytesPerFrame) : 0;

            if (frames <= 0 || frames > TapRenderer::maxFrames)
                return;

            if (inputData->mNumberBuffers >= 2)
            {
                const float* left = (const float*) inputData->mBuffers[0].mData;
                const float* right = (const float*) inputData->mBuffers[1].mData;

                if (left == nullptr || right == nullptr)
                    return;

                state.pending[0].insert (state.pending[0].end(), left, left + frames);
                state.pending[1].insert (state.pending[1].end(), right, right + frames);
            }
            else
            {
                const float* source = (const float*) first.mData;
                float* left = state.planar.getWritePointer (0);
                float* right = state.planar.getWritePointer (1);

                for (int i = 0; i < frames; ++i)
                {
                    left[i] = source[i * channels];
                    right[i] = channels > 1 ? source[i * channels + 1] : source[i * channels];
                }

                state.pending[0].insert (state.pending[0].end(), left, left + frames);
                state.pending[1].insert (state.pending[1].end(), right, right + frames);
            }

            int available = (int) state.pending[0].size();

            // Guard against a stalled stream filling memory for ever.
            if (available > TapRenderer::maxFrames * 2)
            {
                const int drop = available - TapRenderer::maxFrames;

                for (auto& buffer : state.pending)
                    buffer.erase (buffer.begin(), buffer.begin() + drop);

                available -= drop;
            }

            int produced = 0;
            int used = 0;

            if (std::abs (state.speed - 1.0) < 1.0e-9)
            {
                produced = juce::jmin (available, TapRenderer::maxFrames);
                used = produced;

                std::memcpy (state.output.getWritePointer (0), state.pending[0].data(),
                             sizeof (float) * (size_t) produced);
                std::memcpy (state.output.getWritePointer (1), state.pending[1].data(),
                             sizeof (float) * (size_t) produced);
            }
            else
            {
                produced = (int) std::floor ((double) available / state.speed);
                produced = juce::jmin (produced, TapRenderer::maxFrames);

                if (produced <= 0)
                    return;

                used = state.interpolator[0].process (state.speed, state.pending[0].data(),
                                                      state.output.getWritePointer (0), produced);
                state.interpolator[1].process (state.speed, state.pending[1].data(),
                                               state.output.getWritePointer (1), produced);
            }

            if (used > 0)
            {
                for (auto& buffer : state.pending)
                    buffer.erase (buffer.begin(), buffer.begin() + used);
            }

            if (produced > 0)
                deliverTap (renderer, state.output.getReadPointer (0),
                            state.output.getReadPointer (1), produced);
        });

    if (status != noErr || procID == nullptr)
    {
        AudioHardwareDestroyAggregateDevice (aggregateID);
        tapApi().destroy (tapID);
        error = "Could not read the system audio stream (Core Audio error "
                    + juce::String ((int) status) + ").";
        return false;
    }

    status = AudioDeviceStart (aggregateID, procID);

    // With the auto-start flag the device may already be running, which is a
    // start error the caller does not care about.
    if (status != noErr)
    {
        UInt32 deviceRunning = 0;
        UInt32 runningSize = sizeof (deviceRunning);
        AudioObjectPropertyAddress runningAddress { kAudioDevicePropertyDeviceIsRunning,
                                                    kAudioObjectPropertyScopeGlobal,
                                                    kAudioObjectPropertyElementMain };

        const bool alreadyRunning = AudioObjectGetPropertyData (aggregateID, &runningAddress,
                                                                0, nullptr, &runningSize,
                                                                &deviceRunning) == noErr
                                    && deviceRunning != 0;

        if (! alreadyRunning)
        {
            AudioDeviceDestroyIOProcID (aggregateID, procID);
            AudioHardwareDestroyAggregateDevice (aggregateID);
            tapApi().destroy (tapID);
            error = audioCapturePreflight() == 1
                        ? juce::String ("permission")
                        : "Could not start the system audio device (Core Audio error "
                              + juce::String ((int) status) + ").";
            return false;
        }
    }

    impl->tapID = tapID;
    impl->aggregateID = aggregateID;
    impl->tapProc = procID;
    impl->tapQueue = tapQueue;
    impl->tapRenderer = renderer;
    impl->running = true;

    return true;
}

bool SystemAudioCapture::startScreenCapture (double sampleRate, Callback callbackIn, juce::String& error)
{
    stop();

    if (! hasPermission())
    {
        // This shows the system prompt once; if it was declined before, the
        // call returns false without asking again.
        CGRequestScreenCaptureAccess();

        if (! hasPermission())
        {
            error = "permission";
            return false;
        }
    }

    auto callbackState = std::make_shared<CallbackState>();
    callbackState->callback = std::move (callbackIn);
    impl->state = callbackState;

    auto* output = [[LudensScopeSystemAudioOutput alloc] init];
    output->state = callbackState;
    output->deliver = deliverAudio;

    __block SCShareableContent* content = nil;
    __block NSError* contentError = nil;
    __block NSError* startError = nil;
    __block BOOL started = NO;

    dispatch_semaphore_t semaphore = dispatch_semaphore_create (0);

    // This is the call that triggers the system permission prompt.
    [SCShareableContent getShareableContentExcludingDesktopWindows: NO
                                               onScreenWindowsOnly: NO
                                                 completionHandler: ^(SCShareableContent* c,
                                                                      NSError* e)
    {
        content = c;
        contentError = e;
        dispatch_semaphore_signal (semaphore);
    }];

    if (dispatch_semaphore_wait (semaphore,
                                 dispatch_time (DISPATCH_TIME_NOW, 20ll * NSEC_PER_SEC)) != 0)
    {
        error = "Timed out waiting for system audio access.";
        return false;
    }

    if (content == nil || content.displays.count == 0)
    {
        if (contentError != nil && contentError.code == -3801)
        {
            error = "permission";
            return false;
        }

        error = contentError != nil ? juce::String::fromUTF8 (contentError.localizedDescription.UTF8String)
                                    : juce::String ("No display available for audio capture.");
        return false;
    }

    SCDisplay* display = content.displays.firstObject;

    if (display == nil)
    {
        error = "No display available for audio capture.";
        return false;
    }

    SCContentFilter* filter = [[SCContentFilter alloc] initWithDisplay: display
                                                    excludingWindows: @[]];

    SCStreamConfiguration* configuration = [[SCStreamConfiguration alloc] init];
    configuration.capturesAudio = YES;
    configuration.excludesCurrentProcessAudio = YES;
    configuration.sampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    configuration.channelCount = 2;
    configuration.showsCursor = NO;

    // Video is unavoidable with a display filter; keep it as cheap as
    // possible since only the audio is used.
    configuration.width = 2;
    configuration.height = 2;
    configuration.minimumFrameInterval = CMTimeMake (1, 1);

    SCStream* stream = [[SCStream alloc] initWithFilter: filter
                                          configuration: configuration
                                               delegate: nil];

    dispatch_queue_t queue = dispatch_queue_create ("ludensscope.systemaudio",
                                                    DISPATCH_QUEUE_SERIAL);
    dispatch_queue_set_specific (queue, &kCaptureQueueKey, &kCaptureQueueKey, nullptr);
    impl->queue = queue;
    NSError* addError = nil;

    if (! [stream addStreamOutput: output
                             type: SCStreamOutputTypeAudio
               sampleHandlerQueue: queue
                            error: &addError])
    {
        error = addError != nil ? juce::String::fromUTF8 (addError.localizedDescription.UTF8String)
                                : juce::String ("Could not attach the audio output.");
        return false;
    }

    semaphore = dispatch_semaphore_create (0);

    [stream startCaptureWithCompletionHandler: ^(NSError* e)
    {
        started = (e == nil);
        startError = e;
        dispatch_semaphore_signal (semaphore);
    }];

    if (dispatch_semaphore_wait (semaphore,
                                 dispatch_time (DISPATCH_TIME_NOW, 20ll * NSEC_PER_SEC)) != 0
        || ! started)
    {
        error = startError != nil
                    ? juce::String::fromUTF8 (startError.localizedDescription.UTF8String)
                    : juce::String ("Could not start system audio capture. Check "
                                    "System Settings -> Privacy & Security -> "
                                    "Screen & System Audio Recording.");
        return false;
    }

    impl->output = output;
    impl->stream = stream;
    impl->running = true;
    return true;
}

void SystemAudioCapture::stop()
{
    if (impl == nullptr)
        return;

    if (auto renderer = impl->tapRenderer)
    {
        {
            std::lock_guard<std::mutex> lock (renderer->mutex);
            renderer->active = false;
            renderer->callback = nullptr;
        }

        if (impl->tapQueue != nullptr
            && dispatch_get_specific (&kTapQueueKey) != &kTapQueueKey)
            dispatch_sync (impl->tapQueue, ^{});
    }

    if (auto state = impl->state)
    {
        std::lock_guard<std::mutex> lock (state->mutex);
        state->active = false;
        state->callback = nullptr;
    }

    impl->running = false;

    // Core Audio tap: the queue is drained above, so stopping the device now
    // cannot race with a callback that still holds the renderer.
    if (impl->aggregateID != kAudioObjectUnknown)
    {
        if (impl->tapProc != nullptr)
        {
            AudioDeviceStop (impl->aggregateID, impl->tapProc);
            AudioDeviceDestroyIOProcID (impl->aggregateID, impl->tapProc);
            impl->tapProc = nullptr;
        }

        AudioHardwareDestroyAggregateDevice (impl->aggregateID);
        impl->aggregateID = kAudioObjectUnknown;
    }

    if (impl->tapID != kAudioObjectUnknown)
    {
        tapApi().destroy (impl->tapID);
        impl->tapID = kAudioObjectUnknown;
    }

    impl->tapQueue = nullptr;
    impl->tapRenderer.reset();

    // ScreenCaptureKit.
    if (impl->stream != nil)
    {
        if (@available (macOS 13.0, *))
        {
            dispatch_semaphore_t semaphore = dispatch_semaphore_create (0);

            [impl->stream stopCaptureWithCompletionHandler: ^(NSError*) { dispatch_semaphore_signal (semaphore); }];
            dispatch_semaphore_wait (semaphore,
                                     dispatch_time (DISPATCH_TIME_NOW, 5ll * NSEC_PER_SEC));

            // Drain sample handlers that were already queued. The shared state
            // is inactive now, so any callback that slips through is a no-op.
            if (impl->queue != nullptr
                && dispatch_get_specific (&kCaptureQueueKey) != &kCaptureQueueKey)
                dispatch_sync (impl->queue, ^{});
        }
    }

    impl->stream = nil;
    impl->output = nil;
    impl->state.reset();
    impl->queue = nullptr;
}

bool SystemAudioCapture::isRunning() const noexcept
{
    return impl != nullptr && impl->running;
}

#endif
