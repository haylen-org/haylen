// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4a5450bdbbd57f8c0371a2a6b2be7b80fde6157732c2449e73e02c748a3fa137`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/3d/graphics/CameraControl3DClient.hpp"
#include "haylen/3d/graphics/CameraControls3DClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::graphics3d {

// The client of the service `haylen.graphics3d.CameraControls3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The kinds of camera control that plugins add by name, such as the dolly of a film set or the camera of a kind of vehicle, which an app makes beside the orbit, the fly, the follow and the rail of the engine.
class CameraControls3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.graphics3d.CameraControls3D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"add", &add},
            {"remove", &remove},
            {"find", &find},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::CameraControls3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto control = readGraphics3dCameraControl3DObject(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, control, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::CameraControls3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto control = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(control);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::CameraControls3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.graphics3d.CameraControl3D");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::graphics3d::CameraControl3DClient readGraphics3dCameraControl3DObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.graphics3d.CameraControl3D", object)) {
            return haylen::graphics3d::CameraControl3DClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.graphics3d.CameraControl3D", "The interface \"haylen.graphics3d.CameraControl3D\" stays out of Lua. A script that moves a camera by rules of its own sets the camera in its `update`, so no script implements a kind of control, and `graphics3d.newCameraControl` makes the ones of plugins by their names. Implement it in the engine part of the plugin.");
        return haylen::graphics3d::CameraControl3DClient();
    }
};

} // namespace haylen::lua::graphics3d
