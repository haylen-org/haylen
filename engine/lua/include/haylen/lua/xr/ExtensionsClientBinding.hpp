// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5f14fdbaec314dc8040a082c1a7fe32da1c01422dea9d5e5b61bd1faf8445e24`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/xr/ScriptedExtensionProvider.hpp"
#include "haylen/xr/ExtensionClient.hpp"
#include "haylen/xr/ExtensionsClient.hpp"

namespace haylen::lua::xr {

// The client of the service `haylen.xr.Extensions` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The extensions of the sessions of XR that plugins add, which every session that opens after an extension was added asks for its features and tells of its frames.
class ExtensionsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.xr.Extensions";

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
            const haylen::xr::ExtensionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto extension = readXrExtensionObject(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(extension, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::ExtensionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto extension = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(extension);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::xr::ExtensionClient readXrExtensionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.xr.Extension", object)) {
            return haylen::xr::ExtensionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::xr::ScriptedExtensionProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.xr.Extension", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::xr::ExtensionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.xr.Extension");
        return haylen::xr::ExtensionClient();
    }
};

} // namespace haylen::lua::xr
