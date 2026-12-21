#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
#include <CoreFoundation/CoreFoundation.h>
#endif

#include "haylen/platform/Battery.hpp"
#include "runtime/SystemObserver.hpp"
#include "runtime/apple/Notifications.hpp"

namespace haylen::platform::apple {

// Follows the battery: the power sources of IOKit on macOS and Mac Catalyst, the battery monitoring of `UIDevice` on iOS and iPadOS, and no battery on tvOS, since TVs run on mains power.
class Battery final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
    // The internal battery among the power sources, or none on Macs that run on mains power alone.
    [[nodiscard]] static platform::Battery readPowerSources();

    // The callback of the run loop source that IOKit signals whenever a power source changes.
    static void powerSourcesChanged(void* context);

    CFRunLoopSourceRef source = nullptr;
#elif TARGET_OS_IOS || TARGET_OS_VISION
    [[nodiscard]] static platform::Battery readDevice();
    static void report();

    Notifications notifications;
#endif
};

} // namespace haylen::platform::apple
