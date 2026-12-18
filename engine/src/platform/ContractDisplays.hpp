#pragma once

#include <vector>

#include "haylen/platform/Display.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"

namespace haylen::platform {

// Reads the displays of the system that `haylen.platform.SystemDisplays` lists into displays of the engine.
class ContractDisplays final {
  public:
    [[nodiscard]] static std::vector<Display> read(const SystemDisplaysClient& client);
};

} // namespace haylen::platform
