// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `60881a99f3cedf3949f3ab2577249b15d4cb0244f6e1bcf074816078b1dc3e5f`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Network`, which calls the table of its provider. What the platform tells of the network of the app: why it blocked a connection and what the project of the app lacks for network access, which the failures of the sockets of the engine tell the person.
class NetworkClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.Network";
    static constexpr std::string_view kAbsent = "This platform neither blocks the connections of an app nor gates its network access in the project of the app, so it has nothing to explain.";

    NetworkClient() = default;
    explicit NetworkClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNetworkTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view explainBlockedSocket(std::int64_t socket) const noexcept {
        if (table == nullptr) {
            return {};
        }
        return core::ContractValues::fromC(table->explainBlockedSocket(self, socket));
    }

    [[nodiscard]] std::string_view getRequirement() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return core::ContractValues::fromC(table->getRequirement(self));
    }

  private:
    const HaylenPlatformNetworkTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
