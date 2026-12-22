// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `26f4868e42e86aa8e990682f7ce4a23799bfd731ad6e0b4833d6546dbe47451f`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLua.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/lua/SearcherClient.hpp"

namespace haylen::lua {

// The client of the service `haylen.lua.Searchers`, which calls the table of its provider. The searchers that find the Lua modules that scripts require by a name that no module of the engine, of the package or of `haylen.lua.Modules` takes, such as the modules of a plugin that keeps its scripts in a store of its own. The Lua layer asks the searchers in the order they were added after the modules of the package, and the first that knows the name gives the source of the module.
class SearchersClient final {
  public:
    static constexpr std::string_view kName = "haylen.lua.Searchers";

    SearchersClient() = default;
    explicit SearchersClient(HaylenObject object) noexcept : table(static_cast<const HaylenLuaSearchersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(SearcherClient searcher, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, searcher.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle searcher) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, searcher, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenLuaSearchersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lua
