// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `899e91376110b7edb21e86902a2a5a83dfbf012e14160dd5c32254ccf83808be`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/scenes/TransitionClient.hpp"

namespace haylen::lua::scenes {

// The client of the interface `haylen.scenes.Transition` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A transition that its maker built whole, the effect that draws it with the easing curve of its progress, such as a transition of a plugin or of scripts. The service renders the scenes before and after the change into two images and asks the transition to draw them over the frame.
class TransitionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.scenes.Transition";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"getNeeds", &getNeeds},
            {"ease", &ease},
            {"render", &render},
            {"release", &release},
            {"getPlacement", &getPlacement},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getNeeds(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::TransitionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getNeeds();
            pushScenesTransitionNeeds(L, result);
            return 1;
        });
        // clang-format on
    }

    static int ease(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::TransitionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto progress = haylen::lua::Stack::read<float>(L, 2);
            const auto result = client.ease(progress);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int render(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::TransitionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto frames = readScenesTransitionFrames(L, 2);
            client.render(frames);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::TransitionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static int getPlacement(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::TransitionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto image = haylen::lua::Stack::read<haylen::scenes::TransitionClient::Image>(L, 2);
            const auto progress = haylen::lua::Stack::read<float>(L, 3);
            const auto result = client.getPlacement(image, progress);
            pushScenesTransitionPlacement(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushScenesTransitionNeeds(lua_State* L, const haylen::scenes::TransitionClient::Needs& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.switchProgress);
        lua_setfield(L, -2, "switchProgress");
        haylen::lua::Stack::push(L, value.exitProgress);
        lua_setfield(L, -2, "exitProgress");
        haylen::lua::Stack::push(L, value.depth);
        lua_setfield(L, -2, "depth");
        haylen::lua::Stack::push(L, value.depthFormat);
        lua_setfield(L, -2, "depthFormat");
    }

    static void pushScenesTransitionPlacement(lua_State* L, const haylen::scenes::TransitionClient::Placement& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.visible);
        lua_setfield(L, -2, "visible");
        haylen::lua::Stack::push(L, value.area);
        lua_setfield(L, -2, "area");
        haylen::lua::Stack::push(L, value.shown);
        lua_setfield(L, -2, "shown");
        haylen::lua::Stack::push(L, value.opacity);
        lua_setfield(L, -2, "opacity");
    }

    [[nodiscard]] static haylen::scenes::TransitionClient::Frames readScenesTransitionFrames(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::scenes::TransitionClient::Frames result;
        haylen::lua::ContractValues::readField(L, table, "outgoing", [&] { result.outgoing = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "incoming", [&] { result.incoming = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "progress", [&] { result.progress = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::scenes
