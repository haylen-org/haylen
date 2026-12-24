// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `16c00ecf145dc0224813fd3bd02ba0ae6652c3eb9f3f24e1eb137eaffe9819c8`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/input/FilterClient.hpp"
#include "haylen/input/FiltersClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/input/ScriptedFilterProvider.hpp"

namespace haylen::lua::input {

// The client of the service `haylen.input.Filters` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The filters that plugins add, which hear the input of the player as it arrives, in the order they were added, before the input, the UI and the app read it, such as a plugin that turns the keys of a remote into commands of its own. The edits of native text fields reach their fields, and gamepads and the devices of plugins are read as state, so filters never receive them.
class FiltersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.Filters";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::FiltersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto filter = readInputFilterObject(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(filter, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::FiltersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto filter = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(filter);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::input::FilterClient readInputFilterObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.input.Filter", object)) {
            return haylen::input::FilterClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::input::ScriptedFilterProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.input.Filter", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::input::FilterClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.input.Filter");
        return haylen::input::FilterClient();
    }
};

} // namespace haylen::lua::input
