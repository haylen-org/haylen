// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4b12f5dc9347cfaad11b74861f4fd886840cf383fb3a03ac6f565e2b3c56d5eb`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/SurfacesClient.hpp"
#include "haylen/ui/SurfacesProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.Surfaces` that a Lua table gives, calling the method of the table with the name of each function. The surfaces of the UI, each a render target or an output on another display where GUIs mount with a layout, a focus and an input of their own, such as the screen of a machine in a 3D world. The GUIs of a surface draw into its target in every frame, and whoever made it shows the target anywhere, such as in a material of 3D or a picture of 2D, and hands it the pointers that meet it there.
class ScriptedSurfacesProvider final : public haylen::ui::SurfacesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSurfacesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Surfaces";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"create", "createOnOutput", "reshape", "describe", "getInstance", "fromInstance", "getTarget", "setSharedTarget", "show", "hide", "focus", "setScreenCorners", "sendPointer", "release"});
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ui::SurfacesClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            pushUiSurfacesOptions(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle createOnOutput(HaylenOwner owner, std::uint32_t output, const haylen::ui::SurfacesClient::OutputOptions& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("createOnOutput", [&](lua_State* L) {
            haylen::lua::ContractValues::pushOwner(L, owner);
            haylen::lua::Stack::push(L, output);
            pushUiSurfacesOutputOptions(L, options);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void reshape(HaylenHandle surface, const haylen::ui::SurfacesClient::Options& options) override {
        // clang-format off
        runMethod("reshape", [&](lua_State* L) {
            haylen::lua::Stack::push(L, surface);
            pushUiSurfacesOptions(L, options);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::ui::SurfacesClient::Description describe(HaylenHandle surface) override {
        haylen::ui::SurfacesClient::Description result{};
        // clang-format off
        runMethod("describe", [&](lua_State* L) {
            haylen::lua::Stack::push(L, surface);
            callMethod(L, 1, 1);
            result = readUiSurfacesDescription(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle surface) override {
        HaylenInstance result{};
        // clang-format off
        runMethod("getInstance", [&](lua_State* L) {
            haylen::lua::Stack::push(L, surface);
            callMethod(L, 1, 1);
            result = haylen::lua::ContractValues::readInstance(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("fromInstance", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, instance);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle getTarget(HaylenHandle surface, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("getTarget", [&](lua_State* L) {
            haylen::lua::Stack::push(L, surface);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void setSharedTarget(HaylenHandle surface, HaylenHandle target) override {
        // clang-format off
        runMethod("setSharedTarget", [&](lua_State* L) {
            haylen::lua::Stack::push(L, surface);
            haylen::lua::Stack::push(L, target);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void show(HaylenHandle surface) override {
        // clang-format off
        runMethod("show", [&](lua_State* L) {
            haylen::lua::Stack::push(L, surface);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void hide(HaylenHandle surface) override {
        // clang-format off
        runMethod("hide", [&](lua_State* L) {
            haylen::lua::Stack::push(L, surface);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void focus(HaylenHandle surface) override {
        // clang-format off
        runMethod("focus", [&](lua_State* L) {
            haylen::lua::Stack::push(L, surface);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setScreenCorners(HaylenHandle surface, std::span<const HaylenVec2> corners) override {
        // clang-format off
        runMethod("setScreenCorners", [&](lua_State* L) {
            haylen::lua::Stack::push(L, surface);
            pushVec2List(L, corners);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool sendPointer(HaylenHandle surface, const haylen::ui::LayerClient::Pointer& pointer) override {
        bool result{};
        // clang-format off
        runMethod("sendPointer", [&](lua_State* L) {
            haylen::lua::Stack::push(L, surface);
            pushUiLayerPointer(L, pointer);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle surface) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, surface);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushPlatformEventQueuePen(lua_State* L, const haylen::platform::EventQueueClient::Pen& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.pressure);
        lua_setfield(L, -2, "pressure");
        haylen::lua::Stack::push(L, value.tilt);
        lua_setfield(L, -2, "tilt");
        haylen::lua::Stack::push(L, value.rotation);
        lua_setfield(L, -2, "rotation");
    }

    static void pushUiLayerPointer(lua_State* L, const haylen::ui::LayerClient::Pointer& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.phase);
        lua_setfield(L, -2, "phase");
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.device);
        lua_setfield(L, -2, "device");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.scroll);
        lua_setfield(L, -2, "scroll");
        haylen::lua::Stack::push(L, value.hovering);
        lua_setfield(L, -2, "hovering");
        pushPlatformEventQueuePen(L, value.pen);
        lua_setfield(L, -2, "pen");
    }

    static void pushUiSurfacesInsets(lua_State* L, const haylen::ui::SurfacesClient::Insets& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.left);
        lua_setfield(L, -2, "left");
        haylen::lua::Stack::push(L, value.top);
        lua_setfield(L, -2, "top");
        haylen::lua::Stack::push(L, value.right);
        lua_setfield(L, -2, "right");
        haylen::lua::Stack::push(L, value.bottom);
        lua_setfield(L, -2, "bottom");
    }

    static void pushUiSurfacesOptions(lua_State* L, const haylen::ui::SurfacesClient::Options& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.pixelDensity);
        lua_setfield(L, -2, "pixelDensity");
        pushUiSurfacesInsets(L, value.safeInsets);
        lua_setfield(L, -2, "safeInsets");
        haylen::lua::Stack::push(L, value.clearColor);
        lua_setfield(L, -2, "clearColor");
        haylen::lua::Stack::push(L, value.mipmaps);
        lua_setfield(L, -2, "mipmaps");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.decorative);
        lua_setfield(L, -2, "decorative");
    }

    static void pushUiSurfacesOutputOptions(lua_State* L, const haylen::ui::SurfacesClient::OutputOptions& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.decorative);
        lua_setfield(L, -2, "decorative");
    }

    static void pushVec2List(lua_State* L, std::span<const HaylenVec2> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::ui::SurfacesClient::Description readUiSurfacesDescription(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::SurfacesClient::Description result;
        haylen::lua::ContractValues::readField(L, table, "size", [&] { result.size = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pixelDensity", [&] { result.pixelDensity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "safeArea", [&] { result.safeArea = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "focused", [&] { result.focused = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "visible", [&] { result.visible = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ui
