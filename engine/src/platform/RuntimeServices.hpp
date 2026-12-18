#pragma once

#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Kernel.hpp"

namespace haylen::platform {

// Finds the services of the plugin contract that the plugin of the runtime of the platform provides in the kernel of the process. A capability that the platform lacks has no provider, so its client is absent and answers as the description of the contract says.
class RuntimeServices final {
  public:
    template <typename Client> [[nodiscard]] static Client find(core::Kernel& kernel) {
        return Client(kernel.getServices().find(Client::kName).value_or(HaylenObject{}));
    }
};

} // namespace haylen::platform
