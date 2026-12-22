// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `1cc771cc9a2b2121f983ad04d128b769bd97f62a34aca24b698cfc9c913e2c4a`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/BridgeHandlerClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.BridgeHandlers`, which calls the table of its provider. The handlers of the calls of apps that plugins add in any language that calls C, such as the engine part of a plugin on a desktop, which answer before the native parts of the platform on every platform. A method holds one handler at a time.
class BridgeHandlersClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.BridgeHandlers";

    BridgeHandlersClient() = default;
    explicit BridgeHandlersClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformBridgeHandlersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view method, BridgeHandlerClient handler, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(method), handler.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle handler) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, handler, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] BridgeHandlerClient find(std::string_view method) const noexcept {
        return BridgeHandlerClient(table->find(self, haylen::core::ContractValues::toC(method)));
    }

  private:
    const HaylenPlatformBridgeHandlersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
