// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `82c2f53d3b794fe9b1f02a79421440d658c4ac159af433ca40456895948f7240`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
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
        static constexpr std::array<luaL_Reg, 47> methods{{
            {"getState", &getState}, {"beginFrame", &beginFrame}, {"getView", &getView}, {"getTarget", &getTarget}, {"addLayer", &addLayer}, {"updateLayer", &updateLayer}, {"getLayerTarget", &getLayerTarget}, {"removeLayer", &removeLayer}, {"locate", &locate}, {"getBoundsCount", &getBoundsCount}, {"getBoundsPoint", &getBoundsPoint}, {"getInputCount", &getInputCount}, {"getInputSource", &getInputSource}, {"getInputProfile", &getInputProfile}, {"pulse", &pulse}, {"requestModels", &requestModels}, {"getModelCount", &getModelCount}, {"getModel", &getModel}, {"getModelData", &getModelData}, {"getModelNodeName", &getModelNodeName}, {"getModelNode", &getModelNode}, {"getActionCount", &getActionCount}, {"getActionName", &getActionName}, {"getActionState", &getActionState}, {"getFeatureCount", &getFeatureCount}, {"getFeature", &getFeature}, {"getBlendModeCount", &getBlendModeCount}, {"getOfferedBlendMode", &getOfferedBlendMode}, {"getBlendMode", &getBlendMode}, {"setBlendMode", &setBlendMode}, {"addAnchor", &addAnchor}, {"removeAnchor", &removeAnchor}, {"addHitTest", &addHitTest}, {"removeHitTest", &removeHitTest}, {"getNative", &getNative}, {"endFrame", &endFrame}, {"getFrameRateCount", &getFrameRateCount}, {"getOfferedFrameRate", &getOfferedFrameRate}, {"getFrameRate", &getFrameRate}, {"requestFrameRate", &requestFrameRate}, {"requestViewScale", &requestViewScale}, {"getFoveation", &getFoveation}, {"setFoveation", &setFoveation}, {"setDepthRange", &setDepthRange}, {"close", &close}, {"release", &release}, {nullptr, nullptr},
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

    static int addLayer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto shape = readXrSessionLayerShape(L, 2);
            const auto result = client.addLayer(shape);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int updateLayer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto layer = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto shape = readXrSessionLayerShape(L, 3);
            client.updateLayer(layer, shape);
            return 0;
        });
        // clang-format on
    }

    static int getLayerTarget(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto layer = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto face = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto result = client.getLayerTarget(layer, face);
            pushXrSessionTarget(L, result);
            return 1;
        });
        // clang-format on
    }

    static int removeLayer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto layer = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.removeLayer(layer);
            return 0;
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

    static int getBoundsCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getBoundsCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getBoundsPoint(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getBoundsPoint(index);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getInputCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getInputCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getInputSource(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getInputSource(index);
            pushXrSessionInputSource(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getInputProfile(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getInputProfile(index);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int pulse(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto input = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto strength = haylen::lua::Stack::read<float>(L, 3);
            const auto seconds = haylen::lua::Stack::read<float>(L, 4);
            client.pulse(input, strength, seconds);
            return 0;
        });
        // clang-format on
    }

    static int requestModels(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto extensions = readStringList(L, 2, storage);
            client.requestModels(extensions);
            return 0;
        });
        // clang-format on
    }

    static int getModelCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getModelCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getModel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getModel(index);
            pushXrSessionModel(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getModelData(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto model = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto result = client.getModelData(model);
            haylen::lua::ContractValues::pushBytes(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getModelNodeName(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto model = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto node = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto result = client.getModelNodeName(model, node);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getModelNode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto model = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto node = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto result = client.getModelNode(model, node);
            pushXrSessionModelNode(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getActionCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getActionCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getActionName(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getActionName(index);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getActionState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getActionState(index);
            pushXrSessionActionState(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getFeatureCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFeatureCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getFeature(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getFeature(index);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getBlendModeCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getBlendModeCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getOfferedBlendMode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getOfferedBlendMode(index);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getBlendMode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getBlendMode();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setBlendMode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto mode = haylen::lua::Stack::read<haylen::xr::SessionClient::BlendMode>(L, 2);
            client.setBlendMode(mode);
            return 0;
        });
        // clang-format on
    }

    static int addAnchor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto pose = readXrSessionPose(L, 2);
            const auto result = client.addAnchor(pose);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int removeAnchor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto anchor = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.removeAnchor(anchor);
            return 0;
        });
        // clang-format on
    }

    static int addHitTest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto test = readXrSessionHitTest(L, 2);
            const auto result = client.addHitTest(test);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int removeHitTest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto test = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.removeHitTest(test);
            return 0;
        });
        // clang-format on
    }

    static int getNative(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getNative(name);
            haylen::lua::Stack::push(L, result);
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

    static int setDepthRange(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto nearPlane = haylen::lua::Stack::read<float>(L, 2);
            const auto farPlane = haylen::lua::Stack::read<float>(L, 3);
            client.setDepthRange(nearPlane, farPlane);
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

    static void pushXrSessionActionState(lua_State* L, const haylen::xr::SessionClient::ActionState& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.value);
        lua_setfield(L, -2, "value");
        haylen::lua::Stack::push(L, value.vector);
        lua_setfield(L, -2, "vector");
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

    static void pushXrSessionInputSource(lua_State* L, const haylen::xr::SessionClient::InputSource& value) {
        lua_createtable(L, 0, 13);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.handedness);
        lua_setfield(L, -2, "handedness");
        haylen::lua::Stack::push(L, value.targetRayMode);
        lua_setfield(L, -2, "targetRayMode");
        haylen::lua::Stack::push(L, value.hand);
        lua_setfield(L, -2, "hand");
        pushXrSessionLocation(L, value.aim);
        lua_setfield(L, -2, "aim");
        haylen::lua::Stack::push(L, value.hasGrip);
        lua_setfield(L, -2, "hasGrip");
        pushXrSessionLocation(L, value.grip);
        lua_setfield(L, -2, "grip");
        haylen::lua::Stack::push(L, value.trigger);
        lua_setfield(L, -2, "trigger");
        haylen::lua::Stack::push(L, value.squeeze);
        lua_setfield(L, -2, "squeeze");
        haylen::lua::Stack::push(L, value.thumbstick);
        lua_setfield(L, -2, "thumbstick");
        haylen::lua::Stack::push(L, value.touchpad);
        lua_setfield(L, -2, "touchpad");
        haylen::lua::Stack::push(L, value.buttons);
        lua_setfield(L, -2, "buttons");
        haylen::lua::Stack::push(L, value.touches);
        lua_setfield(L, -2, "touches");
    }

    static void pushXrSessionLocation(lua_State* L, const haylen::xr::SessionClient::Location& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.tracked);
        lua_setfield(L, -2, "tracked");
        pushXrSessionPose(L, value.pose);
        lua_setfield(L, -2, "pose");
    }

    static void pushXrSessionModel(lua_State* L, const haylen::xr::SessionClient::Model& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.handedness);
        lua_setfield(L, -2, "handedness");
        pushXrSessionLocation(L, value.location);
        lua_setfield(L, -2, "location");
        haylen::lua::Stack::push(L, value.nodeCount);
        lua_setfield(L, -2, "nodeCount");
    }

    static void pushXrSessionModelNode(lua_State* L, const haylen::xr::SessionClient::ModelNode& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.visible);
        lua_setfield(L, -2, "visible");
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
        lua_createtable(L, 0, 12);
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
        haylen::lua::Stack::push(L, value.foveation);
        lua_setfield(L, -2, "foveation");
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

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)));
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::xr::SessionClient::HitTest readXrSessionHitTest(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::HitTest result;
        lua_getfield(L, table, "space");
        if (!lua_isnil(L, -1)) {
            result.space = haylen::lua::Stack::read<haylen::xr::SessionClient::Space>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "origin");
        if (!lua_isnil(L, -1)) {
            result.origin = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "direction");
        if (!lua_isnil(L, -1)) {
            result.direction = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "kinds");
        if (!lua_isnil(L, -1)) {
            result.kinds = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::SessionClient::LayerShape readXrSessionLayerShape(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::LayerShape result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::xr::SessionClient::LayerKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "layout");
        if (!lua_isnil(L, -1)) {
            result.layout = haylen::lua::Stack::read<haylen::xr::SessionClient::LayerLayout>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "space");
        if (!lua_isnil(L, -1)) {
            result.space = haylen::lua::Stack::read<haylen::xr::SessionClient::Space>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pose");
        if (!lua_isnil(L, -1)) {
            result.pose = readXrSessionPose(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "radius");
        if (!lua_isnil(L, -1)) {
            result.radius = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "centralAngle");
        if (!lua_isnil(L, -1)) {
            result.centralAngle = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "aspectRatio");
        if (!lua_isnil(L, -1)) {
            result.aspectRatio = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "centralHorizontalAngle");
        if (!lua_isnil(L, -1)) {
            result.centralHorizontalAngle = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "upperVerticalAngle");
        if (!lua_isnil(L, -1)) {
            result.upperVerticalAngle = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "lowerVerticalAngle");
        if (!lua_isnil(L, -1)) {
            result.lowerVerticalAngle = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pixelWidth");
        if (!lua_isnil(L, -1)) {
            result.pixelWidth = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pixelHeight");
        if (!lua_isnil(L, -1)) {
            result.pixelHeight = haylen::lua::Stack::read<std::uint32_t>(L, -1);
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
};

} // namespace haylen::lua::xr
