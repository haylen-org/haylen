#pragma once

#include <format>
#include <optional>
#include <stdexcept>

#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Kernel.hpp"

namespace haylen::platform {

// Finds the services of the plugin contract that the plugin of the runtime of the platform provides in the kernel of the process, or through the services of one engine, which an embedded app reaches only where `EmbeddedScope` shares them. A capability that the platform lacks has no provider, so its client is absent and answers as the description of the contract says.
class RuntimeServices final {
  public:
    template <typename Client> [[nodiscard]] static Client find(core::Kernel& kernel) {
        return find<Client>(kernel.getServices());
    }

    template <typename Client> [[nodiscard]] static Client find(const core::ServiceRegistry& services) {
        return Client(services.find(Client::kName).value_or(HaylenObject{}));
    }

    // Finds a service that the runtime of every platform provides, such as `haylen.platform.System`. Throws `std::logic_error` when the plugins of the process have not started or the runtime provides none, which no runtime of the engine or of a port reaches.
    template <typename Client> [[nodiscard]] static Client require(core::Kernel& kernel) {
        return require<Client>(kernel.getServices());
    }

    template <typename Client> [[nodiscard]] static Client require(const core::ServiceRegistry& services) {
        const std::optional<HaylenObject> object = services.find(Client::kName);
        if (!object) {
            throw std::logic_error(std::format("The platform provides no \"{}\". Start the plugins of the process, with the plugin of the runtime of the platform, before the first app.", Client::kName));
        }

        return Client(*object);
    }
};

} // namespace haylen::platform
