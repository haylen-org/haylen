// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `2cd73d526ecbf54041e688bcdb850c68e078852c291cd4574d0c987d3be46d22`.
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
