#pragma once

#include <string>

#include "haylen/platform/SystemInfo.hpp"

namespace haylen::platform {

// The system of Linux as the engine sees it: what the device is.
class LinuxSystem final {
  public:
    [[nodiscard]] static SystemInfo getInfo();

  private:
    [[nodiscard]] static std::string getSystemVersion();
};

} // namespace haylen::platform
