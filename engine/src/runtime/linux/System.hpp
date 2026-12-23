#pragma once

#include <string>

#include "haylen/platform/SystemInfo.hpp"

namespace haylen::platform::linux {

// The system of Linux as the engine sees it: what the device is and the environment of the process.
class System final {
  public:
    [[nodiscard]] static SystemInfo getInfo();

    // The value of a variable of the environment of the process, which is empty when it is not set.
    [[nodiscard]] static std::string readVariable(const char* name);

  private:
    [[nodiscard]] static std::string getSystemVersion();
};

} // namespace haylen::platform::linux
