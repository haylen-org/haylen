#pragma once

#include "runtime/SystemObserver.hpp"

namespace haylen::platform::linux {

// Follows the languages of the environment of the process, which Linux sets when the session starts and never changes while the app runs, so it reports them once.
class Languages final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;
};

} // namespace haylen::platform::linux
