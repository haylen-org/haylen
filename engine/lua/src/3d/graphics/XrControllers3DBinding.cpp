#include "3d/graphics/XrControllers3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <span>
#include <type_traits>
#include <utility>

#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "xr/SessionBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::XrControllers3D;

int XrControllers3DBinding::create(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    XrControllers3D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kFields});
        fields.read("models", options.models);
        fields.read("beams", options.beams);
        fields.read("rayLength", options.rayLength);
        fields.read("rayLayers", options.rayLayers);
        fields.read("layers", options.layers);
        fields.read("color", options.color);
        fields.read("activeColor", options.activeColor);
        fields.read("beamColor", options.beamColor);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<XrControllers3D>(L, std::make_shared<XrControllers3D>(engine.getGraphics(), engine.getJobs(), engine.getService<haylen::graphics::ImageDecoders>(), engine.getService<haylen::graphics3d::Graphics3DPlugin>().getShaders(), world, options));
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

int XrControllers3DBinding::update(lua_State* L) {
    XrControllers3D& controllers = lua::Userdata::check<XrControllers3D>(L, 1);
    haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 2);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 3);
    lua_State* previous = std::exchange(updating, L);
    try {
        controllers.update(session, camera);
    } catch (...) {
        updating = previous;
        throw;
    }

    updating = previous;
    return 0;
}

// Listens to the rays with `controllers:on(event, fn, {owner})`, where the event is `enter`, `move`, `leave`, `press` or `release`, and returns the connection.
int XrControllers3DBinding::on(lua_State* L) {
    XrControllers3D& controllers = lua::Userdata::check<XrControllers3D>(L, 1);
    const auto type = lua::Stack::read<XrControllers3D::RayEvent::Type>(L, 2);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua::Userdata::pushField(L, 1, "world");
    auto world = std::make_shared<const lua::Reference>(L, -1);
    lua_pop(L, 1);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = controllers.onRay([function = listener.function, world = std::move(world), main, type](const XrControllers3D::RayEvent& event) {
        if (event.type == type) {
            notify(*function, *world, main, event);
        }
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// A listener runs on the call that updates the controllers, whose caller hears its error, or on the main thread, which reports its error, outside one.
void XrControllers3DBinding::notify(const lua::Owners::Function& function, const lua::Reference& world, lua_State* main, const XrControllers3D::RayEvent& event) {
    lua_State* state = updating != nullptr ? updating : main;
    if (!function.push(state)) {
        return;
    }

    pushEvent(state, event, world);
    if (updating != nullptr) {
        lua_call(state, 1, 0);
        return;
    }

    lua::Runtime::protectedCall(state, 1, 0);
}

// Pushes `{type, source, button, ray, instance, hit, taken}`, whose `button` is there for a press and a release, `instance` for a ray that names a mesh, `hit` where the ray meets it and `taken` whether a panel of the world took the press.
void XrControllers3DBinding::pushEvent(lua_State* L, const XrControllers3D::RayEvent& event, const lua::Reference& world) {
    lua_createtable(L, 0, 7);
    world.push(L);
    const int worldIndex = lua_gettop(L);
    lua::Stack::push(L, event.type);
    lua_setfield(L, -3, "type");
    lua::Stack::push(L, event.source);
    lua_setfield(L, -3, "source");
    if (event.button) {
        lua::Stack::push(L, *event.button);
        lua_setfield(L, -3, "button");
    }

    lua::Stack::push(L, event.ray);
    lua_setfield(L, -3, "ray");
    if (event.instance.isValid()) {
        lua::Userdata::emplace<haylen::graphics3d::MeshInstance3D>(L, event.instance);
        lua::Userdata::setField(L, -1, "world", worldIndex);
        lua_setfield(L, -3, "instance");
    }

    if (event.hit) {
        RenderWorld3DBinding::pushHit(L, *event.hit, worldIndex);
        lua_setfield(L, -3, "hit");
    }

    lua::Stack::push(L, event.taken);
    lua_setfield(L, -3, "taken");
    lua_pop(L, 1);
}

// Each ray is `{source, ray, hit}`, where `source` is the number of its source of input, `ray` the ray in the world up to its length and `hit` what `world:raycast` reports for the first mesh it meets, absent where it meets none.
int XrControllers3DBinding::rays(lua_State* L) {
    const XrControllers3D& controllers = lua::Userdata::check<XrControllers3D>(L, 1);
    lua::Userdata::pushField(L, 1, "world");
    const int world = lua_gettop(L);
    const std::span<const XrControllers3D::Ray> all = controllers.getRays();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        const XrControllers3D::Ray& ray = all[index];
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, ray.source);
        lua_setfield(L, -2, "source");
        lua::Stack::push(L, ray.ray);
        lua_setfield(L, -2, "ray");
        if (ray.hit) {
            RenderWorld3DBinding::pushHit(L, *ray.hit, world);
            lua_setfield(L, -2, "hit");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

template <auto Member> int XrControllers3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<XrControllers3D>(L, 1).getOptions().*Member);
    return 1;
}

template <auto Member> int XrControllers3DBinding::setOption(lua_State* L) {
    XrControllers3D& controllers = lua::Userdata::check<XrControllers3D>(L, 1);
    XrControllers3D::Options options = controllers.getOptions();
    options.*Member = lua::Stack::read<std::remove_cvref_t<decltype(options.*Member)>>(L, 3);
    controllers.setOptions(options);
    return 0;
}

void XrControllers3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<XrControllers3D>(L)
        .function("update", &lua::Binding::native<&update>)
        .function("on", &lua::Binding::native<&on>)
        .property("rays", &lua::Binding::native<&rays>)
        .property("models", &lua::Binding::native<&getOption<&XrControllers3D::Options::models>>, &lua::Binding::native<&setOption<&XrControllers3D::Options::models>>)
        .property("beams", &lua::Binding::native<&getOption<&XrControllers3D::Options::beams>>, &lua::Binding::native<&setOption<&XrControllers3D::Options::beams>>)
        .property("rayLength", &lua::Binding::native<&getOption<&XrControllers3D::Options::rayLength>>, &lua::Binding::native<&setOption<&XrControllers3D::Options::rayLength>>)
        .property("rayLayers", &lua::Binding::native<&getOption<&XrControllers3D::Options::rayLayers>>, &lua::Binding::native<&setOption<&XrControllers3D::Options::rayLayers>>)
        .property("layers", &lua::Binding::native<&getOption<&XrControllers3D::Options::layers>>, &lua::Binding::native<&setOption<&XrControllers3D::Options::layers>>)
        .property("color", &lua::Binding::native<&getOption<&XrControllers3D::Options::color>>, &lua::Binding::native<&setOption<&XrControllers3D::Options::color>>)
        .property("activeColor", &lua::Binding::native<&getOption<&XrControllers3D::Options::activeColor>>, &lua::Binding::native<&setOption<&XrControllers3D::Options::activeColor>>)
        .property("beamColor", &lua::Binding::native<&getOption<&XrControllers3D::Options::beamColor>>, &lua::Binding::native<&setOption<&XrControllers3D::Options::beamColor>>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<XrControllers3D>>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
