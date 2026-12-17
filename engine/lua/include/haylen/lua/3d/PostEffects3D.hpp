#pragma once

#include <lua.hpp>

#include <memory>
#include <string_view>
#include <typeinfo>

#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/PostSettings3D.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

// The Lua classes of the effects of the lens of 3D views, which `addPostEffect` takes, and the settings that `camera.post` gives each of them. Every built-in effect adds its class in the install of its binding, and a plugin adds the class of its own effect the same way in the install of its module, so its effect joins the post chain of cameras as a built-in one does.
class PostEffects3D final {
  public:
    // Adds the Lua class of the C++ effect `Effect`, whose `lua::Type` keeps it in a `std::shared_ptr`, with the functions that read its settings of the type `Settings` from the table at an index, raising a Lua error for a key or a value that the class refuses, and push them as the table that the reader reads.
    template <typename Effect, typename Settings, Settings (*ReadSettings)(lua_State*, int), void (*PushSettings)(lua_State*, const Settings&)> static void add(lua_State* L) {
        add(L, typeid(Effect), typeid(Settings), {.test = &testEffect<Effect>, .read = &readErased<Settings, ReadSettings>, .push = &pushErased<Settings, PushSettings>});
    }

    // Adds the Lua class of an effect whose settings depend on the effect itself, such as the values of the shader of a post material, whose reader takes the effect that the settings are for.
    template <typename Effect, typename Settings, Settings (*ReadSettings)(lua_State*, int, const Effect&), void (*PushSettings)(lua_State*, const Settings&)> static void add(lua_State* L) {
        add(L, typeid(Effect), typeid(Settings), {.test = &testEffect<Effect>, .read = &readEffectErased<Effect, Settings, ReadSettings>, .push = &pushErased<Settings, PushSettings>});
    }

    // The effect of any added class at the index, which raises an argument error for any other value.
    [[nodiscard]] static std::shared_ptr<haylen::graphics3d::PostEffect3D> check(lua_State* L, int index);

    // Reads the table at the index into the settings of the effect of the name through the reader of its class, raising a Lua error for a class that no binding added.
    [[nodiscard]] static haylen::graphics3d::PostSettings3D read(lua_State* L, int index, const haylen::graphics3d::PostEffect3D& effect, std::string_view name);

    // Pushes settings that are not empty, which a camera gives the effect of the name, through the pusher of the class that added their type, raising a Lua error for a type that no class added.
    static void push(lua_State* L, const haylen::graphics3d::PostSettings3D& settings, std::string_view name);

  private:
    struct Functions {
        std::shared_ptr<haylen::graphics3d::PostEffect3D> (*test)(lua_State* L, int index);
        haylen::graphics3d::PostSettings3D (*read)(lua_State* L, int index, const haylen::graphics3d::PostEffect3D& effect);
        void (*push)(lua_State* L, const haylen::graphics3d::PostSettings3D& settings);
    };

    // The registry holds a table under this key with the functions of each class in its array part, by the name of the C++ type of the effect and by the name of the type of its settings.
    static constexpr const char* kRegistryKey = "haylen.postEffects3D";

    template <typename Effect> static std::shared_ptr<haylen::graphics3d::PostEffect3D> testEffect(lua_State* L, int index) {
        if (Userdata::test<Effect>(L, index) == nullptr) {
            return nullptr;
        }

        return Userdata::checkShared<Effect>(L, index);
    }

    template <typename Settings, Settings (*ReadSettings)(lua_State*, int)> static haylen::graphics3d::PostSettings3D readErased(lua_State* L, int index, const haylen::graphics3d::PostEffect3D&) {
        return haylen::graphics3d::PostSettings3D::of(ReadSettings(L, index));
    }

    // The registry finds the functions by the type of the effect, so the effect is of the class that added them.
    template <typename Effect, typename Settings, Settings (*ReadSettings)(lua_State*, int, const Effect&)> static haylen::graphics3d::PostSettings3D readEffectErased(lua_State* L, int index, const haylen::graphics3d::PostEffect3D& effect) {
        return haylen::graphics3d::PostSettings3D::of(ReadSettings(L, index, static_cast<const Effect&>(effect)));
    }

    template <typename Settings, void (*PushSettings)(lua_State*, const Settings&)> static void pushErased(lua_State* L, const haylen::graphics3d::PostSettings3D& settings) {
        PushSettings(L, settings.get<Settings>());
    }

    static void add(lua_State* L, const std::type_info& effect, const std::type_info& settings, Functions functions);
    static void pushRegistry(lua_State* L);
    [[nodiscard]] static const Functions* find(lua_State* L, const std::type_info& type);
};

} // namespace haylen::lua
