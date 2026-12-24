// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `abed289561ceeeeebfc3f93357823c94402bd857f8189b6d3d5c0de5b118121e`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/animation/BlendNodeClient.hpp"
#include "haylen/animation/BlendNodesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::animation {

// The client of the service `haylen.animation.BlendNodes` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The blend nodes that plugins add by name, which animators name with the layers that they blend.
class BlendNodesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.animation.BlendNodes";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"add", &add},
            {"remove", &remove},
            {"find", &find},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::animation::BlendNodesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto node = readAnimationBlendNodeObject(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, node, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::animation::BlendNodesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto node = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(node);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::animation::BlendNodesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.animation.BlendNode");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::animation::BlendNodeClient readAnimationBlendNodeObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.animation.BlendNode", object)) {
            return haylen::animation::BlendNodeClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.animation.BlendNode", "The interface \"haylen.animation.BlendNode\" stays out of Lua. Every animator that blends asks its blend node in every update, which a call across the Lua boundary would make a call for each animator of every frame, so scripts name the blend nodes of plugins on their animators. Implement it in the engine part of the plugin.");
        return haylen::animation::BlendNodeClient();
    }
};

} // namespace haylen::lua::animation
