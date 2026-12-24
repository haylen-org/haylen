// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `e79913eeb6816c8da0b026d482a60c358cd327ed1247ae0c98a8a7ccbf9cba06`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/TransportClient.hpp"

namespace haylen::net {

// The client of the service `haylen.net.Transports`, which calls the table of its provider. The transports that plugins add by name, which open the peers of sessions of players next to the sessions of the engine.
class TransportsClient final {
  public:
    static constexpr std::string_view kName = "haylen.net.Transports";

    TransportsClient() = default;
    explicit TransportsClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetTransportsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, TransportClient transport, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), transport.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle transport) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, transport, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] TransportClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<TransportClient>(result, kName, "find");
        return TransportClient(result);
    }

  private:
    const HaylenNetTransportsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
