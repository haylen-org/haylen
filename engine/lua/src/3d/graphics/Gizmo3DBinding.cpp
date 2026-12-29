#include "3d/graphics/Gizmo3DBinding.hpp"

#include <lua.hpp>
#include <optional>

#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "graphics/GizmoContextBinding.hpp"
#include "graphics/GizmoPointHandleBinding.hpp"
#include "graphics/ScriptedGizmoHandle.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics::Gizmo;
using haylen::graphics::GizmoMode;
using haylen::graphics::GizmoPointHandle;
using haylen::graphics3d::Camera3D;
using haylen::graphics3d::Gizmo3D;
using haylen::lua::graphics::ScriptedGizmoHandle;

Gizmo3D& Gizmo3DBinding::check(lua_State* L) {
    return lua::Userdata::check<Gizmo3D>(L, 1);
}

// The mode takes the first mode of the list when the table names the list without a mode, so a gizmo that only rotates needs no mode of its own.
Gizmo::Options Gizmo3DBinding::readOptions(lua_State* L, const lua::Options& fields, int index, Gizmo::Options options) {
    lua_getfield(L, index, "modes");
    const bool hasModes = !lua_isnil(L, -1);
    if (hasModes) {
        options.modes = readModes(L, lua_gettop(L));
    }
    lua_pop(L, 1);

    lua_getfield(L, index, "mode");
    const bool hasMode = !lua_isnil(L, -1);
    lua_pop(L, 1);
    if (hasModes && !hasMode) {
        options.mode = options.modes.move ? GizmoMode::Move : (options.modes.rotate ? GizmoMode::Rotate : GizmoMode::Scale);
    }

    fields.read("mode", options.mode);
    fields.read("space", options.space);
    for (const auto& [name, axes] : {std::pair{"moveAxes", &options.moveAxes}, std::pair{"rotateAxes", &options.rotateAxes}, std::pair{"scaleAxes", &options.scaleAxes}}) {
        lua_getfield(L, index, name);
        if (!lua_isnil(L, -1)) {
            *axes = readAxes(L, lua_gettop(L), name);
        }
        lua_pop(L, 1);
    }

    fields.read("viewMove", options.viewMove);
    fields.read("viewRotate", options.viewRotate);
    fields.read("uniformScale", options.uniformScale);
    fields.read("size", options.size);
    fields.read("hitRadius", options.hitRadius);
    fields.read("touchHitRadius", options.touchHitRadius);
    lua_getfield(L, index, "snap");
    if (!lua_isnil(L, -1)) {
        options.snap = readSnap(L, lua_gettop(L));
    }
    lua_pop(L, 1);

    fields.read("snapping", options.snapping);
    fields.read("steerSpeed", options.steerSpeed);
    return options;
}

Gizmo::Modes Gizmo3DBinding::readModes(lua_State* L, int index) {
    lua::Table::requireType(L, "modes", LUA_TTABLE);
    Gizmo::Modes modes{.move = false, .rotate = false, .scale = false};
    const lua_Integer count = luaL_len(L, index);
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_geti(L, index, item);
        GizmoMode mode = GizmoMode::Move;
        lua::Table::readValue(L, "modes", mode);
        lua_pop(L, 1);
        modes.move = modes.move || mode == GizmoMode::Move;
        modes.rotate = modes.rotate || mode == GizmoMode::Rotate;
        modes.scale = modes.scale || mode == GizmoMode::Scale;
    }

    return modes;
}

void Gizmo3DBinding::pushModes(lua_State* L, const Gizmo::Modes& modes) {
    lua_createtable(L, 3, 0);
    lua_Integer item = 0;
    for (const auto& [shown, mode] : {std::pair{modes.move, GizmoMode::Move}, std::pair{modes.rotate, GizmoMode::Rotate}, std::pair{modes.scale, GizmoMode::Scale}}) {
        if (shown) {
            lua::Stack::push(L, mode);
            lua_rawseti(L, -2, ++item);
        }
    }
}

Gizmo::Axes Gizmo3DBinding::readAxes(lua_State* L, int index, std::string_view option) {
    lua::Table::requireType(L, option, LUA_TTABLE);
    const lua::Options fields(L, index, {kAxesFields});
    Gizmo::Axes axes{};
    fields.read("x", axes.x);
    fields.read("y", axes.y);
    fields.read("z", axes.z);
    return axes;
}

void Gizmo3DBinding::pushAxes(lua_State* L, const Gizmo::Axes& axes) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, axes.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, axes.y);
    lua_setfield(L, -2, "y");
    lua::Stack::push(L, axes.z);
    lua_setfield(L, -2, "z");
}

Gizmo::Snap Gizmo3DBinding::readSnap(lua_State* L, int index) {
    lua::Table::requireType(L, "snap", LUA_TTABLE);
    const lua::Options fields(L, index, {kSnapFields});
    Gizmo::Snap snap{};
    fields.read("move", snap.move);
    fields.read("rotate", snap.rotate);
    fields.read("scale", snap.scale);
    return snap;
}

void Gizmo3DBinding::pushSnap(lua_State* L, const Gizmo::Snap& snap) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, snap.move);
    lua_setfield(L, -2, "move");
    lua::Stack::push(L, snap.rotate);
    lua_setfield(L, -2, "rotate");
    lua::Stack::push(L, snap.scale);
    lua_setfield(L, -2, "scale");
}

Gizmo::Input Gizmo3DBinding::readInput(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kInputFields});
    Gizmo::Input input{};
    fields.read("pointer", input.pointer);
    fields.read("ray", input.ray);
    fields.read("down", input.down);
    fields.read("start", input.start);
    fields.read("touch", input.touch);
    fields.read("reported", input.reported);
    fields.read("steer", input.steer);
    fields.read("mode", input.mode);
    fields.read("nextMode", input.nextMode);
    fields.read("toggleSpace", input.toggleSpace);
    fields.read("nextHandle", input.nextHandle);
    fields.read("snap", input.snap);
    return input;
}

Gizmo3DBinding::Pointer Gizmo3DBinding::readPointer(lua_State* L, const Camera3D& camera, int index, lua::Table::FieldNames names) {
    Pointer pointer{};
    int options = index + 1;
    if (lua::Converter<haylen::math::Ray3D>::is(L, index)) {
        pointer.ray = lua::Stack::read<haylen::math::Ray3D>(L, index);
    } else {
        pointer.point = haylen::math::Vec2{static_cast<float>(luaL_checknumber(L, index)), static_cast<float>(luaL_checknumber(L, index + 1))};
        options = index + 2;
    }

    std::optional<haylen::math::Rect2D> destination;
    if (!lua_isnoneornil(L, options)) {
        luaL_checktype(L, options, LUA_TTABLE);
        const lua::Options fields(L, options, {names});
        fields.read("touch", pointer.touch);
        fields.read("destination", destination);
        fields.read("reported", pointer.reported);
    }

    pointer.destination = destination ? *destination : lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getVisibleRect();
    if (pointer.point) {
        pointer.ray = getView(camera, pointer.destination).getRay(*pointer.point);
    }

    return pointer;
}

haylen::graphics::GizmoView Gizmo3DBinding::getView(const Camera3D& camera, const haylen::math::Rect2D& destination) {
    return Gizmo3D::getView(camera, destination);
}

void Gizmo3DBinding::pushHandle(lua_State* L, const haylen::graphics::GizmoHandle* handle) {
    if (handle == nullptr) {
        lua_pushnil(L);
        return;
    }

    lua::Stack::push(L, handle->getName());
}

int Gizmo3DBinding::create(lua_State* L) {
    Gizmo::Options options{};
    std::optional<lua::Options> fields;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        fields = lua::Options(L, 1, {kFields});
        options = readOptions(L, *fields, 1, options);
    }

    const auto gizmo = std::make_shared<Gizmo3D>(lua::Runtime::getEngine(L).getGraphics(), options);
    lua::Userdata::emplace<Gizmo3D>(L, gizmo);
    const int created = lua_gettop(L);
    if (!fields) {
        return 1;
    }

    haylen::math::Transform3D transform = gizmo->getGizmo().getTransform();
    fields->read("position", transform.position);
    fields->read("rotation", transform.rotation);
    fields->read("scale", transform.scale);
    gizmo->getGizmo().setTransform(transform);

    bool visible = true;
    std::uint32_t layers = gizmo->getLayers();
    fields->read("visible", visible);
    fields->read("layers", layers);
    gizmo->setVisible(visible);
    gizmo->setLayers(layers);
    lua_getfield(L, 1, "world");
    if (!lua_isnil(L, -1)) {
        gizmo->setWorld(lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, -1));
        lua::Userdata::setField(L, created, "world", lua_gettop(L));
    }
    lua_pop(L, 1);
    return 1;
}

int Gizmo3DBinding::getWorld(lua_State* L) {
    static_cast<void>(check(L));
    lua::Userdata::pushField(L, 1, "world");
    return 1;
}

int Gizmo3DBinding::setWorld(lua_State* L) {
    Gizmo3D& gizmo = check(L);
    gizmo.setWorld(lua_isnil(L, 3) ? nullptr : lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 3));
    lua::Userdata::setField(L, 1, "world", 3);
    return 0;
}

int Gizmo3DBinding::getVisible(lua_State* L) {
    lua::Stack::push(L, check(L).isVisible());
    return 1;
}

int Gizmo3DBinding::setVisible(lua_State* L) {
    check(L).setVisible(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Gizmo3DBinding::getLayers(lua_State* L) {
    lua::Stack::push(L, check(L).getLayers());
    return 1;
}

int Gizmo3DBinding::setLayers(lua_State* L) {
    check(L).setLayers(lua::Stack::read<std::uint32_t>(L, 3));
    return 0;
}

int Gizmo3DBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getGizmo().getTransform().position);
    return 1;
}

int Gizmo3DBinding::setPosition(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    haylen::math::Transform3D transform = gizmo.getTransform();
    transform.position = lua::Stack::read<haylen::math::Vec3>(L, 3);
    gizmo.setTransform(transform);
    return 0;
}

int Gizmo3DBinding::getRotation(lua_State* L) {
    lua::Stack::push(L, check(L).getGizmo().getTransform().rotation);
    return 1;
}

int Gizmo3DBinding::setRotation(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    haylen::math::Transform3D transform = gizmo.getTransform();
    transform.rotation = lua::Stack::read<haylen::math::Quat>(L, 3).getNormalized();
    gizmo.setTransform(transform);
    return 0;
}

int Gizmo3DBinding::getScale(lua_State* L) {
    lua::Stack::push(L, check(L).getGizmo().getTransform().scale);
    return 1;
}

int Gizmo3DBinding::setScale(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    haylen::math::Transform3D transform = gizmo.getTransform();
    transform.scale = lua::Stack::read<haylen::math::Vec3>(L, 3);
    gizmo.setTransform(transform);
    return 0;
}

int Gizmo3DBinding::getMode(lua_State* L) {
    lua::Stack::push(L, check(L).getGizmo().getMode());
    return 1;
}

int Gizmo3DBinding::setMode(lua_State* L) {
    check(L).getGizmo().setMode(lua::Stack::read<GizmoMode>(L, 3));
    return 0;
}

int Gizmo3DBinding::getSpace(lua_State* L) {
    lua::Stack::push(L, check(L).getGizmo().getSpace());
    return 1;
}

int Gizmo3DBinding::setSpace(lua_State* L) {
    check(L).getGizmo().setSpace(lua::Stack::read<Gizmo::Space>(L, 3));
    return 0;
}

int Gizmo3DBinding::getModes(lua_State* L) {
    pushModes(L, check(L).getGizmo().getOptions().modes);
    return 1;
}

// A list of modes that leaves out the mode that shows moves to the first mode of the list.
int Gizmo3DBinding::setModes(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    Gizmo::Options options = gizmo.getOptions();
    lua_pushvalue(L, 3);
    options.modes = readModes(L, lua_gettop(L));
    lua_pop(L, 1);
    const bool offered = (options.mode == GizmoMode::Move && options.modes.move) || (options.mode == GizmoMode::Rotate && options.modes.rotate) || (options.mode == GizmoMode::Scale && options.modes.scale);
    if (!offered) {
        options.mode = options.modes.move ? GizmoMode::Move : (options.modes.rotate ? GizmoMode::Rotate : GizmoMode::Scale);
    }

    gizmo.setOptions(options);
    return 0;
}

int Gizmo3DBinding::getMoveAxes(lua_State* L) {
    pushAxes(L, check(L).getGizmo().getOptions().moveAxes);
    return 1;
}

int Gizmo3DBinding::setMoveAxes(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    Gizmo::Options options = gizmo.getOptions();
    lua_pushvalue(L, 3);
    options.moveAxes = readAxes(L, lua_gettop(L), "moveAxes");
    lua_pop(L, 1);
    gizmo.setOptions(options);
    return 0;
}

int Gizmo3DBinding::getRotateAxes(lua_State* L) {
    pushAxes(L, check(L).getGizmo().getOptions().rotateAxes);
    return 1;
}

int Gizmo3DBinding::setRotateAxes(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    Gizmo::Options options = gizmo.getOptions();
    lua_pushvalue(L, 3);
    options.rotateAxes = readAxes(L, lua_gettop(L), "rotateAxes");
    lua_pop(L, 1);
    gizmo.setOptions(options);
    return 0;
}

int Gizmo3DBinding::getScaleAxes(lua_State* L) {
    pushAxes(L, check(L).getGizmo().getOptions().scaleAxes);
    return 1;
}

int Gizmo3DBinding::setScaleAxes(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    Gizmo::Options options = gizmo.getOptions();
    lua_pushvalue(L, 3);
    options.scaleAxes = readAxes(L, lua_gettop(L), "scaleAxes");
    lua_pop(L, 1);
    gizmo.setOptions(options);
    return 0;
}

int Gizmo3DBinding::getSnap(lua_State* L) {
    pushSnap(L, check(L).getGizmo().getOptions().snap);
    return 1;
}

int Gizmo3DBinding::setSnap(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    Gizmo::Options options = gizmo.getOptions();
    lua_pushvalue(L, 3);
    options.snap = readSnap(L, lua_gettop(L));
    lua_pop(L, 1);
    gizmo.setOptions(options);
    return 0;
}

int Gizmo3DBinding::isDragging(lua_State* L) {
    lua::Stack::push(L, check(L).getGizmo().isDragging());
    return 1;
}

int Gizmo3DBinding::isSteering(lua_State* L) {
    lua::Stack::push(L, check(L).getGizmo().isSteering());
    return 1;
}

int Gizmo3DBinding::getHeld(lua_State* L) {
    pushHandle(L, check(L).getGizmo().getHeld());
    return 1;
}

int Gizmo3DBinding::getHovered(lua_State* L) {
    pushHandle(L, check(L).getGizmo().getHovered());
    return 1;
}

int Gizmo3DBinding::getFocus(lua_State* L) {
    pushHandle(L, check(L).getGizmo().getFocus());
    return 1;
}

// Gives the input of the default bindings of the devices as the table that `update` takes, so an app can change a part of it before it hands it over.
int Gizmo3DBinding::readInputTable(lua_State* L) {
    static_cast<void>(check(L));
    std::size_t gamepad = 1;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kReadFields});
        fields.read("gamepad", gamepad);
    }
    if (gamepad < 1 || gamepad > haylen::input::Input::kMaxGamepads) {
        throw std::invalid_argument("The option \"gamepad\" of a gizmo counts the gamepads from 1.");
    }

    const Gizmo::Input input = Gizmo::readInput(lua::Runtime::getEngine(L).getService<haylen::input::Input>(), {.gamepad = gamepad - 1});
    lua_createtable(L, 0, 12);
    lua::Stack::push(L, input.pointer);
    lua_setfield(L, -2, "pointer");
    lua::Stack::push(L, input.down);
    lua_setfield(L, -2, "down");
    lua::Stack::push(L, input.start);
    lua_setfield(L, -2, "start");
    lua::Stack::push(L, input.touch);
    lua_setfield(L, -2, "touch");
    lua::Stack::push(L, input.reported);
    lua_setfield(L, -2, "reported");
    lua::Stack::push(L, input.steer);
    lua_setfield(L, -2, "steer");
    lua::Stack::push(L, input.mode);
    lua_setfield(L, -2, "mode");
    lua::Stack::push(L, input.nextMode);
    lua_setfield(L, -2, "nextMode");
    lua::Stack::push(L, input.toggleSpace);
    lua_setfield(L, -2, "toggleSpace");
    lua::Stack::push(L, input.nextHandle);
    lua_setfield(L, -2, "nextHandle");
    lua::Stack::push(L, input.snap);
    lua_setfield(L, -2, "snap");
    return 1;
}

// Follows the input of a frame with `update(camera, dt[, input[, destination]])`, from the default bindings of the devices without an input table, and returns whether a handle changed what it changes.
int Gizmo3DBinding::update(lua_State* L) {
    Gizmo3D& gizmo = check(L);
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    const auto deltaTime = static_cast<float>(luaL_checknumber(L, 3));
    const Gizmo::Input input = lua_isnoneornil(L, 4) ? Gizmo::readInput(lua::Runtime::getEngine(L).getService<haylen::input::Input>(), {}) : readInput(L, 4);
    lua::Stack::push(L, gizmo.update(camera, Camera3DBinding::readDestination(L, 5), input, deltaTime));
    return 1;
}

int Gizmo3DBinding::draw(lua_State* L) {
    Gizmo3D& gizmo = check(L);
    gizmo.draw(lua::Userdata::check<Camera3D>(L, 2), Camera3DBinding::readDestination(L, 3));
    return 0;
}

int Gizmo3DBinding::hit(lua_State* L) {
    const Gizmo& gizmo = check(L).getGizmo();
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    const Pointer pointer = readPointer(L, camera, 3);
    pushHandle(L, gizmo.hit(getView(camera, pointer.destination), pointer.ray, pointer.touch));
    return 1;
}

// Hovers the handle under a pointer, or none with `hover(camera)` and no pointer.
int Gizmo3DBinding::hover(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    if (lua_isnoneornil(L, 3)) {
        gizmo.hover(getView(camera, lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getVisibleRect()), std::nullopt, false);
        return 0;
    }

    const Pointer pointer = readPointer(L, camera, 3);
    gizmo.hover(getView(camera, pointer.destination), pointer.ray, pointer.touch);
    return 0;
}

int Gizmo3DBinding::press(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    const Pointer pointer = readPointer(L, camera, 3);
    const haylen::graphics::GizmoView view = getView(camera, pointer.destination);
    lua::Stack::push(L, pointer.point ? gizmo.press(view, *pointer.point, pointer.touch) : gizmo.press(view, pointer.ray, pointer.touch));
    return 1;
}

int Gizmo3DBinding::drag(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    const Pointer pointer = readPointer(L, camera, 3, kDragFields);
    const haylen::graphics::GizmoView view = getView(camera, pointer.destination);
    lua::Stack::push(L, pointer.point ? gizmo.drag(view, *pointer.point, pointer.reported) : gizmo.drag(view, pointer.ray));
    return 1;
}

int Gizmo3DBinding::release(lua_State* L) {
    check(L).getGizmo().release();
    return 0;
}

int Gizmo3DBinding::focusNext(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    const auto step = static_cast<int>(luaL_optinteger(L, 3, 1));
    gizmo.focusNext(getView(camera, Camera3DBinding::readDestination(L, 4)), step);
    return 0;
}

int Gizmo3DBinding::steer(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    const haylen::math::Vec2 travel{static_cast<float>(luaL_checknumber(L, 3)), static_cast<float>(luaL_checknumber(L, 4))};
    lua::Stack::push(L, gizmo.steer(getView(camera, Camera3DBinding::readDestination(L, 5)), travel));
    return 1;
}

int Gizmo3DBinding::nextMode(lua_State* L) {
    check(L).getGizmo().nextMode();
    return 0;
}

// The modes of a point handle default to every mode, so it shows whatever the gizmo shows.
int Gizmo3DBinding::addPointHandle(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kPointHandleFields});
    GizmoPointHandle::Options options{};
    fields.read("name", options.name);
    fields.read("point", options.point);
    fields.read("anchor", options.anchor);
    fields.read("constraint", options.constraint);
    fields.read("direction", options.direction);
    fields.read("color", options.color);
    fields.read("radius", options.radius);
    lua_getfield(L, 2, "modes");
    if (!lua_isnil(L, -1)) {
        options.modes = readModes(L, lua_gettop(L));
    }
    lua_pop(L, 1);

    const auto handle = std::make_shared<GizmoPointHandle>(options);
    gizmo.addHandle(handle);
    lua::Userdata::emplace<GizmoPointHandle>(L, handle);
    return 1;
}

// A handler needs `distance`, `drag` and `draw`, without which nothing reaches or shows it, and its other functions are optional. The handler and its context live in the user value of the gizmo object, so the handle holds them weakly.
int Gizmo3DBinding::addHandle(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    luaL_checktype(L, 2, LUA_TTABLE);
    // The handler is a table of the app, which may hold fields of its own, so only its name and functions are read.
    lua_getfield(L, 2, "name");
    const std::string name = lua_isstring(L, -1) != 0 ? lua::Stack::read<std::string>(L, -1) : std::string();
    lua_pop(L, 1);
    if (name.empty()) {
        throw std::invalid_argument("A gizmo handler needs a \"name\" that no other handle of the gizmo takes.");
    }

    for (const char* field : {"distance", "drag", "draw"}) {
        lua_getfield(L, 2, field);
        const bool function = lua_isfunction(L, -1);
        lua_pop(L, 1);
        if (!function) {
            throw std::invalid_argument("The gizmo handler \"" + name + "\" needs the functions \"distance\", \"drag\" and \"draw\".");
        }
    }

    Gizmo::Modes modes{};
    lua_getfield(L, 2, "modes");
    if (!lua_isnil(L, -1)) {
        modes = readModes(L, lua_gettop(L));
    }
    lua_pop(L, 1);

    const std::shared_ptr<ScriptedGizmoHandle::CallContext> call = lua::graphics::GizmoContextBinding::create(L);
    const int context = lua_gettop(L);
    gizmo.addHandle(std::make_shared<ScriptedGizmoHandle>(L, 2, context, name, modes, call));

    pushHandlers(L);
    lua_pushvalue(L, 2);
    lua_pushvalue(L, context);
    lua_rawset(L, -3);
    lua_pushvalue(L, 2);
    return 1;
}

void Gizmo3DBinding::pushHandlers(lua_State* L) {
    if (lua_getiuservalue(L, 1, 1) == LUA_TTABLE) {
        return;
    }

    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setiuservalue(L, 1, 1);
}

// Takes a point handle or the handler table of a scripted handle.
int Gizmo3DBinding::removeHandle(lua_State* L) {
    Gizmo& gizmo = check(L).getGizmo();
    if (!lua_istable(L, 2)) {
        lua::Stack::push(L, gizmo.removeHandle(lua::Userdata::check<GizmoPointHandle>(L, 2)));
        return 1;
    }

    const haylen::graphics::GizmoHandle* found = nullptr;
    for (const std::shared_ptr<haylen::graphics::GizmoHandle>& handle : gizmo.getHandles()) {
        const auto* scripted = dynamic_cast<const ScriptedGizmoHandle*>(handle.get());
        if (scripted != nullptr && scripted->isHandler(L, 2)) {
            found = scripted;
            break;
        }
    }

    const bool removed = found != nullptr && gizmo.removeHandle(*found);
    pushHandlers(L);
    lua_pushvalue(L, 2);
    lua_pushnil(L);
    lua_rawset(L, -3);
    lua_pop(L, 1);
    lua::Stack::push(L, removed);
    return 1;
}

void Gizmo3DBinding::install(lua_State* L) {
    lua::graphics::GizmoPointHandleBinding::install(L);
    lua::graphics::GizmoContextBinding::install(L);
    // clang-format off
    lua::ClassBuilder<Gizmo3D>(L)
        .property("world", &lua::Binding::native<&getWorld>, &lua::Binding::native<&setWorld>)
        .property("visible", &lua::Binding::native<&getVisible>, &lua::Binding::native<&setVisible>)
        .property("layers", &lua::Binding::native<&getLayers>, &lua::Binding::native<&setLayers>)
        .property("position", &lua::Binding::native<&getPosition>, &lua::Binding::native<&setPosition>)
        .property("rotation", &lua::Binding::native<&getRotation>, &lua::Binding::native<&setRotation>)
        .property("scale", &lua::Binding::native<&getScale>, &lua::Binding::native<&setScale>)
        .property("mode", &lua::Binding::native<&getMode>, &lua::Binding::native<&setMode>)
        .property("space", &lua::Binding::native<&getSpace>, &lua::Binding::native<&setSpace>)
        .property("modes", &lua::Binding::native<&getModes>, &lua::Binding::native<&setModes>)
        .property("moveAxes", &lua::Binding::native<&getMoveAxes>, &lua::Binding::native<&setMoveAxes>)
        .property("rotateAxes", &lua::Binding::native<&getRotateAxes>, &lua::Binding::native<&setRotateAxes>)
        .property("scaleAxes", &lua::Binding::native<&getScaleAxes>, &lua::Binding::native<&setScaleAxes>)
        .property("viewMove", &lua::Binding::native<&getOption<&Gizmo::Options::viewMove>>, &lua::Binding::native<&setOption<&Gizmo::Options::viewMove>>)
        .property("viewRotate", &lua::Binding::native<&getOption<&Gizmo::Options::viewRotate>>, &lua::Binding::native<&setOption<&Gizmo::Options::viewRotate>>)
        .property("uniformScale", &lua::Binding::native<&getOption<&Gizmo::Options::uniformScale>>, &lua::Binding::native<&setOption<&Gizmo::Options::uniformScale>>)
        .property("size", &lua::Binding::native<&getOption<&Gizmo::Options::size>>, &lua::Binding::native<&setOption<&Gizmo::Options::size>>)
        .property("hitRadius", &lua::Binding::native<&getOption<&Gizmo::Options::hitRadius>>, &lua::Binding::native<&setOption<&Gizmo::Options::hitRadius>>)
        .property("touchHitRadius", &lua::Binding::native<&getOption<&Gizmo::Options::touchHitRadius>>, &lua::Binding::native<&setOption<&Gizmo::Options::touchHitRadius>>)
        .property("snap", &lua::Binding::native<&getSnap>, &lua::Binding::native<&setSnap>)
        .property("snapping", &lua::Binding::native<&getOption<&Gizmo::Options::snapping>>, &lua::Binding::native<&setOption<&Gizmo::Options::snapping>>)
        .property("steerSpeed", &lua::Binding::native<&getOption<&Gizmo::Options::steerSpeed>>, &lua::Binding::native<&setOption<&Gizmo::Options::steerSpeed>>)
        .property("dragging", &lua::Binding::native<&isDragging>)
        .property("steering", &lua::Binding::native<&isSteering>)
        .property("held", &lua::Binding::native<&getHeld>)
        .property("hovered", &lua::Binding::native<&getHovered>)
        .property("focus", &lua::Binding::native<&getFocus>)
        .function("readInput", &lua::Binding::native<&readInputTable>)
        .function("update", &lua::Binding::native<&update>)
        .function("draw", &lua::Binding::native<&draw>)
        .function("hit", &lua::Binding::native<&hit>)
        .function("hover", &lua::Binding::native<&hover>)
        .function("press", &lua::Binding::native<&press>)
        .function("drag", &lua::Binding::native<&drag>)
        .function("release", &lua::Binding::native<&release>)
        .function("focusNext", &lua::Binding::native<&focusNext>)
        .function("steer", &lua::Binding::native<&steer>)
        .function("nextMode", &lua::Binding::native<&nextMode>)
        .function("addPointHandle", &lua::Binding::native<&addPointHandle>)
        .function("addHandle", &lua::Binding::native<&addHandle>)
        .function("removeHandle", &lua::Binding::native<&removeHandle>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Gizmo3D>>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
