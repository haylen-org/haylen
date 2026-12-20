#pragma once

#include "platform/SystemObserver.hpp"

namespace haylen::platform {

// Follows the languages of the environment of the process, which Linux sets when the session starts and never changes while the app runs, so it reports them once.
class LinuxLanguages final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;
};

} // namespace haylen::platform
