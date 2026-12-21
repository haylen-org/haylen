#pragma once

#include <TargetConditionals.h>

#import <Foundation/Foundation.h>

#include "platform/SystemObserver.hpp"
#include "platform/apple/AppleNotifications.hpp"

namespace haylen::platform {

// Follows the memory of the device and raises a memory warning whenever it runs low. AppKit sends apps no memory warnings, so on macOS the observer follows the memory pressure of the system with its level, while the memory warnings of UIKit tell no level.
class AppleMemory final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
#if TARGET_OS_OSX
    void warn() const;

    dispatch_source_t pressure = nil;
#else
    static void warn();

    AppleNotifications notifications;
#endif
};

} // namespace haylen::platform
