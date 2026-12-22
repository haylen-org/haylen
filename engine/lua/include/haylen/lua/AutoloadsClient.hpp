// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `b9640afca30232e6fa608e1db8f26c53d14a08492ef90de31af20bce581c1f24`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLua.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/lua/AutoloadClient.hpp"

namespace haylen::lua {

// The client of the service `haylen.lua.Autoloads`, which calls the table of its provider. The autoloads that plugins add to an app that runs Lua, app-wide modules that live as long as the app and receive its lifecycle callbacks, as the autoloads of `lua.autoloads` of `haylen.json` do. An autoload that a plugin adds before the app starts loads before the autoloads of the app, and one that it adds while the app runs loads at once. Each autoload takes the name that `haylen.autoload` gives its module, such as `playerData` for `state.player-data`.
class AutoloadsClient final {
  public:
    static constexpr std::string_view kName = "haylen.lua.Autoloads";

    AutoloadsClient() = default;
    explicit AutoloadsClient(HaylenObject object) noexcept : table(static_cast<const HaylenLuaAutoloadsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(AutoloadClient autoload, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, autoload.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle autoload) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, autoload, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenLuaAutoloadsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lua
