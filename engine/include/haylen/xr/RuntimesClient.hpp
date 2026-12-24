// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `a5173b2fc2877fc77dce003cf7b66e3abe55b306c778bd706da063e0efe60d4e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/xr/RuntimeClient.hpp"

namespace haylen::xr {

// The client of the service `haylen.xr.Runtimes`, which calls the table of its provider. The runtimes of XR that the engine, the platforms and plugins add, which the engine asks for the modes of sessions, the runtime added last first.
class RuntimesClient final {
  public:
    static constexpr std::string_view kName = "haylen.xr.Runtimes";

    RuntimesClient() = default;
    explicit RuntimesClient(HaylenObject object) noexcept : table(static_cast<const HaylenXrRuntimesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(RuntimeClient runtime, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, runtime.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle runtime) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, runtime, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenXrRuntimesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::xr
