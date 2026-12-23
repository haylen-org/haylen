#include "3d/graphics/Pointer3DBinding.hpp"

#include <lua.hpp>

#include <utility>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "input/InputBinding.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/ComponentEvents.hpp"
#include "nodes/NodeBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Pointer3D;

int Pointer3DBinding::create(lua_State* L) {
    lua::Userdata::emplace<Pointer3D>(L, lua::Userdata::check<haylen::nodes::Component>(L, 1));
    return 1;
}

void Pointer3DBinding::pushEvent(lua_State* L, const Pointer3D::Event& event) {
    lua_createtable(L, 0, 23);
    if (event.hit) {
        RenderWorld3DBinding::setHit(L, *event.hit);
    }

    lua::Stack::push(L, event.device);
    lua_setfield(L, -2, "device");
    lua::Stack::push(L, event.id);
    lua_setfield(L, -2, "id");
    lua::Stack::push(L, event.button);
    lua_setfield(L, -2, "button");
    lua::input::InputBinding::pushModifiers(L, event.modifiers);
    lua_setfield(L, -2, "modifiers");
    lua::Stack::push(L, event.ray);
    lua_setfield(L, -2, "ray");
    lua::nodes::NodeBinding::pushNode(L, event.node);
    lua_setfield(L, -2, "node");
    lua::Stack::push(L, event.point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, event.clicks);
    lua_setfield(L, -2, "clicks");
    lua::Stack::push(L, event.cancelled);
    lua_setfield(L, -2, "cancelled");
    lua::Stack::push(L, event.travel);
    lua_setfield(L, -2, "travel");
    lua::Stack::push(L, event.delta);
    lua_setfield(L, -2, "delta");
    lua::Stack::push(L, event.scale);
    lua_setfield(L, -2, "scale");
    lua::Stack::push(L, event.turn);
    lua_setfield(L, -2, "turn");
}

int Pointer3DBinding::getComponent(lua_State* L) {
    lua::nodes::ComponentBinding::push(L, lua::Userdata::check<Pointer3D>(L, 1).getComponent());
    return 1;
}

int Pointer3DBinding::isHovered(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Pointer3D>(L, 1).isHovered());
    return 1;
}

int Pointer3DBinding::isPressed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Pointer3D>(L, 1).isPressed());
    return 1;
}

int Pointer3DBinding::isDragging(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Pointer3D>(L, 1).isDragging());
    return 1;
}

int Pointer3DBinding::cancel(lua_State* L) {
    lua::Userdata::check<Pointer3D>(L, 1).cancel();
    return 0;
}

int Pointer3DBinding::on(lua_State* L) {
    const Pointer3D& pointer = lua::Userdata::check<Pointer3D>(L, 1);
    const auto kind = lua::Stack::read<Pointer3D::Kind>(L, 2);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    auto slot = [main, function = listener.function](const Pointer3D::Event& event) {
        lua::Runtime::runReporting(main, [main, &function, &event] {
            lua::Runtime::protectedRun(main, [&function, &event](lua_State* state) {
                if (function->push(state)) {
                    pushEvent(state, event);
                    lua_call(state, 1, 0);
                }
            });
        });
    };
    // clang-format on
    lua::Owners::pushConnection(L, listener, pointer.onEvent(kind, std::move(slot), {.owner = listener.lifetime}));
    return 1;
}

void Pointer3DBinding::install(lua_State* L) {
    lua::nodes::ComponentEvents::add(L, "pointer3d", &lua::Binding::native<&create>);
    // clang-format off
    lua::ClassBuilder<Pointer3D>(L)
        .property("component", &lua::Binding::native<&getComponent>)
        .property("hovered", &lua::Binding::native<&isHovered>)
        .property("pressed", &lua::Binding::native<&isPressed>)
        .property("dragging", &lua::Binding::native<&isDragging>)
        .function("on", &lua::Binding::native<&on>)
        .function("cancel", &lua::Binding::native<&cancel>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
