// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9d66afb39962b1175c45d0e85154ab5ba1de24b56bdefd3525ea4ac88b108492`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/tweens/TweenTrackClient.hpp"

namespace haylen::lua::tweens {

// The client of the interface `haylen.tweens.TweenTrack` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The values that a tween writes on one target of a plugin, such as the fields of an object of its own, which `animateTrack` of `haylen.tweens.Tweens` plays with the timing, the easing and the callbacks of a tween. The service releases it once the tween ended.
class TweenTrackClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tweens.TweenTrack";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"begin", &begin},
            {"render", &render},
            {"isAlive", &isAlive},
            {"getDistance", &getDistance},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int begin(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenTrackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.begin();
            return 0;
        });
        // clang-format on
    }

    static int render(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenTrackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto progress = haylen::lua::Stack::read<float>(L, 2);
            const auto loops = haylen::lua::Stack::read<std::int32_t>(L, 3);
            client.render(progress, loops);
            return 0;
        });
        // clang-format on
    }

    static int isAlive(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenTrackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isAlive();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getDistance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenTrackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getDistance();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenTrackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::tweens
