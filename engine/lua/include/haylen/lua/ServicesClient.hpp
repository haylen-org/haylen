// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `a3d0f4fb18a55b870ef51734d612d8488bad6a78e1edc00a33032c0b852d8328`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLua.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ServiceClient.hpp"

namespace haylen::lua {

// The client of the service `haylen.lua.Services`, which calls the table of its provider. The services that plugins publish for scripts by name, which `haylen.plugins.service` returns: an object of a registered type that a native plugin publishes, or the table that a Lua plugin provides. A name that several plugins publish answers with the one published last, so a plugin replaces what scripts reach under a name.
class ServicesClient final {
  public:
    static constexpr std::string_view kName = "haylen.lua.Services";

    ServicesClient() = default;
    explicit ServicesClient(HaylenObject object) noexcept : table(static_cast<const HaylenLuaServicesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, ServiceClient service, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), service.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle service) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, service, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenLuaServicesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lua
