#pragma once

#include "platform/SystemObserver.hpp"
#include "platform/apple/AppleNotifications.hpp"

namespace haylen::platform {

// Follows the languages the person prefers through `NSLocale.preferredLanguages`, which also holds the language that the settings of the system give the app alone and the `-AppleLanguages` argument of a launch, and reads them again whenever the system announces that its locale changed.
class AppleLanguages final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static void report();

    AppleNotifications notifications;
};

} // namespace haylen::platform
