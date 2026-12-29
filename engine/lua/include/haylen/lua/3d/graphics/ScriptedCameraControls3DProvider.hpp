// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fe16f3b029426543dffb91c22b130106ead64c84a70d94e23ba7264634a861e5`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/CameraControl3DClient.hpp"
#include "haylen/3d/graphics/CameraControls3DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::graphics3d {

// The provider of the service `haylen.graphics3d.CameraControls3D` that a Lua table gives, calling the method of the table with the name of each function. The kinds of camera control that plugins add by name, such as the dolly of a film set or the camera of a kind of vehicle, which an app makes beside the orbit, the fly, the follow and the rail of the engine.
class ScriptedCameraControls3DProvider final : public haylen::graphics3d::CameraControls3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedCameraControls3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.graphics3d.CameraControls3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::graphics3d::CameraControl3DClient control, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, control.getObject(), "haylen.graphics3d.CameraControl3D", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle control) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, control);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::graphics3d::CameraControl3DClient find(std::string_view name) override {
        haylen::graphics3d::CameraControl3DClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readGraphics3dCameraControl3DObject(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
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
