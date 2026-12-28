#include "3d/graphics/Camera3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/Parameters3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/lighting/Environment3DBinding.hpp"
#include "3d/lighting/Fog3DBinding.hpp"
#include "haylen/3d/graphics/DepthConvention3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/PathTracing3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/lua/3d/PostEffects3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Camera3D;

haylen::math::Rect2D Camera3DBinding::readDestination(lua_State* L, int index) {
    if (lua_isnoneornil(L, index)) {
        return lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getVisibleRect();
    }

    return lua::Stack::read<haylen::math::Rect2D>(L, index);
}

// The options are the properties of the camera, which take their checks, and `target` turns the camera to look at a point once it stands at its position.
// A camera starts from the camera of the `graphics3d` section of `haylen.json` with the values of the quality of now, which its options then change.
int Camera3DBinding::create(lua_State* L) {
    const Camera3D defaults = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().makeCamera();
    if (lua_isnoneornil(L, 1)) {
        lua::Userdata::emplace<Camera3D>(L, defaults);
        return 1;
    }

    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kFields});
    Camera3D& camera = lua::Userdata::emplace<Camera3D>(L, defaults);
    const int self = lua_gettop(L);
    for (const std::string_view field : kFields) {
        if (field == "target") {
            continue;
        }

        lua_getfield(L, 1, field.data());
        if (lua_isnil(L, -1)) {
            lua_pop(L, 1);
            continue;
        }

        lua_setfield(L, self, field.data());
    }

    std::optional<haylen::math::Vec3> target;
    fields.read("target", target);
    if (target) {
        camera.lookAt(*target);
    }

    lua_settop(L, self);
    return 1;
}

int Camera3DBinding::getEdges(lua_State* L) {
    const Camera3D::Edges& edges = lua::Userdata::check<Camera3D>(L, 1).edges;
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, edges.left);
    lua_setfield(L, -2, "left");
    lua::Stack::push(L, edges.right);
    lua_setfield(L, -2, "right");
    lua::Stack::push(L, edges.bottom);
    lua_setfield(L, -2, "bottom");
    lua::Stack::push(L, edges.top);
    lua_setfield(L, -2, "top");
    return 1;
}

// The edges that the table leaves out keep their angles.
int Camera3DBinding::setEdges(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kEdgeFields});
    fields.read("left", camera.edges.left);
    fields.read("right", camera.edges.right);
    fields.read("bottom", camera.edges.bottom);
    fields.read("top", camera.edges.top);
    return 0;
}

int Camera3DBinding::getPhysical(lua_State* L) {
    const std::optional<Camera3D::Physical>& physical = lua::Userdata::check<Camera3D>(L, 1).physical;
    if (!physical) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 5);
    lua::Stack::push(L, physical->focalLength);
    lua_setfield(L, -2, "focalLength");
    lua::Stack::push(L, physical->sensor);
    lua_setfield(L, -2, "sensor");
    lua::Stack::push(L, physical->aperture);
    lua_setfield(L, -2, "aperture");
    lua::Stack::push(L, physical->shutterTime);
    lua_setfield(L, -2, "shutterTime");
    lua::Stack::push(L, physical->iso);
    lua_setfield(L, -2, "iso");
    return 1;
}

// A table makes the camera physical with the defaults of a physical camera for what it leaves out, and `nil` takes the field of view and the exposure back.
int Camera3DBinding::setPhysical(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    if (lua_isnil(L, 3)) {
        camera.physical.reset();
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kPhysicalFields});
    Camera3D::Physical physical;
    fields.read("focalLength", physical.focalLength);
    fields.read("sensor", physical.sensor);
    fields.read("aperture", physical.aperture);
    fields.read("shutterTime", physical.shutterTime);
    fields.read("iso", physical.iso);
    physical.check();
    camera.physical = physical;
    return 0;
}

int Camera3DBinding::getScreen(lua_State* L) {
    const Camera3D::Screen& screen = lua::Userdata::check<Camera3D>(L, 1).screen;
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, screen.lowerLeft);
    lua_setfield(L, -2, "lowerLeft");
    lua::Stack::push(L, screen.lowerRight);
    lua_setfield(L, -2, "lowerRight");
    lua::Stack::push(L, screen.upperLeft);
    lua_setfield(L, -2, "upperLeft");
    return 1;
}

// The corners that the table leaves out keep their places, and the corners must form a rectangle.
int Camera3DBinding::setScreen(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kScreenFields});
    Camera3D::Screen screen = camera.screen;
    fields.read("lowerLeft", screen.lowerLeft);
    fields.read("lowerRight", screen.lowerRight);
    fields.read("upperLeft", screen.upperLeft);
    screen.check();
    camera.screen = screen;
    return 0;
}

int Camera3DBinding::getEnvironment(lua_State* L) {
    const std::optional<haylen::lighting3d::Environment3D>& environment = lua::Userdata::check<Camera3D>(L, 1).environment;
    if (!environment) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *environment);
    return 1;
}

int Camera3DBinding::setEnvironment(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    camera.environment = lua_isnil(L, 3) ? std::nullopt : std::optional(lua::Stack::read<haylen::lighting3d::Environment3D>(L, 3));
    return 0;
}

int Camera3DBinding::getFog(lua_State* L) {
    const std::optional<haylen::lighting3d::Fog3D>& fog = lua::Userdata::check<Camera3D>(L, 1).fog;
    if (!fog) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *fog);
    return 1;
}

int Camera3DBinding::setFog(lua_State* L) {
    lua::Userdata::check<Camera3D>(L, 1).fog = lua_isnil(L, 3) ? std::nullopt : std::optional(lua::Stack::read<haylen::lighting3d::Fog3D>(L, 3));
    return 0;
}

int Camera3DBinding::getBackground(lua_State* L) {
    const Camera3D::Background& background = lua::Userdata::check<Camera3D>(L, 1).background;
    lua_createtable(L, 0, 9);
    if (background.image.isValid()) {
        lua::Stack::push(L, background.image);
        lua_setfield(L, -2, "image");
    }

    if (background.depth.isValid()) {
        lua::Stack::push(L, background.depth);
        lua_setfield(L, -2, "depth");
    }

    lua::Stack::push(L, background.fit);
    lua_setfield(L, -2, "fit");
    lua::Stack::push(L, background.intensity);
    lua_setfield(L, -2, "intensity");
    lua::Stack::push(L, background.projection);
    lua_setfield(L, -2, "projection");
    lua::Stack::push(L, background.layout);
    lua_setfield(L, -2, "layout");
    lua::Stack::push(L, background.rotation);
    lua_setfield(L, -2, "rotation");
    lua::Stack::push(L, background.transform);
    lua_setfield(L, -2, "transform");
    lua::Stack::push(L, background.depthTransform);
    lua_setfield(L, -2, "depthTransform");
    return 1;
}

// A table sets the background with the defaults of a background for what it leaves out, and `nil` takes every default back.
int Camera3DBinding::setBackground(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    if (lua_isnil(L, 3)) {
        camera.background = {};
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kBackgroundFields});
    Camera3D::Background background;
    lua_getfield(L, 3, "image");
    if (!lua_isnil(L, -1)) {
        background.image = lua::Stack::read<haylen::graphics::Texture>(L, -1);
    }
    lua_pop(L, 1);
    lua_getfield(L, 3, "depth");
    if (!lua_isnil(L, -1)) {
        background.depth = lua::Stack::read<haylen::graphics::Texture>(L, -1);
    }
    lua_pop(L, 1);
    fields.read("fit", background.fit);
    fields.read("intensity", background.intensity);
    fields.read("projection", background.projection);
    fields.read("layout", background.layout);
    fields.read("rotation", background.rotation);
    fields.read("transform", background.transform);
    fields.read("depthTransform", background.depthTransform);
    background.check();
    camera.background = background;
    return 0;
}

// A camera without antialiasing reads `nil`, which also takes it away.
int Camera3DBinding::getAntialiasing(lua_State* L) {
    const std::string& name = lua::Userdata::check<Camera3D>(L, 1).antialiasing;
    if (name.empty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, name);
    return 1;
}

int Camera3DBinding::setAntialiasing(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    camera.antialiasing = lua_isnil(L, 3) ? std::string() : lua::Stack::read<std::string>(L, 3);
    return 0;
}

int Camera3DBinding::getStereo(lua_State* L) {
    const std::optional<Camera3D::Stereo>& stereo = lua::Userdata::check<Camera3D>(L, 1).stereo;
    if (!stereo) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 5);
    lua::Stack::push(L, stereo->eyeSeparation);
    lua_setfield(L, -2, "eyeSeparation");
    lua::Stack::push(L, stereo->convergence);
    lua_setfield(L, -2, "convergence");
    lua::Stack::push(L, stereo->layout);
    lua_setfield(L, -2, "layout");
    lua::Stack::push(L, stereo->swapEyes);
    lua_setfield(L, -2, "swapEyes");
    pushLenses(L, stereo->lenses);
    lua_setfield(L, -2, "lenses");
    return 1;
}

void Camera3DBinding::pushLenses(lua_State* L, const Camera3D::Lenses& lenses) {
    lua_createtable(L, 0, static_cast<int>(kLensFields.size()));
    lua::Stack::push(L, lenses.displayWidth);
    lua_setfield(L, -2, "displayWidth");
    lua::Stack::push(L, lenses.separation);
    lua_setfield(L, -2, "separation");
    lua::Stack::push(L, lenses.height);
    lua_setfield(L, -2, "height");
    lua::Stack::push(L, lenses.displayDistance);
    lua_setfield(L, -2, "displayDistance");
    lua::Stack::push(L, lenses.fieldOfView);
    lua_setfield(L, -2, "fieldOfView");
    lua::Stack::push(L, lenses.distortion);
    lua_setfield(L, -2, "distortion");
    lua::Stack::push(L, lenses.aberration);
    lua_setfield(L, -2, "aberration");
}

Camera3D::Lenses Camera3DBinding::readLenses(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kLensFields});
    Camera3D::Lenses lenses;
    fields.read("displayWidth", lenses.displayWidth);
    fields.read("separation", lenses.separation);
    fields.read("height", lenses.height);
    fields.read("displayDistance", lenses.displayDistance);
    fields.read("fieldOfView", lenses.fieldOfView);
    fields.read("distortion", lenses.distortion);
    fields.read("aberration", lenses.aberration);
    return lenses;
}

// A table makes the camera stereo with the defaults of a stereo camera for what it leaves out, and `nil` makes it see with one eye again.
int Camera3DBinding::setStereo(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    if (lua_isnil(L, 3)) {
        camera.stereo.reset();
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kStereoFields});
    Camera3D::Stereo stereo;
    fields.read("eyeSeparation", stereo.eyeSeparation);
    fields.read("convergence", stereo.convergence);
    fields.read("layout", stereo.layout);
    fields.read("swapEyes", stereo.swapEyes);
    lua_getfield(L, 3, "lenses");
    if (!lua_isnil(L, -1)) {
        stereo.lenses = readLenses(L, lua_gettop(L));
    }

    lua_pop(L, 1);
    stereo.check();
    camera.stereo = stereo;
    return 0;
}

int Camera3DBinding::getAutoExposure(lua_State* L) {
    const std::optional<Camera3D::AutoExposure>& adapting = lua::Userdata::check<Camera3D>(L, 1).autoExposure;
    if (!adapting) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, static_cast<int>(kAutoExposureFields.size()));
    lua::Stack::push(L, adapting->minStops);
    lua_setfield(L, -2, "minStops");
    lua::Stack::push(L, adapting->maxStops);
    lua_setfield(L, -2, "maxStops");
    lua::Stack::push(L, adapting->compensation);
    lua_setfield(L, -2, "compensation");
    lua::Stack::push(L, adapting->speedUp);
    lua_setfield(L, -2, "speedUp");
    lua::Stack::push(L, adapting->speedDown);
    lua_setfield(L, -2, "speedDown");
    return 1;
}

// A table turns the automatic exposure on with the defaults of an automatic exposure for what it leaves out, and `nil` turns it off.
int Camera3DBinding::setAutoExposure(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    if (lua_isnil(L, 3)) {
        camera.autoExposure.reset();
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kAutoExposureFields});
    Camera3D::AutoExposure adapting;
    fields.read("minStops", adapting.minStops);
    fields.read("maxStops", adapting.maxStops);
    fields.read("compensation", adapting.compensation);
    fields.read("speedUp", adapting.speedUp);
    fields.read("speedDown", adapting.speedDown);
    adapting.check();
    camera.autoExposure = adapting;
    return 0;
}

int Camera3DBinding::getPathTracing(lua_State* L) {
    const std::optional<haylen::graphics3d::PathTracing3D>& paths = lua::Userdata::check<Camera3D>(L, 1).pathTracing;
    if (!paths) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, static_cast<int>(kPathTracingFields.size()));
    lua::Stack::push(L, paths->samples);
    lua_setfield(L, -2, "samples");
    lua::Stack::push(L, paths->bounces);
    lua_setfield(L, -2, "bounces");
    lua::Stack::push(L, paths->denoise);
    lua_setfield(L, -2, "denoise");
    lua::Stack::push(L, paths->frameTime);
    lua_setfield(L, -2, "frameTime");
    return 1;
}

// A table makes the views of the camera trace paths with the defaults of a path tracing for what it leaves out, and `nil` makes them draw their surfaces.
int Camera3DBinding::setPathTracing(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    if (lua_isnil(L, 3)) {
        camera.pathTracing.reset();
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kPathTracingFields});
    haylen::graphics3d::PathTracing3D paths;
    fields.read("samples", paths.samples);
    fields.read("bounces", paths.bounces);
    fields.read("denoise", paths.denoise);
    fields.read("frameTime", paths.frameTime);
    paths.check();
    camera.pathTracing = paths;
    return 0;
}

int Camera3DBinding::pathTracingProgress(lua_State* L) {
    const auto& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>();
    const std::optional<haylen::graphics3d::PathTracing3D::Progress> progress = renderer.findPathTracing(lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 2), lua::Userdata::check<Camera3D>(L, 1));
    if (!progress) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 4);
    lua::Stack::push(L, progress->state);
    lua_setfield(L, -2, "state");
    lua::Stack::push(L, progress->samples);
    lua_setfield(L, -2, "samples");
    lua::Stack::push(L, progress->total);
    lua_setfield(L, -2, "total");
    if (!progress->reason.empty()) {
        lua::Stack::push(L, progress->reason);
        lua_setfield(L, -2, "reason");
    }

    return 1;
}

void Camera3DBinding::pushGrading(lua_State* L, const Camera3D::Grading& grading) {
    lua_createtable(L, 0, static_cast<int>(kGradingFields.size()));
    lua::Stack::push(L, grading.temperature);
    lua_setfield(L, -2, "temperature");
    lua::Stack::push(L, grading.tint);
    lua_setfield(L, -2, "tint");
    lua::Stack::push(L, grading.hue);
    lua_setfield(L, -2, "hue");
    lua::Stack::push(L, grading.saturation);
    lua_setfield(L, -2, "saturation");
    lua::Stack::push(L, grading.contrast);
    lua_setfield(L, -2, "contrast");
    lua::Stack::push(L, grading.brightness);
    lua_setfield(L, -2, "brightness");
    lua::Stack::push(L, grading.lift);
    lua_setfield(L, -2, "lift");
    lua::Stack::push(L, grading.gamma);
    lua_setfield(L, -2, "gamma");
    lua::Stack::push(L, grading.gain);
    lua_setfield(L, -2, "gain");
    if (grading.lut.isValid()) {
        lua::Stack::push(L, grading.lut);
        lua_setfield(L, -2, "lut");
    }

    lua::Stack::push(L, grading.lutStrength);
    lua_setfield(L, -2, "lutStrength");
}

// A table grades the colors with the defaults of a grading for what it leaves out, which change nothing, and `nil` takes every default.
Camera3D::Grading Camera3DBinding::readGrading(lua_State* L, int index) {
    Camera3D::Grading grading;
    if (lua_isnil(L, index)) {
        return grading;
    }

    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kGradingFields});
    fields.read("temperature", grading.temperature);
    fields.read("tint", grading.tint);
    fields.read("hue", grading.hue);
    fields.read("saturation", grading.saturation);
    fields.read("contrast", grading.contrast);
    fields.read("brightness", grading.brightness);
    fields.read("lift", grading.lift);
    fields.read("gamma", grading.gamma);
    fields.read("gain", grading.gain);
    lua_getfield(L, index, "lut");
    if (!lua_isnil(L, -1)) {
        grading.lut = lua::Stack::read<haylen::graphics::Texture>(L, -1);
    }
    lua_pop(L, 1);
    fields.read("lutStrength", grading.lutStrength);
    grading.check();
    return grading;
}

// The post chain reads as one table: the names of its effects in order, the tone mapping with its settings and the grading, and the settings that the camera gives an effect under the name of the effect.
int Camera3DBinding::getPost(lua_State* L) {
    const Camera3D::Post& post = lua::Userdata::check<Camera3D>(L, 1).post;
    lua_createtable(L, 0, static_cast<int>(kPostFields.size() + post.effects.size()));
    lua_createtable(L, static_cast<int>(post.effects.size()), 0);
    for (std::size_t index = 0; index < post.effects.size(); ++index) {
        lua::Stack::push(L, post.effects[index].name);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index) + 1);
    }
    lua_setfield(L, -2, "effects");

    lua::Stack::push(L, post.toneMapping);
    lua_setfield(L, -2, "toneMapping");
    lua::Stack::push(L, post.toneSettings);
    lua_setfield(L, -2, "toneSettings");
    lua::Stack::push(L, post.agxLook);
    lua_setfield(L, -2, "agxLook");
    lua::Stack::push(L, post.whitePoint);
    lua_setfield(L, -2, "whitePoint");
    pushGrading(L, post.grading);
    lua_setfield(L, -2, "grading");
    for (const Camera3D::PostEffect& effect : post.effects) {
        if (effect.settings.empty() && !effect.mask) {
            continue;
        }

        pushPostEffect(L, effect);
        lua_setfield(L, -2, effect.name.c_str());
    }

    return 1;
}

// The table of an effect holds its settings with its mask under `mask`.
void Camera3DBinding::pushPostEffect(lua_State* L, const Camera3D::PostEffect& effect) {
    if (effect.settings.empty()) {
        lua_createtable(L, 0, 1);
    } else {
        lua::PostEffects3D::push(L, effect.settings, effect.name);
    }

    if (!effect.mask) {
        return;
    }

    lua_createtable(L, 0, 3);
    lua::Stack::push(L, effect.mask->layers);
    lua_setfield(L, -2, "layers");
    if (effect.mask->stencil) {
        lua::Stack::push(L, *effect.mask->stencil);
        lua_setfield(L, -2, "stencil");
    }
    lua::Stack::push(L, effect.mask->invert);
    lua_setfield(L, -2, "invert");
    lua_setfield(L, -2, "mask");
}

// The table takes the defaults of a post chain for what it leaves out, and `nil` takes every default. An effect that the table names takes the settings of the table under its name, which the class of the effect that the renderer offers under that name reads and checks, and its own options without one.
int Camera3DBinding::setPost(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    if (lua_isnil(L, 3)) {
        camera.post = {};
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    Camera3D::Post post;
    std::vector<std::string> names;
    lua::Options::unchecked(L, 3).read("effects", names);
    checkPostKeys(L, 3, names);
    const std::vector<std::string_view> effectNames(names.begin(), names.end());
    const lua::Options fields(L, 3, {kPostFields, effectNames});
    fields.read("toneMapping", post.toneMapping);
    fields.read("toneSettings", post.toneSettings);
    fields.read("agxLook", post.agxLook);
    fields.read("whitePoint", post.whitePoint);
    Camera3D::checkWhitePoint(post.whitePoint);
    lua_getfield(L, 3, "grading");
    post.grading = readGrading(L, -1);
    lua_pop(L, 1);

    const haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>();
    for (std::string& name : names) {
        Camera3D::PostEffect effect{.name = std::move(name)};
        lua_getfield(L, 3, effect.name.c_str());
        if (!lua_isnil(L, -1)) {
            readPostEffect(L, -1, renderer, effect);
        }
        lua_pop(L, 1);
        post.effects.push_back(std::move(effect));
    }

    camera.post = std::move(post);
    return 0;
}

// Every key of the table is a key of the post chain or the name of an effect that `effects` names, whose name is no key of the chain.
void Camera3DBinding::checkPostKeys(lua_State* L, int index, const std::vector<std::string>& names) {
    for (const std::string& name : names) {
        if (std::ranges::find(kPostFields, name) != kPostFields.end()) {
            throw std::runtime_error(std::format("The effect \"{}\" has the name of a key of \"post\". Add the effect with \"addPostEffect\" under another name.", name));
        }
    }

    const int table = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        lua_pop(L, 1);
        if (lua_type(L, -1) != LUA_TSTRING) {
            throw std::runtime_error("Option tables only accept string keys.");
        }

        const std::string_view key = lua_tostring(L, -1);
        if (std::ranges::find(kPostFields, key) != kPostFields.end() || std::ranges::find(names, key) != names.end()) {
            continue;
        }

        lua_pushvalue(L, -1);
        if (lua_gettable(L, table) == LUA_TTABLE) {
            throw std::runtime_error(std::format("The settings \"{}\" of \"post\" are for an effect that \"effects\" does not name. Name the effect in \"effects\" to give it settings.", key));
        }
        throw std::runtime_error(std::format("Unknown option \"{}\".{}", key, haylen::core::SimilarName::ask(key, kPostFields)));
    }
}

// The settings of an effect come from the class of the effect of the name, which reads and checks them.
haylen::graphics3d::PostSettings3D Camera3DBinding::readPostSettings(lua_State* L, int index, const haylen::graphics3d::Renderer3D& renderer, const std::string& name) {
    const std::shared_ptr<haylen::graphics3d::PostEffect3D> effect = findPostEffect(renderer, name);

    haylen::graphics3d::PostSettings3D settings = lua::PostEffects3D::read(L, index, *effect, name);
    try {
        effect->checkSettings(settings);
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument(std::format("The settings of the effect \"{}\" in \"post\" are refused. {}", name, error.what()));
    }

    return settings;
}

std::shared_ptr<haylen::graphics3d::PostEffect3D> Camera3DBinding::findPostEffect(const haylen::graphics3d::Renderer3D& renderer, const std::string& name) {
    std::shared_ptr<haylen::graphics3d::PostEffect3D> effect = renderer.findPostEffect(name);
    if (effect == nullptr) {
        throw std::runtime_error(std::format("No effect of the lens of 3D views has the name \"{}\". Add the effect with \"addPostEffect\" before a camera gives it settings.", name));
    }

    return effect;
}

// The table of an effect gives it its settings and, under `mask`, the mask of the pixels it changes. A table that holds only a mask leaves the effect with its own options, and the class of the effect reads the other keys as it reads its options.
void Camera3DBinding::readPostEffect(lua_State* L, int index, const haylen::graphics3d::Renderer3D& renderer, Camera3D::PostEffect& effect) {
    const int table = lua_absindex(L, index);
    if (!lua_istable(L, table)) {
        effect.settings = readPostSettings(L, table, renderer, effect.name);
        return;
    }

    lua_getfield(L, table, "mask");
    if (!lua_isnil(L, -1)) {
        effect.mask = readPostMask(L, -1, effect.name);
    }
    lua_pop(L, 1);

    lua_newtable(L);
    bool holdsSettings = false;
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        const bool isMask = lua_type(L, -2) == LUA_TSTRING && std::string_view(lua_tostring(L, -2)) == "mask";
        if (isMask) {
            lua_pop(L, 1);
            continue;
        }

        lua_pushvalue(L, -2);
        lua_insert(L, -2);
        lua_rawset(L, -4);
        holdsSettings = true;
    }

    if (holdsSettings || !effect.mask) {
        effect.settings = readPostSettings(L, -1, renderer, effect.name);
    } else {
        static_cast<void>(findPostEffect(renderer, effect.name));
    }
    lua_pop(L, 1);
}

// A mask takes every layer, any stencil and the pixels it covers for what its table leaves out.
Camera3D::PostMask Camera3DBinding::readPostMask(lua_State* L, int index, const std::string& name) {
    const int table = lua_absindex(L, index);
    if (!lua_istable(L, table)) {
        throw std::runtime_error(std::format("The mask of the effect \"{}\" in \"post\" must be a table with \"layers\", \"stencil\" and \"invert\".", name));
    }

    const lua::Options fields(L, table, {kMaskFields});
    Camera3D::PostMask mask;
    fields.read("layers", mask.layers);
    fields.read("invert", mask.invert);
    fields.read("stencil", mask.stencil);
    return mask;
}

// Takes the eye and the size of the view in pixels and gives the projection of the eye with the range and direction of depth of the GPU device that draws the app.
int Camera3DBinding::eyeProjectionMatrix(lua_State* L) {
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const auto eye = lua::Stack::read<Camera3D::Eye>(L, 2);
    const haylen::math::Vec2 size{lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)};
    const auto convention = haylen::graphics3d::DepthConvention3D::of(lua::Runtime::getEngine(L).getGraphics().getGpu().getCapabilities());
    lua::Stack::push(L, camera.getEyeProjectionMatrix(eye, size, convention.depthRange, convention.reversedDepth));
    return 1;
}

int Camera3DBinding::getScissor(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Camera3D>(L, 1).scissor);
    return 1;
}

int Camera3DBinding::setScissor(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const auto value = lua::Stack::read<std::optional<haylen::math::Rect2D>>(L, 3);
    if (value) {
        Camera3D::checkPart(*value);
    }

    camera.scissor = value;
    return 0;
}

int Camera3DBinding::getSamples(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Camera3D>(L, 1).samples);
    return 1;
}

// Setting `nil` gives the view the count of samples that the renderer picks for the device.
int Camera3DBinding::setSamples(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const auto value = lua::Stack::read<std::optional<int>>(L, 3);
    if (value) {
        Camera3D::checkSamples(*value);
    }

    camera.samples = value;
    return 0;
}

int Camera3DBinding::getRenderHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Camera3D>(L, 1).renderHeight);
    return 1;
}

// Setting `nil` gives the view the height of its resolution scale.
int Camera3DBinding::setRenderHeight(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const auto value = lua::Stack::read<std::optional<int>>(L, 3);
    if (value) {
        Camera3D::checkRenderHeight(*value);
    }

    camera.renderHeight = value;
    return 0;
}

int Camera3DBinding::getDynamicResolution(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Camera3D>(L, 1).dynamicResolution);
    return 1;
}

// Setting `nil` makes the views of the camera follow the scale of the adaptive quality on the screen alone.
int Camera3DBinding::setDynamicResolution(lua_State* L) {
    lua::Userdata::check<Camera3D>(L, 1).dynamicResolution = lua::Stack::read<std::optional<bool>>(L, 3);
    return 0;
}

int Camera3DBinding::ev100(lua_State* L) {
    const std::optional<Camera3D::Physical>& physical = lua::Userdata::check<Camera3D>(L, 1).physical;
    if (!physical) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, physical->getEv100());
    return 1;
}

int Camera3DBinding::getColorFormat(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Camera3D>(L, 1).colorFormat);
    return 1;
}

// Setting `nil` gives the view the format that the renderer picks for the device.
int Camera3DBinding::setColorFormat(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const auto value = lua::Stack::read<std::optional<haylen::gpu::Device::PixelFormat>>(L, 3);
    if (value) {
        Camera3D::checkColorFormat(*value);
    }

    camera.colorFormat = value;
    return 0;
}

int Camera3DBinding::lookAt(lua_State* L) {
    const auto up = lua::Stack::read<std::optional<haylen::math::Vec3>>(L, 3);
    lua::Userdata::check<Camera3D>(L, 1).lookAt(lua::Stack::read<haylen::math::Vec3>(L, 2), up.value_or(haylen::math::Vec3::up()));
    return 0;
}

// Takes the size of the view in pixels and gives the projection with the range and direction of depth of the GPU device that draws the app.
int Camera3DBinding::projectionMatrix(lua_State* L) {
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const haylen::math::Vec2 size{lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)};
    const auto convention = haylen::graphics3d::DepthConvention3D::of(lua::Runtime::getEngine(L).getGraphics().getGpu().getCapabilities());
    lua::Stack::push(L, camera.getProjectionMatrix(size, convention.depthRange, convention.reversedDepth));
    return 1;
}

int Camera3DBinding::viewArea(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Camera3D>(L, 1).getViewArea(readDestination(L, 2)));
    return 1;
}

// Gives the place of a point in the destination and its distance in front of the camera, as three numbers.
int Camera3DBinding::project(lua_State* L) {
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const haylen::math::Vec3 placed = camera.project(lua::Stack::read<haylen::math::Vec3>(L, 2), readDestination(L, 3));
    lua::Stack::push(L, placed.x);
    lua::Stack::push(L, placed.y);
    lua::Stack::push(L, placed.z);
    return 3;
}

int Camera3DBinding::unproject(lua_State* L) {
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const haylen::math::Vec2 point{lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)};
    lua::Stack::push(L, camera.unproject(point, lua::Stack::read<float>(L, 4), readDestination(L, 5)));
    return 1;
}

int Camera3DBinding::ray(lua_State* L) {
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const haylen::math::Vec2 point{lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)};
    lua::Stack::push(L, camera.getRay(point, readDestination(L, 4)));
    return 1;
}

// Returns the space that the camera sees through a rectangle with `camera:frustum(rect[, destination])`.
int Camera3DBinding::frustum(lua_State* L) {
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    lua::Stack::push(L, camera.getFrustum(lua::Stack::read<haylen::math::Rect2D>(L, 2), readDestination(L, 3)));
    return 1;
}

void Camera3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Camera3D>(L).field<&Camera3D::position>("position").field<&Camera3D::rotation>("rotation").field<&Camera3D::projection>("projection").field<&Camera3D::stereoEye>("stereoEye").checkedField<&Camera3D::fieldOfView, &Camera3D::checkFieldOfView>("fieldOfView").field<&Camera3D::fovAxis>("fovAxis").checkedField<&Camera3D::orthographicSize, &Camera3D::checkOrthographicSize>("orthographicSize").property("edges", &lua::Binding::native<&getEdges>, &lua::Binding::native<&setEdges>).field<&Camera3D::nearPlane>("nearPlane").field<&Camera3D::farPlane>("farPlane").field<&Camera3D::logarithmicDepth>("logarithmicDepth").property("physical", &lua::Binding::native<&getPhysical>, &lua::Binding::native<&setPhysical>).checkedField<&Camera3D::exposure, &Camera3D::checkExposure>("exposure").property("autoExposure", &lua::Binding::native<&getAutoExposure>, &lua::Binding::native<&setAutoExposure>).property("pathTracing", &lua::Binding::native<&getPathTracing>, &lua::Binding::native<&setPathTracing>).function("pathTracingProgress", &lua::Binding::native<&pathTracingProgress>).property("post", &lua::Binding::native<&getPost>, &lua::Binding::native<&setPost>).field<&Camera3D::obliquePlane>("obliquePlane").checkedField<&Camera3D::viewport, &Camera3D::checkPart>("viewport").property("scissor", &lua::Binding::native<&getScissor>, &lua::Binding::native<&setScissor>).field<&Camera3D::layers>("layers").field<&Camera3D::clear>("clear").field<&Camera3D::clearColor>("clearColor").property("background", &lua::Binding::native<&getBackground>, &lua::Binding::native<&setBackground>).property("environment", &lua::Binding::native<&getEnvironment>, &lua::Binding::native<&setEnvironment>).property("fog", &lua::Binding::native<&getFog>, &lua::Binding::native<&setFog>).checkedField<&Camera3D::clipPlanes, &Camera3D::checkClipPlanes>("clipPlanes").field<&Camera3D::clipMode>("clipMode").field<&Camera3D::occlusionCulling>("occlusionCulling").checkedField<&Camera3D::lodFadeDuration, &Camera3D::checkLodFadeDuration>("lodFadeDuration").field<&Camera3D::depthPrepass>("depthPrepass").field<&Camera3D::transparency>("transparency").field<&Camera3D::debugView>("debugView").field<&Camera3D::jitter>("jitter").property("antialiasing", &lua::Binding::native<&getAntialiasing>, &lua::Binding::native<&setAntialiasing>).property("samples", &lua::Binding::native<&getSamples>, &lua::Binding::native<&setSamples>).checkedField<&Camera3D::resolutionScale, &Camera3D::checkResolutionScale>("resolutionScale").property("renderHeight", &lua::Binding::native<&getRenderHeight>, &lua::Binding::native<&setRenderHeight>).property("dynamicResolution", &lua::Binding::native<&getDynamicResolution>, &lua::Binding::native<&setDynamicResolution>).field<&Camera3D::upscaling>("upscaling").checkedField<&Camera3D::sharpness, &Camera3D::checkSharpness>("sharpness").field<&Camera3D::variableRateShading>("variableRateShading").checkedField<&Camera3D::shadingRateContrast, &Camera3D::checkShadingRateContrast>("shadingRateContrast").property("colorFormat", &lua::Binding::native<&getColorFormat>, &lua::Binding::native<&setColorFormat>).field<&Camera3D::outputColorSpace>("outputColorSpace").property("screen", &lua::Binding::native<&getScreen>, &lua::Binding::native<&setScreen>).property("stereo", &lua::Binding::native<&getStereo>, &lua::Binding::native<&setStereo>).field<&Camera3D::effects>("effects").property("parameters", &lua::Binding::native<&Parameters3DBinding::getCameraCollections>, &lua::Binding::native<&Parameters3DBinding::setCameraCollections>).function("updateParameters", &lua::Binding::native<&Parameters3DBinding::updateCameraParameters>).function("removeParameters", &lua::Binding::native<&Parameters3DBinding::removeCameraParameters>).property("forward", &lua::Binding::method<&Camera3D::getForward>).property("right", &lua::Binding::method<&Camera3D::getRight>).property("up", &lua::Binding::method<&Camera3D::getUp>).property("worldMatrix", &lua::Binding::method<&Camera3D::getWorldMatrix>).property("viewMatrix", &lua::Binding::method<&Camera3D::getViewMatrix>).method<&Camera3D::getAudioListener>("audioListener").method<&Camera3D::getVerticalFieldOfView>("verticalFieldOfView").method<&Camera3D::getAppliedExposure>("appliedExposure").function("ev100", &lua::Binding::native<&ev100>).method<&Camera3D::getEyePosition>("eyePosition").method<&Camera3D::getEyeViewMatrix>("eyeViewMatrix").function("eyeProjectionMatrix", &lua::Binding::native<&eyeProjectionMatrix>).method<&Camera3D::cut>("cut").function("lookAt", &lua::Binding::native<&lookAt>).method<&Camera3D::shiftOrigin>("shiftOrigin").function("projectionMatrix", &lua::Binding::native<&projectionMatrix>).function("viewArea", &lua::Binding::native<&viewArea>).function("project", &lua::Binding::native<&project>).function("unproject", &lua::Binding::native<&unproject>).function("ray", &lua::Binding::native<&ray>).function("frustum", &lua::Binding::native<&frustum>).install();
    lua::RegisteredObjects::add<Camera3D>(L);
}

} // namespace haylen::lua::graphics3d
