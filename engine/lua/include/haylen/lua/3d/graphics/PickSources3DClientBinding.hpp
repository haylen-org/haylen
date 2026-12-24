// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `495c97037e49d728f3ee2a845804967e783df0c00883821eba753c99caa22df5`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/3d/graphics/PickSource3DClient.hpp"
#include "haylen/3d/graphics/PickSources3DClient.hpp"
#include "haylen/lua/3d/graphics/ScriptedPickSource3DProvider.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::graphics3d {

// The client of the service `haylen.graphics3d.PickSources3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The sources of picks of plugins, which tell the inspector where the instances of render worlds stand and move them. While a person picks on the screen in development, the inspector selects the instance under the press and shows a gizmo at its place. An instance that a plugin places itself, such as a car that its simulation drives, stands where its source says, and a drag of the gizmo reaches the source, which moves what it keeps, so the next frame does not take the edit back. An instance that no source places stands at its place in the world, and the gizmo moves it there.
class PickSources3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.graphics3d.PickSources3D";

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
            const haylen::graphics3d::PickSources3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto source = readGraphics3dPickSource3DObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, source, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::PickSources3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto source = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(source);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::graphics3d::PickSource3DClient readGraphics3dPickSource3DObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.graphics3d.PickSource3D", object)) {
            return haylen::graphics3d::PickSource3DClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::graphics3d::ScriptedPickSource3DProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.graphics3d.PickSource3D", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::graphics3d::PickSource3DClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.graphics3d.PickSource3D");
        return haylen::graphics3d::PickSource3DClient();
    }
};

} // namespace haylen::lua::graphics3d
