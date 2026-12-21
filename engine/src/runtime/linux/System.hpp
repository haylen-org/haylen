#pragma once

#include <string>

#include "haylen/platform/SystemInfo.hpp"

namespace haylen::platform::linux {

// The system of Linux as the engine sees it: what the device is.
class System final {
  public:
    [[nodiscard]] static SystemInfo getInfo();

  private:
    [[nodiscard]] static std::string getSystemVersion();
};

} // namespace haylen::platform::linux
