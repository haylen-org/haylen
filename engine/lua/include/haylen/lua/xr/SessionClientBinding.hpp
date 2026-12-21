// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8ea79ddfe36a4fede56ad970019fbc30a8fc25be88f93a5746e51cc4b88a64bf`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::lua::xr {

// The client of the interface `haylen.xr.Session` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A session of XR that a runtime opened, which reports its states through the callback that `open` took, on the frame thread. While the session runs, the platform plays the frames of the engine at the pace of the runtime, and in every frame the engine reads the frame of the runtime with `beginFrame` before the app updates, the views of that frame with `getView` and the places of its spaces with `locate`, all at the moment that the frame shows, and hands the frame back with `endFrame` once it drew. The one who opened it lets it go once with `release`, which ends the session without reporting anything more, and no call reaches it after that.
class SessionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.xr.Session";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 16> methods{{
            {"getState", &getState},
            {"beginFrame", &beginFrame},
            {"getView", &getView},
            {"getTarget", &getTarget},
            {"locate", &locate},
            {"endFrame", &endFrame},
            {"getFrameRateCount", &getFrameRateCount},
            {"getOfferedFrameRate", &getOfferedFrameRate},
            {"getFrameRate", &getFrameRate},
            {"requestFrameRate", &requestFrameRate},
            {"requestViewScale", &requestViewScale},
            {"getFoveation", &getFoveation},
            {"setFoveation", &setFoveation},
            {"close", &close},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getState();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int beginFrame(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.beginFrame();
            pushXrSessionFrame(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getView(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getView(index);
            pushXrSessionView(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getTarget(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getTarget(index);
            pushXrSessionTarget(L, result);
            return 1;
        });
        // clang-format on
    }

    static int locate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto space = haylen::lua::Stack::read<haylen::xr::SessionClient::Space>(L, 2);
            const auto base = haylen::lua::Stack::read<haylen::xr::SessionClient::Space>(L, 3);
            const auto result = client.locate(space, base);
            pushXrSessionLocation(L, result);
            return 1;
        });
        // clang-format on
    }

    static int endFrame(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.endFrame();
            return 0;
        });
        // clang-format on
    }

    static int getFrameRateCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFrameRateCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getOfferedFrameRate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getOfferedFrameRate(index);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getFrameRate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFrameRate();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int requestFrameRate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto rate = haylen::lua::Stack::read<float>(L, 2);
            client.requestFrameRate(rate);
            return 0;
        });
        // clang-format on
    }

    static int requestViewScale(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scale = haylen::lua::Stack::read<float>(L, 2);
            client.requestViewScale(scale);
            return 0;
        });
        // clang-format on
    }

    static int getFoveation(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFoveation();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setFoveation(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto level = haylen::lua::Stack::read<float>(L, 2);
            client.setFoveation(level);
            return 0;
        });
        // clang-format on
    }

    static int close(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.close();
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            return 0;
        });
        // clang-format on
    }

    static void pushXrSessionFrame(lua_State* L, const haylen::xr::SessionClient::Frame& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.displayTime);
        lua_setfield(L, -2, "displayTime");
        haylen::lua::Stack::push(L, value.shouldRender);
        lua_setfield(L, -2, "shouldRender");
        haylen::lua::Stack::push(L, value.viewCount);
        lua_setfield(L, -2, "viewCount");
    }

    static void pushXrSessionLocation(lua_State* L, const haylen::xr::SessionClient::Location& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.tracked);
        lua_setfield(L, -2, "tracked");
        pushXrSessionPose(L, value.pose);
        lua_setfield(L, -2, "pose");
    }

    static void pushXrSessionPose(lua_State* L, const haylen::xr::SessionClient::Pose& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.orientation);
        lua_setfield(L, -2, "orientation");
    }

    static void pushXrSessionTarget(lua_State* L, const haylen::xr::SessionClient::Target& value) {
        lua_createtable(L, 0, 11);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.api);
        lua_setfield(L, -2, "api");
        haylen::lua::Stack::push(L, value.color);
        lua_setfield(L, -2, "color");
        haylen::lua::Stack::push(L, value.depth);
        lua_setfield(L, -2, "depth");
        haylen::lua::Stack::push(L, value.colorFormat);
        lua_setfield(L, -2, "colorFormat");
        haylen::lua::Stack::push(L, value.depthFormat);
        lua_setfield(L, -2, "depthFormat");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.layer);
        lua_setfield(L, -2, "layer");
        haylen::lua::Stack::push(L, value.layers);
        lua_setfield(L, -2, "layers");
        haylen::lua::Stack::push(L, value.viewport);
        lua_setfield(L, -2, "viewport");
    }

    static void pushXrSessionView(lua_State* L, const haylen::xr::SessionClient::View& value) {
        lua_createtable(L, 0, 5);
        pushXrSessionPose(L, value.pose);
        lua_setfield(L, -2, "pose");
        haylen::lua::Stack::push(L, value.fov);
        lua_setfield(L, -2, "fov");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.scale);
        lua_setfield(L, -2, "scale");
    }
};

} // namespace haylen::lua::xr
