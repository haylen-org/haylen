#include "3d/graphics/Graphics3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "3d/graphics/AmbientOcclusion3DBinding.hpp"
#include "3d/graphics/Bloom3DBinding.hpp"
#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/CameraControl3DBinding.hpp"
#include "3d/graphics/CameraEffects3DBinding.hpp"
#include "3d/graphics/ContactShadows3DBinding.hpp"
#include "3d/graphics/Fxaa3DBinding.hpp"
#include "3d/graphics/LensFlares3DBinding.hpp"
#include "3d/graphics/LightShafts3DBinding.hpp"
#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/MeshData3DBinding.hpp"
#include "3d/graphics/MeshTools3DBinding.hpp"
#include "3d/graphics/Primitives3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/graphics/ScreenGlobalIllumination3DBinding.hpp"
#include "3d/graphics/ScreenReflections3DBinding.hpp"
#include "3d/graphics/Smaa3DBinding.hpp"
#include "3d/graphics/TemporalAntialiasing3DBinding.hpp"
#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "graphics/ImageBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/plugins/Graphics3DPlugin.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

haylen::graphics3d::Renderer3D::ViewOptions Graphics3DBinding::readViewOptions(lua_State* L, int index) {
    haylen::graphics3d::Renderer3D::ViewOptions options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    lua::Table::readFields(L, index, kViewFields, {}, [L, &options](std::string_view key) {
        lua::Table::readValue(L, key, options.order);
    });
    // clang-format on
    return options;
}

int Graphics3DBinding::colorFormat(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::plugins::Graphics3DPlugin>().getRenderer().getColorFormat());
    return 1;
}

// The features of 3D that `graphics3d.features` of `haylen.json` lists, in the order of their names, or nil for an app without the key, which keeps every feature.
int Graphics3DBinding::features(lua_State* L) {
    const haylen::graphics3d::Features3D& declared = lua::Runtime::getEngine(L).getService<haylen::plugins::Graphics3DPlugin>().getShaders().getFeatures();
    if (!declared.isDeclared()) {
        lua_pushnil(L);
        return 1;
    }

    lua_newtable(L);
    lua_Integer place = 1;
    for (const std::string_view feature : haylen::graphics3d::Features3D::kNames) {
        if (declared.has(feature)) {
            lua_pushlstring(L, feature.data(), feature.size());
            lua_rawseti(L, -2, place++);
        }
    }

    return 1;
}

int Graphics3DBinding::tier(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::plugins::Graphics3DPlugin>().getRenderer().getTier());
    return 1;
}

int Graphics3DBinding::render(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2);
    const haylen::graphics3d::Renderer3D::ViewOptions options = readViewOptions(L, 3);
    lua::Runtime::getEngine(L).getService<haylen::plugins::Graphics3DPlugin>().getRenderer().render(world, camera, options);
    return 0;
}

// The capture settles its promise on the frame thread, and a capture whose owner ended never settles it.
int Graphics3DBinding::capture(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2);
    luaL_checktype(L, 3, LUA_TTABLE);
    lua::Table::checkFields(L, 3, {kCaptureFields});
    haylen::graphics3d::Renderer3D::CaptureOptions options;
    lua::Table::readField(L, 3, "width", options.width);
    lua::Table::readField(L, 3, "height", options.height);
    lua::Table::readField(L, 3, "tileSize", options.tileSize);
    int owner = 0;
    if (lua_getfield(L, 3, "owner") != LUA_TNIL) {
        lua::Owners::checkOwner(L, -1);
        owner = lua_gettop(L);
    } else {
        lua_pop(L, 1);
        owner = lua::Owners::pushDefault(L);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    // clang-format off
    engine.getService<haylen::plugins::Graphics3DPlugin>().getRenderer().capture(world, camera, options, [promise](std::optional<haylen::graphics3d::Renderer3D::Capture> drawn, const std::string& error) {
        settleCapture(promise, std::move(drawn), error);
    }, getLifetime(L, owner));
    // clang-format on
    promise.push(L);
    return 1;
}

void Graphics3DBinding::settleCapture(const lua::Promise& promise, std::optional<haylen::graphics3d::Renderer3D::Capture> drawn, const std::string& error) {
    if (!drawn) {
        promise.reject(error);
        return;
    }

    const auto shared = std::make_shared<haylen::graphics3d::Renderer3D::Capture>(std::move(*drawn));
    promise.resolveWith([shared](lua_State* state) { pushCapture(state, shared); });
}

void Graphics3DBinding::pushCapture(lua_State* L, const std::shared_ptr<haylen::graphics3d::Renderer3D::Capture>& capture) {
    lua_createtable(L, 0, 3);
    lua::Userdata::emplace<haylen::graphics::Image>(L, std::make_shared<haylen::graphics::Image>(std::move(capture->image)));
    lua_setfield(L, -2, "image");
    lua_pushinteger(L, capture->tiles);
    lua_setfield(L, -2, "tiles");
    lua_createtable(L, static_cast<int>(capture->changes.size()), 0);
    for (std::size_t index = 0; index < capture->changes.size(); ++index) {
        lua::Stack::push(L, capture->changes[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "changes");
}

int Graphics3DBinding::addEffect(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    std::shared_ptr<haylen::graphics3d::ViewEffect3D> effect = ViewEffect3DBinding::checkEffect(L, 2);
    const int owner = pushOwner(L, 3);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::plugins::Graphics3DPlugin>().getRenderer();
    pushConnection(L, owner, renderer.addEffect(std::move(name), std::move(effect), getLifetime(L, owner)));
    return 1;
}

int Graphics3DBinding::addAntialiasing(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    std::shared_ptr<haylen::graphics3d::Antialiasing3D> antialiasing = ViewEffect3DBinding::checkAntialiasing(L, 2);
    const int owner = pushOwner(L, 3);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::plugins::Graphics3DPlugin>().getRenderer();
    pushConnection(L, owner, renderer.addAntialiasing(std::move(name), std::move(antialiasing), getLifetime(L, owner)));
    return 1;
}

int Graphics3DBinding::addPostEffect(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    std::shared_ptr<haylen::graphics3d::PostEffect3D> effect = ViewEffect3DBinding::checkPostEffect(L, 2);
    const int owner = pushOwner(L, 3);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::plugins::Graphics3DPlugin>().getRenderer();
    pushConnection(L, owner, renderer.addPostEffect(std::move(name), std::move(effect), getLifetime(L, owner)));
    return 1;
}

int Graphics3DBinding::addToneMapping(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    haylen::graphics::Shader shader = lua::Stack::read<haylen::graphics::Shader>(L, 2);
    const int owner = pushOwner(L, 3);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::plugins::Graphics3DPlugin>().getRenderer();
    pushConnection(L, owner, renderer.addToneMapping(std::move(name), std::move(shader), getLifetime(L, owner)));
    return 1;
}

// The options at the index name the owner, or the default owner takes its place, which is pushed and whose index returns, or 0 when there is none.
int Graphics3DBinding::pushOwner(lua_State* L, int index) {
    if (!lua_isnoneornil(L, index)) {
        luaL_checktype(L, index, LUA_TTABLE);
        lua::Table::checkFields(L, index, {kConnectionFields});
        if (lua_getfield(L, index, "owner") != LUA_TNIL) {
            lua::Owners::checkOwner(L, -1);
            return lua_gettop(L);
        }

        lua_pop(L, 1);
    }

    return lua::Owners::pushDefault(L);
}

haylen::core::Lifetime Graphics3DBinding::getLifetime(lua_State* L, int owner) {
    return owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
}

void Graphics3DBinding::pushConnection(lua_State* L, int owner, haylen::core::Connection connection) {
    if (owner != 0) {
        lua::Owners::add(L, owner, connection);
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
}

int Graphics3DBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"addAntialiasing", &lua::Binding::native<&addAntialiasing>}, {"capture", &lua::Binding::native<&capture>}, {"addEffect", &lua::Binding::native<&addEffect>}, {"addPostEffect", &lua::Binding::native<&addPostEffect>}, {"addToneMapping", &lua::Binding::native<&addToneMapping>}, {"colorFormat", &lua::Binding::native<&colorFormat>}, {"features", &lua::Binding::native<&features>}, {"framingDistance", &lua::Binding::native<&CameraControl3DBinding::framingDistance>}, {"newAmbientOcclusion", &lua::Binding::native<&AmbientOcclusion3DBinding::create>}, {"newBloom", &lua::Binding::native<&Bloom3DBinding::create>}, {"newCamera", &lua::Binding::native<&Camera3DBinding::create>}, {"newCameraShake", &lua::Binding::native<&CameraControl3DBinding::createShake>}, {"newCameraTransition", &lua::Binding::native<&CameraControl3DBinding::createTransition>}, {"newContactShadows", &lua::Binding::native<&ContactShadows3DBinding::create>}, {"newDepthOfField", &lua::Binding::native<&CameraEffects3DBinding::createDepthOfField>}, {"newFlyControl", &lua::Binding::native<&CameraControl3DBinding::createFly>}, {"newFollowControl", &lua::Binding::native<&CameraControl3DBinding::createFollow>}, {"newFxaa", &lua::Binding::native<&Fxaa3DBinding::create>}, {"newLens", &lua::Binding::native<&CameraEffects3DBinding::createLens>}, {"newLensFlares", &lua::Binding::native<&LensFlares3DBinding::create>}, {"newLightShafts", &lua::Binding::native<&LightShafts3DBinding::create>}, {"newMaterial", &lua::Binding::native<&Material3DBinding::create>}, {"newMesh", &lua::Binding::native<&Mesh3DBinding::create>}, {"newMeshData", &lua::Binding::native<&MeshData3DBinding::create>}, {"newMotionBlur", &lua::Binding::native<&CameraEffects3DBinding::createMotionBlur>}, {"newOrbitControl", &lua::Binding::native<&CameraControl3DBinding::createOrbit>}, {"newRadialBlur", &lua::Binding::native<&CameraEffects3DBinding::createRadialBlur>}, {"newRailControl", &lua::Binding::native<&CameraControl3DBinding::createRail>}, {"newRenderWorld", &lua::Binding::native<&RenderWorld3DBinding::create>}, {"newScreenGlobalIllumination", &lua::Binding::native<&ScreenGlobalIllumination3DBinding::create>}, {"newScreenReflections", &lua::Binding::native<&ScreenReflections3DBinding::create>}, {"newSmaa", &lua::Binding::native<&Smaa3DBinding::create>}, {"newTemporalAntialiasing", &lua::Binding::native<&TemporalAntialiasing3DBinding::create>}, {"render", &lua::Binding::native<&render>}, {"tier", &lua::Binding::native<&tier>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    Primitives3DBinding::push(L);
    lua_setfield(L, -2, "primitives");
    MeshTools3DBinding::push(L);
    lua_setfield(L, -2, "meshTools");
    return 1;
}

void Graphics3DBinding::install(lua_State* L) {
    AmbientOcclusion3DBinding::install(L);
    ContactShadows3DBinding::install(L);
    ScreenReflections3DBinding::install(L);
    ScreenGlobalIllumination3DBinding::install(L);
    TemporalAntialiasing3DBinding::install(L);
    Bloom3DBinding::install(L);
    LensFlares3DBinding::install(L);
    LightShafts3DBinding::install(L);
    Fxaa3DBinding::install(L);
    Smaa3DBinding::install(L);
    Camera3DBinding::install(L);
    CameraControl3DBinding::install(L);
    CameraEffects3DBinding::install(L);
    Material3DBinding::install(L);
    MeshData3DBinding::install(L);
    MeshTools3DBinding::install(L);
    Mesh3DBinding::install(L);
    RenderWorld3DBinding::install(L);
    lua::Binding::preload(L, "haylen.graphics3d", &open);
}

} // namespace haylen::lua::graphics3d
