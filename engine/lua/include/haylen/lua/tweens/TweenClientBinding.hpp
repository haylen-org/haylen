// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c8906026c3c8085351b0500d86f68ea2ba0f8a064702d4589db60cda40b03f63`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/tweens/TweenClient.hpp"

namespace haylen::lua::tweens {

// The client of the interface `haylen.tweens.Tween` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A tween that its maker built whole and that a service of tweens plays, such as a tween of scripts with its tracks, its timeline and its callbacks. The service decides when it advances by its time source, its process mode, the time scale of its tag and the reduced motion of the system.
class TweenClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tweens.Tween";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 14> methods{{
            {"getTag", &getTag},
            {"getProcessMode", &getProcessMode},
            {"getTimeSource", &getTimeSource},
            {"getMotionReduction", &getMotionReduction},
            {"isPlaying", &isPlaying},
            {"isAlive", &isAlive},
            {"isOwnerEnded", &isOwnerEnded},
            {"advance", &advance},
            {"complete", &complete},
            {"cancel", &cancel},
            {"pause", &pause},
            {"resume", &resume},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getTag(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getTag();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getProcessMode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getProcessMode();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getTimeSource(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getTimeSource();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getMotionReduction(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getMotionReduction();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isPlaying(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isPlaying();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isAlive(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isAlive();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isOwnerEnded(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isOwnerEnded();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int advance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto seconds = haylen::lua::Stack::read<float>(L, 2);
            client.advance(seconds);
            return 0;
        });
        // clang-format on
    }

    static int complete(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto withCallbacks = haylen::lua::Stack::read<bool>(L, 2);
            client.complete(withCallbacks);
            return 0;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.cancel();
            return 0;
        });
        // clang-format on
    }

    static int pause(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.pause();
            return 0;
        });
        // clang-format on
    }

    static int resume(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.resume();
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::TweenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::tweens
