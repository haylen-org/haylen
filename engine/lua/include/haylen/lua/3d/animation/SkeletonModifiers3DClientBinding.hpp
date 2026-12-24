// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `43836f8eac7e14f1b5c6e3150cf7fe6c5ca671a98aba288aa9809cf9e4fc67f6`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/3d/animation/SkeletonModifier3DClient.hpp"
#include "haylen/3d/animation/SkeletonModifiers3DClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::animation3d {

// The client of the service `haylen.animation3d.SkeletonModifiers3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The kinds of skeleton modifiers that plugins add by name, which the `kind` of a description names beside those of the engine, such as `twoBone` and `lookAt`.
class SkeletonModifiers3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.animation3d.SkeletonModifiers3D";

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
            const haylen::animation3d::SkeletonModifiers3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto modifier = readAnimation3dSkeletonModifier3DObject(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, modifier, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::animation3d::SkeletonModifiers3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto modifier = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(modifier);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::animation3d::SkeletonModifier3DClient readAnimation3dSkeletonModifier3DObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.animation3d.SkeletonModifier3D", object)) {
            return haylen::animation3d::SkeletonModifier3DClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.animation3d.SkeletonModifier3D", "The interface \"haylen.animation3d.SkeletonModifier3D\" stays out of Lua. A script adds a kind of its own with `animation3d.addModifierKind`, whose tables keep the functions of each modifier. Implement it in the engine part of the plugin.");
        return haylen::animation3d::SkeletonModifier3DClient();
    }
};

} // namespace haylen::lua::animation3d
