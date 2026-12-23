#include "3d/graphics/ModelAtlas3DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <utility>

#include "3d/graphics/AtlasModel3DBinding.hpp"
#include "3d/graphics/Model3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Graphics3DPlugin;
using haylen::graphics3d::ModelAtlas3D;

void ModelAtlas3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ModelAtlas3D> builder(L);
    builder.property("ambient", &lua::Binding::native<&getAmbient>);
    builder.property("castingShadows", &lua::Binding::native<&isCastingShadows>);
    builder.property("modelCount", &lua::Binding::native<&getModelCount>);
    builder.property("options", &lua::Binding::native<&getOptions>);
    builder.property("pageCount", &lua::Binding::native<&getPageCount>);
    builder.property("paused", &lua::Binding::native<&isPaused>, &lua::Binding::native<&setPaused>);
    builder.property("renderWorld", &lua::Binding::native<&getRenderWorld>);
    builder.property("sun", &lua::Binding::native<&getSun>);
    builder.function("addModel", &lua::Binding::native<&addModel>);
    builder.function("destroy", &lua::Binding::native<&destroy>);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<ModelAtlas3D>>);
    builder.install();
}

int ModelAtlas3DBinding::create(lua_State* L) {
    ModelAtlas3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kFields});
    if (fields) {
        fields->read("unitsPerMeter", options.unitsPerMeter);
        fields->read("pitch", options.pitch);
        fields->read("yaw", options.yaw);
        fields->read("resolution", options.resolution);
        fields->read("pageSize", options.pageSize);
        fields->read("shadows", options.shadows);
        fields->read("samples", options.samples);
        fields->read("toneMapping", options.toneMapping);
        fields->read("exposure", options.exposure);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    lua::Userdata::emplace<ModelAtlas3D>(L, engine.getService<Graphics3DPlugin>().createModelAtlas(engine, std::move(options), lifetime));
    lua::Owners::hold(L, owner);
    return 1;
}

// Adds a copy of a model with `atlas:addModel(model[, {width, height, scale}])` and returns its `AtlasModel3D`.
int ModelAtlas3DBinding::addModel(lua_State* L) {
    const std::shared_ptr<ModelAtlas3D>& atlas = lua::Userdata::checkShared<ModelAtlas3D>(L, 1);
    const haylen::graphics3d::Model3D& model = lua::Userdata::check<haylen::graphics3d::Model3D>(L, 2);
    ModelAtlas3D::ModelOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kModelFields})) {
        fields->read("width", options.width);
        fields->read("height", options.height);
        fields->read("scale", options.scale);
    }

    Model3DBinding::requireAnimation(L, model);
    AtlasModel3DBinding::push(L, ModelAtlas3D::addModel(atlas, model, options));
    return 1;
}

int ModelAtlas3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ModelAtlas3D>(L, 1).destroy();
    return 0;
}

int ModelAtlas3DBinding::getOptions(lua_State* L) {
    const ModelAtlas3D::Options& options = lua::Userdata::check<ModelAtlas3D>(L, 1).getOptions();
    lua_createtable(L, 0, 9);
    lua::Stack::push(L, options.unitsPerMeter);
    lua_setfield(L, -2, "unitsPerMeter");
    lua::Stack::push(L, options.pitch);
    lua_setfield(L, -2, "pitch");
    lua::Stack::push(L, options.yaw);
    lua_setfield(L, -2, "yaw");
    lua::Stack::push(L, options.resolution);
    lua_setfield(L, -2, "resolution");
    lua::Stack::push(L, options.pageSize);
    lua_setfield(L, -2, "pageSize");
    lua::Stack::push(L, options.shadows);
    lua_setfield(L, -2, "shadows");
    lua::Stack::push(L, options.samples);
    lua_setfield(L, -2, "samples");
    lua::Stack::push(L, options.toneMapping);
    lua_setfield(L, -2, "toneMapping");
    lua::Stack::push(L, options.exposure);
    lua_setfield(L, -2, "exposure");
    return 1;
}

int ModelAtlas3DBinding::getRenderWorld(lua_State* L) {
    RenderWorld3DBinding::pushRenderWorld(L, lua::Userdata::check<ModelAtlas3D>(L, 1).getWorld());
    return 1;
}

int ModelAtlas3DBinding::getSun(lua_State* L) {
    pushLight(L, "sun", lua::Userdata::check<ModelAtlas3D>(L, 1).getSun());
    return 1;
}

int ModelAtlas3DBinding::getAmbient(lua_State* L) {
    pushLight(L, "ambient", lua::Userdata::check<ModelAtlas3D>(L, 1).getAmbient());
    return 1;
}

void ModelAtlas3DBinding::pushLight(lua_State* L, const char* name, haylen::graphics3d::LightInstance3D light) {
    lua::Userdata::pushField(L, 1, name);
    if (!lua_isnil(L, -1)) {
        return;
    }

    lua_pop(L, 1);
    RenderWorld3DBinding::pushRenderWorld(L, lua::Userdata::check<ModelAtlas3D>(L, 1).getWorld());
    lua::Userdata::emplace<haylen::graphics3d::LightInstance3D>(L, light);
    lua::Userdata::setField(L, -1, "world", lua_absindex(L, -2));
    lua::Userdata::setField(L, 1, name, lua_gettop(L));
}

int ModelAtlas3DBinding::isCastingShadows(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ModelAtlas3D>(L, 1).isCastingShadows());
    return 1;
}

int ModelAtlas3DBinding::isPaused(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ModelAtlas3D>(L, 1).isPaused());
    return 1;
}

int ModelAtlas3DBinding::setPaused(lua_State* L) {
    lua::Userdata::check<ModelAtlas3D>(L, 1).setPaused(lua::Stack::read<bool>(L, 3));
    return 0;
}

int ModelAtlas3DBinding::getModelCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ModelAtlas3D>(L, 1).getModelCount());
    return 1;
}

int ModelAtlas3DBinding::getPageCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ModelAtlas3D>(L, 1).getPageCount());
    return 1;
}

} // namespace haylen::lua::graphics3d
