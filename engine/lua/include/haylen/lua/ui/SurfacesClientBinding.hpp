// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `926fcefb88a54eeed773e7e1ca12327eaf478fdc928d866b6c96149f90547aea`.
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
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/platform/PointerDevice.hpp"
#include "haylen/platform/PointerPhase.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/SurfacesClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.Surfaces` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The surfaces of the UI, each a render target or an output on another display where GUIs mount with a layout, a focus and an input of their own, such as the screen of a machine in a 3D world. The GUIs of a surface draw into its target in every frame, and whoever made it shows the target anywhere, such as in a material of 3D or a picture of 2D, and hands it the pointers that meet it there.
class SurfacesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Surfaces";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 15> methods{{
            {"create", &create},
            {"createOnOutput", &createOnOutput},
            {"reshape", &reshape},
            {"describe", &describe},
            {"getInstance", &getInstance},
            {"fromInstance", &fromInstance},
            {"getTarget", &getTarget},
            {"setSharedTarget", &setSharedTarget},
            {"show", &show},
            {"hide", &hide},
            {"focus", &focus},
            {"setScreenCorners", &setScreenCorners},
            {"sendPointer", &sendPointer},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto options = readUiSurfacesOptions(L, 3, storage);
            const auto result = client.create(owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int createOnOutput(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto output = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto options = readUiSurfacesOutputOptions(L, 4, storage);
            const auto result = client.createOnOutput(owner, output, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int reshape(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto surface = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto options = readUiSurfacesOptions(L, 3, storage);
            client.reshape(surface, options);
            return 0;
        });
        // clang-format on
    }

    static int describe(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto surface = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.describe(surface);
            pushUiSurfacesDescription(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getInstance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto surface = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getInstance(surface);
            haylen::lua::ContractValues::pushInstance(L, result);
            return 1;
        });
        // clang-format on
    }

    static int fromInstance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto instance = haylen::lua::ContractValues::readInstance(L, 2);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.fromInstance(instance, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getTarget(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto surface = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.getTarget(surface, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setSharedTarget(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto surface = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto target = haylen::lua::Stack::read<HaylenHandle>(L, 3);
            client.setSharedTarget(surface, target);
            return 0;
        });
        // clang-format on
    }

    static int show(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto surface = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.show(surface);
            return 0;
        });
        // clang-format on
    }

    static int hide(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto surface = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.hide(surface);
            return 0;
        });
        // clang-format on
    }

    static int focus(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto surface = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.focus(surface);
            return 0;
        });
        // clang-format on
    }

    static int setScreenCorners(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto surface = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto corners = readVec2List(L, 3, storage);
            client.setScreenCorners(surface, corners);
            return 0;
        });
        // clang-format on
    }

    static int sendPointer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto surface = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto pointer = readUiLayerPointer(L, 3);
            const auto result = client.sendPointer(surface, pointer);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::SurfacesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto surface = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(surface);
            return 0;
        });
        // clang-format on
    }

    static void pushUiSurfacesDescription(lua_State* L, const haylen::ui::SurfacesClient::Description& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        haylen::lua::Stack::push(L, value.pixelDensity);
        lua_setfield(L, -2, "pixelDensity");
        haylen::lua::Stack::push(L, value.safeArea);
        lua_setfield(L, -2, "safeArea");
        haylen::lua::Stack::push(L, value.focused);
        lua_setfield(L, -2, "focused");
        haylen::lua::Stack::push(L, value.visible);
        lua_setfield(L, -2, "visible");
    }

    [[nodiscard]] static haylen::platform::EventQueueClient::Pen readPlatformEventQueuePen(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::EventQueueClient::Pen result;
        haylen::lua::ContractValues::readField(L, table, "pressure", [&] { result.pressure = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "tilt", [&] { result.tilt = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rotation", [&] { result.rotation = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::LayerClient::Pointer readUiLayerPointer(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LayerClient::Pointer result;
        haylen::lua::ContractValues::readField(L, table, "phase", [&] { result.phase = haylen::lua::Stack::read<haylen::platform::PointerPhase>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "device", [&] { result.device = haylen::lua::Stack::read<haylen::platform::PointerDevice>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "scroll", [&] { result.scroll = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hovering", [&] { result.hovering = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pen", [&] { result.pen = readPlatformEventQueuePen(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::SurfacesClient::Insets readUiSurfacesInsets(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::SurfacesClient::Insets result;
        haylen::lua::ContractValues::readField(L, table, "left", [&] { result.left = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "top", [&] { result.top = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "right", [&] { result.right = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bottom", [&] { result.bottom = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::SurfacesClient::Options readUiSurfacesOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::SurfacesClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pixelDensity", [&] { result.pixelDensity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "safeInsets", [&] { result.safeInsets = readUiSurfacesInsets(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "clearColor", [&] { result.clearColor = haylen::lua::Stack::read<haylen::math::Color>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "mipmaps", [&] { result.mipmaps = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "decorative", [&] { result.decorative = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::ui::SurfacesClient::OutputOptions readUiSurfacesOutputOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::SurfacesClient::OutputOptions result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "decorative", [&] { result.decorative = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenVec2> readVec2List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenVec2> items = storage.makeItems<HaylenVec2>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Vec2>(L, -1)); });
        }
        return items;
    }
};

} // namespace haylen::lua::ui
