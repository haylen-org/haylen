// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `52b83c9fe4178deffe8648c3f3b24eaedb2333fdf97447dbd7be0444a79f5b24`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/NativeCallsClient.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.BridgeHandler`, which calls the table of its provider. The handler of the calls of apps to one method, which a plugin adds to `haylen.platform.BridgeHandlers` and which answers each call exactly once through `resolve` of `haylen.platform.NativeReplies`, at once or later from any thread.
class BridgeHandlerClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.BridgeHandler";

    BridgeHandlerClient() = default;
    explicit BridgeHandlerClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformBridgeHandlerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->call == nullptr) {
            return "the function \"call\"";
        }
        if (table->cancel == nullptr) {
            return "the function \"cancel\"";
        }
        return {};
    }

    void call(const NativeCallsClient::Call& call) const {
        const HaylenPlatformNativeCallsCall callValue = NativeCallsClient::Call::toC(call);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->call(self, &callValue, failure.getError());
        failure.check(code, kName, "call");
    }

    void cancel(std::uint64_t id) const noexcept {
        table->cancel(self, id);
    }

  private:
    const HaylenPlatformBridgeHandlerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
