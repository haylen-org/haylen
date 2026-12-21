#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#import <Foundation/Foundation.h>

#include "haylen/platform/BackgroundAudioProvider.hpp"

namespace haylen::platform::apple {

// Keeps the frames of a UIKit app that plays audio in the background running there. The display link of UIKit stops in the background, so a timer of the main run loop runs the frames, which refill the streams of the mixer. UIKit runs it only while the audio session plays, and suspends the app once its sound stops. On iOS, iPadOS, tvOS and visionOS the app declares that it plays there with the mode `audio` of `UIBackgroundModes` in the `Info.plist` of its bundle, while a Mac keeps every Mac Catalyst app running in the background.
class BackgroundAudio final : public BackgroundAudioProvider {
  public:
    [[nodiscard]] bool isDeclared() noexcept override;

    // Takes whether the app that starts plays in the background, and turns it on or off while the app runs.
    void setEnabled(bool value) noexcept override;

    // Runs the frame at `kFramesPerSecond` while the app is in the background and plays there, until the app comes back. The app may turn its background audio on after it went there, such as the app that a hold of the engine starts without a window, whose engine starts once the runtime ran it in the background.
    void enterBackground(void (^value)());
    void enterForeground() noexcept;

  private:
    static constexpr double kFramesPerSecond = 10.0;

    [[nodiscard]] static bool hasAudioMode();
    void follow();

#if TARGET_OS_MACCATALYST
    bool declared = true;
#else
    bool declared = hasAudioMode();
#endif
    bool enabled = false;
    bool reported = false;
    void (^frame)() = nil;
    NSTimer* timer = nil;
};

} // namespace haylen::platform::apple
#endif
