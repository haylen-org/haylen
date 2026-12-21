// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6408c55ca3c2007b4c57ef521c6f7f41225b24b34c35a4a2e014cbddf90ab10a`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/SessionProvider.hpp"

namespace haylen::lua::xr {

// The provider of the interface `haylen.xr.Session` that a Lua table gives, calling the method of the table with the name of each function. A session of XR that a runtime opened, which reports its states through the callback that `open` took, on the frame thread. While the session runs, the platform plays the frames of the engine at the pace of the runtime, and in every frame the engine reads the frame of the runtime with `beginFrame` before the app updates, the views of that frame with `getView` and the places of its spaces with `locate`, all at the moment that the frame shows, and hands the frame back with `endFrame` once it drew. The one who opened it lets it go once with `release`, which ends the session without reporting anything more, and no call reaches it after that.
class ScriptedSession final : public haylen::xr::SessionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSession() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.xr.Session";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::xr::SessionClient::State getState() noexcept override {
        haylen::xr::SessionClient::State result{};
        try {
            // clang-format off
            runMethod("getState", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::xr::SessionClient::State>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::xr::SessionClient::Frame beginFrame() override {
        haylen::xr::SessionClient::Frame result{};
        // clang-format off
        runMethod("beginFrame", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readXrSessionFrame(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::xr::SessionClient::View getView(std::uint32_t index) override {
        haylen::xr::SessionClient::View result{};
        // clang-format off
        runMethod("getView", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = readXrSessionView(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::xr::SessionClient::Location locate(haylen::xr::SessionClient::Space space, haylen::xr::SessionClient::Space base) override {
        haylen::xr::SessionClient::Location result{};
        // clang-format off
        runMethod("locate", [&](lua_State* L) {
            haylen::lua::Stack::push(L, space);
            haylen::lua::Stack::push(L, base);
            callMethod(L, 2, 1);
            result = readXrSessionLocation(L, -1);
        });
        // clang-format on
        return result;
    }

    void endFrame() override {
        // clang-format off
        runMethod("endFrame", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint32_t getFrameRateCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getFrameRateCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] float getOfferedFrameRate(std::uint32_t index) override {
        float result{};
        // clang-format off
        runMethod("getOfferedFrameRate", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<float>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] float getFrameRate() noexcept override {
        float result{};
        try {
            // clang-format off
            runMethod("getFrameRate", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<float>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void requestFrameRate(float rate) override {
        // clang-format off
        runMethod("requestFrameRate", [&](lua_State* L) {
            haylen::lua::Stack::push(L, rate);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void close() noexcept override {
        try {
            // clang-format off
            runMethod("close", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void release() noexcept override {
        try {
            // clang-format off
            runMethod("release", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    [[nodiscard]] static haylen::xr::SessionClient::Frame readXrSessionFrame(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::Frame result;
        lua_getfield(L, table, "displayTime");
        if (!lua_isnil(L, -1)) {
            result.displayTime = haylen::lua::Stack::read<double>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "shouldRender");
        if (!lua_isnil(L, -1)) {
            result.shouldRender = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "viewCount");
        if (!lua_isnil(L, -1)) {
            result.viewCount = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::SessionClient::Location readXrSessionLocation(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::Location result;
        lua_getfield(L, table, "tracked");
        if (!lua_isnil(L, -1)) {
            result.tracked = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pose");
        if (!lua_isnil(L, -1)) {
            result.pose = readXrSessionPose(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::SessionClient::Pose readXrSessionPose(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::Pose result;
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "orientation");
        if (!lua_isnil(L, -1)) {
            result.orientation = haylen::lua::Stack::read<haylen::math::Quat>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::SessionClient::View readXrSessionView(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::View result;
        lua_getfield(L, table, "pose");
        if (!lua_isnil(L, -1)) {
            result.pose = readXrSessionPose(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fov");
        if (!lua_isnil(L, -1)) {
            result.fov = haylen::lua::Stack::read<haylen::math::Vec4>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "scale");
        if (!lua_isnil(L, -1)) {
            result.scale = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::xr
