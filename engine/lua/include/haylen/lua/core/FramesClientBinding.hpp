// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0dd429df63876c30440c0f461b24e832579d135ba280c9a99eee22de690e2beb`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/FramesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Frames` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The frames of the engine: the requests of frames of an app that redraws on change, the completeness of the frame that draws, and the markers of the frame, which any thread reads, such as the profiler of a GPU that names its captures by frame.
class FramesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Frames";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"requestFrame", &requestFrame},
            {"requestFrameAfter", &requestFrameAfter},
            {"markIncomplete", &markIncomplete},
            {"getMarker", &getMarker},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int requestFrame(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::FramesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto target = haylen::lua::ContractValues::readOwner(L, 2);
            client.requestFrame(target);
            return 0;
        });
        // clang-format on
    }

    static int requestFrameAfter(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::FramesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto target = haylen::lua::ContractValues::readOwner(L, 2);
            const auto seconds = haylen::lua::Stack::read<double>(L, 3);
            client.requestFrameAfter(target, seconds);
            return 0;
        });
        // clang-format on
    }

    static int markIncomplete(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::FramesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.markIncomplete();
            return 0;
        });
        // clang-format on
    }

    static int getMarker(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::FramesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getMarker();
            pushCoreFramesMarker(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCoreFramesMarker(lua_State* L, const haylen::core::FramesClient::Marker& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.frame);
        lua_setfield(L, -2, "frame");
        haylen::lua::ContractValues::pushName(L, value.stage);
        lua_setfield(L, -2, "stage");
        haylen::lua::Stack::push(L, value.drawn);
        lua_setfield(L, -2, "drawn");
    }
};

} // namespace haylen::lua::core
