#include "3d/graphics/LightmapBake3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Graphics3DPlugin;
using haylen::graphics3d::LightInstance3D;
using haylen::graphics3d::LightmapBake3D;
using haylen::graphics3d::MeshInstance3D;
using haylen::graphics3d::Renderer3D;
using haylen::graphics3d::RenderWorld3D;

int LightmapBake3DBinding::bakeAsync(lua_State* L) {
    const Subject subject = readSubject(L, 1);
    const lua::Options fields(L, 3, {kFields, lua::Promise::kTieOptions});
    LightmapBake3D options = readOptions(L, fields, *subject.world);
    Renderer3D::LightmapProgress progress = readProgress(L, 2, fields);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    auto& renderer = engine.getService<Renderer3D>();
    const lua::Promise promise(engine);
    if (!renderer.canBakeLightmaps()) {
        promise.reject(haylen::core::Failure{.code = "unsupported", .message = std::string(Renderer3D::kUnbakedLightmaps)});
        promise.push(L);
        return 1;
    }

    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    renderer.bakeLightmap(subject.world, subject.instance, std::move(options), [promise](haylen::core::Result<LightmapBake3D::Result> lightmap) {
        if (!lightmap.isOk()) {
            promise.reject(std::move(lightmap).getFailure());
            return;
        }

        const LightmapBake3D::Result& result = lightmap.getValue();
        const auto light = std::make_shared<haylen::core::FloatBuffer>(result.texels.size());
        std::ranges::copy(result.texels, light->getValues().begin());
        promise.resolveWith([light, width = result.width, height = result.height](lua_State* state) {
            lua_createtable(state, 0, 3);
            lua::Stack::push(state, width);
            lua_setfield(state, -2, "width");
            lua::Stack::push(state, height);
            lua_setfield(state, -2, "height");
            lua::Userdata::emplace<haylen::core::FloatBuffer>(state, light);
            lua_setfield(state, -2, "light");
        });
    }, std::move(progress), cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 3, "graphics3d.bakeLightmapAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

LightmapBake3DBinding::Subject LightmapBake3DBinding::readSubject(lua_State* L, int index) {
    if (const haylen::nodes::Component* component = lua::Userdata::test<haylen::nodes::Component>(L, index)) {
        const auto& plugin = lua::Runtime::getEngine(L).getService<Graphics3DPlugin>();
        const std::optional<MeshInstance3D> instance = plugin.getInstance(*component);
        if (!instance) {
            throw std::runtime_error("A component of the type \"mesh3d\" bakes a lightmap from the first frame that shows its mesh. Give it a mesh and wait for the next frame.");
        }

        return {.world = plugin.findTreeWorld(static_cast<const haylen::nodes3d::NodeTree3D&>(component->getNode().getTree())), .instance = *instance};
    }

    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, index);
    lua::Userdata::pushField(L, index, "world");
    const std::shared_ptr<RenderWorld3D> world = lua::Userdata::checkShared<RenderWorld3D>(L, -1);
    lua_pop(L, 1);
    return {.world = world, .instance = instance};
}

LightmapBake3D LightmapBake3DBinding::readOptions(lua_State* L, const lua::Options& fields, const RenderWorld3D& world) {
    LightmapBake3D options;
    fields.read("width", options.width);
    fields.read("height", options.height);
    fields.read("samples", options.samples);
    fields.read("bounces", options.bounces);
    fields.read("frameTime", options.frameTime);
    fields.read("layers", options.layers);
    if (fields.push("copy")) {
        const lua_Integer copy = lua::Stack::read<lua_Integer>(L, -1);
        lua_pop(L, 1);
        if (copy < 1) {
            throw std::invalid_argument("The \"copy\" of the bake of a lightmap must be a whole number from 1.");
        }

        options.copy = static_cast<std::size_t>(copy - 1);
    }

    options.baked = readLights(L, fields, "baked", world);
    options.realTime = readLights(L, fields, "realTime", world);
    return options;
}

std::vector<LightInstance3D> LightmapBake3DBinding::readLights(lua_State* L, const lua::Options& fields, const char* field, const RenderWorld3D& world) {
    std::vector<LightInstance3D> lights;
    if (!fields.push(field)) {
        return lights;
    }

    if (!lua_istable(L, -1)) {
        throw std::invalid_argument(std::format("The \"{}\" of the bake of a lightmap must be a list of lights.", field));
    }

    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lights.push_back(readLight(L, field, world));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    return lights;
}

// The light on the top of the stack, which must shine in the world of the mesh.
LightInstance3D LightmapBake3DBinding::readLight(lua_State* L, const char* field, const RenderWorld3D& world) {
    std::optional<LightInstance3D> light;
    const RenderWorld3D* owner = nullptr;
    if (const haylen::nodes::Component* component = lua::Userdata::test<haylen::nodes::Component>(L, -1)) {
        const auto& plugin = lua::Runtime::getEngine(L).getService<Graphics3DPlugin>();
        light = plugin.getLightInstance(*component);
        owner = plugin.findTreeWorld(static_cast<const haylen::nodes3d::NodeTree3D&>(component->getNode().getTree())).get();
    } else if (const LightInstance3D* instance = lua::Userdata::test<LightInstance3D>(L, -1)) {
        light = *instance;
        lua::Userdata::pushField(L, -1, "world");
        owner = &RenderWorld3DBinding::checkWorld(L, -1);
        lua_pop(L, 1);
    }

    if (!light) {
        throw std::invalid_argument(std::format("The \"{}\" of the bake of a lightmap must hold lights that a render world or a component of the type \"light3d\" shines.", field));
    }

    if (owner != &world) {
        throw std::runtime_error("This light belongs to another render world.");
    }

    return *light;
}

Renderer3D::LightmapProgress LightmapBake3DBinding::readProgress(lua_State* L, int index, const std::optional<lua::Options>& fields) {
    if (lua_isnoneornil(L, index)) {
        return {};
    }

    luaL_checktype(L, index, LUA_TFUNCTION);
    const int owner = lua::Owners::pushOwner(L, fields);
    auto function = std::make_shared<lua::Owners::Function>(L, index, owner);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    return [function, main](float share) {
        lua::Runtime::runReporting(main, [&] {
            if (function->push(main)) {
                lua_pushnumber(main, share);
                lua::Runtime::protectedCall(main, 1, 0);
            }
        });
    };
    // clang-format on
}

} // namespace haylen::lua::graphics3d
