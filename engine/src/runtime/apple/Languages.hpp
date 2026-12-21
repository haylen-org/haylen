#pragma once

#include "runtime/SystemObserver.hpp"
#include "runtime/apple/Notifications.hpp"

namespace haylen::platform::apple {

// Follows the languages the person prefers through `NSLocale.preferredLanguages`, which also holds the language that the settings of the system give the app alone and the `-Languages` argument of a launch, and reads them again whenever the system announces that its locale changed.
class Languages final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static void report();

    Notifications notifications;
};

} // namespace haylen::platform::apple
