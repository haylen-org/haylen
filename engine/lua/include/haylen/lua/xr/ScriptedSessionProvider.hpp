// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `423276b5470bc1d21cdc9cbbed645471154029a2da4fa648a760e680eb1dcf2c`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/SessionProvider.hpp"

namespace haylen::lua::xr {

// The provider of the interface `haylen.xr.Session` that a Lua table gives, calling the method of the table with the name of each function. A session of XR that a runtime opened, which reports its states through the callback that `open` took, on the frame thread. While the session runs, the platform plays the frames of the engine at the pace of the runtime, and in every frame the engine reads the frame of the runtime with `beginFrame` before the app updates, the views of that frame with `getView` and the places of its spaces with `locate`, all at the moment that the frame shows, and hands the frame back with `endFrame` once it drew. The one who opened it lets it go once with `release`, which ends the session without reporting anything more, and no call reaches it after that.
class ScriptedSessionProvider final : public haylen::xr::SessionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSessionProvider() noexcept : ScriptedProvider(kName) {}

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

    [[nodiscard]] haylen::xr::SessionClient::Target getTarget(std::uint32_t index) override {
        haylen::xr::SessionClient::Target result{};
        // clang-format off
        runMethod("getTarget", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = readXrSessionTarget(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint64_t addLayer(const haylen::xr::SessionClient::LayerShape& shape) override {
        std::uint64_t result{};
        // clang-format off
        runMethod("addLayer", [&](lua_State* L) {
            pushXrSessionLayerShape(L, shape);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void updateLayer(std::uint64_t layer, const haylen::xr::SessionClient::LayerShape& shape) override {
        // clang-format off
        runMethod("updateLayer", [&](lua_State* L) {
            haylen::lua::Stack::push(L, layer);
            pushXrSessionLayerShape(L, shape);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::xr::SessionClient::Target getLayerTarget(std::uint64_t layer, std::uint32_t face) override {
        haylen::xr::SessionClient::Target result{};
        // clang-format off
        runMethod("getLayerTarget", [&](lua_State* L) {
            haylen::lua::Stack::push(L, layer);
            haylen::lua::Stack::push(L, face);
            callMethod(L, 2, 1);
            result = readXrSessionTarget(L, -1);
        });
        // clang-format on
        return result;
    }

    void removeLayer(std::uint64_t layer) override {
        // clang-format off
        runMethod("removeLayer", [&](lua_State* L) {
            haylen::lua::Stack::push(L, layer);
            callMethod(L, 1, 0);
        });
        // clang-format on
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

    [[nodiscard]] std::uint32_t getBoundsCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getBoundsCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::math::Vec2 getBoundsPoint(std::uint32_t index) override {
        haylen::math::Vec2 result{};
        // clang-format off
        runMethod("getBoundsPoint", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t getInputCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getInputCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::xr::SessionClient::InputSource getInputSource(std::uint32_t index) override {
        haylen::xr::SessionClient::InputSource result{};
        // clang-format off
        runMethod("getInputSource", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = readXrSessionInputSource(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view getInputProfile(std::uint32_t index) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getInputProfile", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    void pulse(std::uint64_t input, float strength, float seconds) override {
        // clang-format off
        runMethod("pulse", [&](lua_State* L) {
            haylen::lua::Stack::push(L, input);
            haylen::lua::Stack::push(L, strength);
            haylen::lua::Stack::push(L, seconds);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void requestModels(std::span<const HaylenString> extensions) override {
        // clang-format off
        runMethod("requestModels", [&](lua_State* L) {
            pushStringList(L, extensions);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint32_t getModelCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getModelCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::xr::SessionClient::Model getModel(std::uint32_t index) override {
        haylen::xr::SessionClient::Model result{};
        // clang-format off
        runMethod("getModel", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = readXrSessionModel(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::span<const std::byte> getModelData(std::uint64_t model) override {
        results.clear();
        std::span<const std::byte> result{};
        // clang-format off
        runMethod("getModelData", [&](lua_State* L) {
            haylen::lua::Stack::push(L, model);
            callMethod(L, 1, 1);
            result = haylen::lua::ContractValues::readBytes(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view getModelNodeName(std::uint64_t model, std::uint32_t node) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getModelNodeName", [&](lua_State* L) {
            haylen::lua::Stack::push(L, model);
            haylen::lua::Stack::push(L, node);
            callMethod(L, 2, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::xr::SessionClient::ModelNode getModelNode(std::uint64_t model, std::uint32_t node) override {
        haylen::xr::SessionClient::ModelNode result{};
        // clang-format off
        runMethod("getModelNode", [&](lua_State* L) {
            haylen::lua::Stack::push(L, model);
            haylen::lua::Stack::push(L, node);
            callMethod(L, 2, 1);
            result = readXrSessionModelNode(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t getActionCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getActionCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::string_view getActionName(std::uint32_t index) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getActionName", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::xr::SessionClient::ActionState getActionState(std::uint32_t index) override {
        haylen::xr::SessionClient::ActionState result{};
        // clang-format off
        runMethod("getActionState", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = readXrSessionActionState(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t getFeatureCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getFeatureCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::string_view getFeature(std::uint32_t index) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getFeature", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t getBlendModeCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getBlendModeCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::xr::SessionClient::BlendMode getOfferedBlendMode(std::uint32_t index) override {
        haylen::xr::SessionClient::BlendMode result{};
        // clang-format off
        runMethod("getOfferedBlendMode", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<haylen::xr::SessionClient::BlendMode>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::xr::SessionClient::BlendMode getBlendMode() noexcept override {
        haylen::xr::SessionClient::BlendMode result{};
        try {
            // clang-format off
            runMethod("getBlendMode", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::xr::SessionClient::BlendMode>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setBlendMode(haylen::xr::SessionClient::BlendMode mode) override {
        // clang-format off
        runMethod("setBlendMode", [&](lua_State* L) {
            haylen::lua::Stack::push(L, mode);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint64_t addAnchor(const haylen::xr::SessionClient::Pose& pose) override {
        std::uint64_t result{};
        // clang-format off
        runMethod("addAnchor", [&](lua_State* L) {
            pushXrSessionPose(L, pose);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void removeAnchor(std::uint64_t anchor) override {
        // clang-format off
        runMethod("removeAnchor", [&](lua_State* L) {
            haylen::lua::Stack::push(L, anchor);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint64_t addHitTest(const haylen::xr::SessionClient::HitTest& test) override {
        std::uint64_t result{};
        // clang-format off
        runMethod("addHitTest", [&](lua_State* L) {
            pushXrSessionHitTest(L, test);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void removeHitTest(std::uint64_t test) override {
        // clang-format off
        runMethod("removeHitTest", [&](lua_State* L) {
            haylen::lua::Stack::push(L, test);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::uint64_t getNative(std::string_view name) override {
        std::uint64_t result{};
        // clang-format off
        runMethod("getNative", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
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

    void requestViewScale(float scale) override {
        // clang-format off
        runMethod("requestViewScale", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scale);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] float getFoveation() noexcept override {
        float result{};
        try {
            // clang-format off
            runMethod("getFoveation", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<float>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setFoveation(float level) override {
        // clang-format off
        runMethod("setFoveation", [&](lua_State* L) {
            haylen::lua::Stack::push(L, level);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setDepthRange(float nearPlane, float farPlane) noexcept override {
        try {
            // clang-format off
            runMethod("setDepthRange", [&](lua_State* L) {
                haylen::lua::Stack::push(L, nearPlane);
                haylen::lua::Stack::push(L, farPlane);
                callMethod(L, 2, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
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
    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushXrSessionHitTest(lua_State* L, const haylen::xr::SessionClient::HitTest& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.space);
        lua_setfield(L, -2, "space");
        haylen::lua::Stack::push(L, value.origin);
        lua_setfield(L, -2, "origin");
        haylen::lua::Stack::push(L, value.direction);
        lua_setfield(L, -2, "direction");
        haylen::lua::Stack::push(L, value.kinds);
        lua_setfield(L, -2, "kinds");
    }

    static void pushXrSessionLayerShape(lua_State* L, const haylen::xr::SessionClient::LayerShape& value) {
        lua_createtable(L, 0, 14);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.layout);
        lua_setfield(L, -2, "layout");
        haylen::lua::Stack::push(L, value.space);
        lua_setfield(L, -2, "space");
        pushXrSessionPose(L, value.pose);
        lua_setfield(L, -2, "pose");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.radius);
        lua_setfield(L, -2, "radius");
        haylen::lua::Stack::push(L, value.centralAngle);
        lua_setfield(L, -2, "centralAngle");
        haylen::lua::Stack::push(L, value.aspectRatio);
        lua_setfield(L, -2, "aspectRatio");
        haylen::lua::Stack::push(L, value.centralHorizontalAngle);
        lua_setfield(L, -2, "centralHorizontalAngle");
        haylen::lua::Stack::push(L, value.upperVerticalAngle);
        lua_setfield(L, -2, "upperVerticalAngle");
        haylen::lua::Stack::push(L, value.lowerVerticalAngle);
        lua_setfield(L, -2, "lowerVerticalAngle");
        haylen::lua::Stack::push(L, value.pixelWidth);
        lua_setfield(L, -2, "pixelWidth");
        haylen::lua::Stack::push(L, value.pixelHeight);
        lua_setfield(L, -2, "pixelHeight");
    }

    static void pushXrSessionPose(lua_State* L, const haylen::xr::SessionClient::Pose& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.orientation);
        lua_setfield(L, -2, "orientation");
    }

    [[nodiscard]] static haylen::xr::SessionClient::ActionState readXrSessionActionState(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::ActionState result;
        lua_getfield(L, table, "value");
        if (!lua_isnil(L, -1)) {
            result.value = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "vector");
        if (!lua_isnil(L, -1)) {
            result.vector = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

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

    [[nodiscard]] static haylen::xr::SessionClient::InputSource readXrSessionInputSource(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::InputSource result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "handedness");
        if (!lua_isnil(L, -1)) {
            result.handedness = haylen::lua::Stack::read<haylen::xr::SessionClient::Handedness>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "targetRayMode");
        if (!lua_isnil(L, -1)) {
            result.targetRayMode = haylen::lua::Stack::read<haylen::xr::SessionClient::TargetRayMode>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "hand");
        if (!lua_isnil(L, -1)) {
            result.hand = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "aim");
        if (!lua_isnil(L, -1)) {
            result.aim = readXrSessionLocation(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "hasGrip");
        if (!lua_isnil(L, -1)) {
            result.hasGrip = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "grip");
        if (!lua_isnil(L, -1)) {
            result.grip = readXrSessionLocation(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "trigger");
        if (!lua_isnil(L, -1)) {
            result.trigger = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "squeeze");
        if (!lua_isnil(L, -1)) {
            result.squeeze = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "thumbstick");
        if (!lua_isnil(L, -1)) {
            result.thumbstick = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "touchpad");
        if (!lua_isnil(L, -1)) {
            result.touchpad = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "buttons");
        if (!lua_isnil(L, -1)) {
            result.buttons = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "touches");
        if (!lua_isnil(L, -1)) {
            result.touches = haylen::lua::Stack::read<std::uint32_t>(L, -1);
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

    [[nodiscard]] static haylen::xr::SessionClient::Model readXrSessionModel(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::Model result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "handedness");
        if (!lua_isnil(L, -1)) {
            result.handedness = haylen::lua::Stack::read<haylen::xr::SessionClient::Handedness>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "location");
        if (!lua_isnil(L, -1)) {
            result.location = readXrSessionLocation(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "nodeCount");
        if (!lua_isnil(L, -1)) {
            result.nodeCount = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::SessionClient::ModelNode readXrSessionModelNode(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::ModelNode result;
        lua_getfield(L, table, "visible");
        if (!lua_isnil(L, -1)) {
            result.visible = haylen::lua::Stack::read<bool>(L, -1);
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

    [[nodiscard]] static haylen::xr::SessionClient::Target readXrSessionTarget(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::Target result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::xr::SessionClient::TargetKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "api");
        if (!lua_isnil(L, -1)) {
            result.api = haylen::lua::Stack::read<haylen::gpu::Api>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "color");
        if (!lua_isnil(L, -1)) {
            result.color = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "depth");
        if (!lua_isnil(L, -1)) {
            result.depth = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "colorFormat");
        if (!lua_isnil(L, -1)) {
            result.colorFormat = haylen::lua::Stack::read<haylen::xr::SessionClient::ColorFormat>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "depthFormat");
        if (!lua_isnil(L, -1)) {
            result.depthFormat = haylen::lua::Stack::read<haylen::xr::SessionClient::DepthFormat>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "layer");
        if (!lua_isnil(L, -1)) {
            result.layer = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "layers");
        if (!lua_isnil(L, -1)) {
            result.layers = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "viewport");
        if (!lua_isnil(L, -1)) {
            result.viewport = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "foveation");
        if (!lua_isnil(L, -1)) {
            result.foveation = haylen::lua::Stack::read<std::uint64_t>(L, -1);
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

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::xr
