#include "2d/physics/BodyEvents2DBinding.hpp"

#include <lua.hpp>

#include <utility>

#include "2d/physics/BodyComponent2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/ComponentEvents.hpp"
#include "nodes/NodeBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::physics2d {

using haylen::physics2d::BodyEvents2D;

void BodyEvents2DBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&create>);
    lua_setfield(L, -2, "bodyEvents");
}

int BodyEvents2DBinding::create(lua_State* L) {
    lua::Userdata::emplace<BodyEvents2D>(L, lua::Userdata::check<haylen::nodes::Component>(L, 1));
    return 1;
}

void BodyEvents2DBinding::pushEvent(lua_State* L, const BodyEvents2D::Event& event) {
    const bool sensed = event.kind == BodyEvents2D::Kind::SensorBegin || event.kind == BodyEvents2D::Kind::SensorEnd;
    if (sensed) {
        lua_createtable(L, 0, 5);
        Physics2DBinding::pushChild(L, event.contact.firstShape);
        lua_setfield(L, -2, "firstShape");
        Physics2DBinding::pushChild(L, event.contact.secondShape);
        lua_setfield(L, -2, "secondShape");
    } else {
        Physics2DBinding::pushContact(L, event.contact);
    }

    BodyComponent2DBinding::pushHandle(L, event.contact.first);
    lua_setfield(L, -2, "body");
    BodyComponent2DBinding::pushHandle(L, event.contact.second);
    lua_setfield(L, -2, "other");
    if (event.node.isValid()) {
        lua::nodes::NodeBinding::pushNode(L, event.node);
        lua_setfield(L, -2, "node");
    }
}

int BodyEvents2DBinding::getComponent(lua_State* L) {
    lua::nodes::ComponentBinding::push(L, lua::Userdata::check<BodyEvents2D>(L, 1).getComponent());
    return 1;
}

int BodyEvents2DBinding::on(lua_State* L) {
    const BodyEvents2D& events = lua::Userdata::check<BodyEvents2D>(L, 1);
    const auto kind = lua::Stack::read<BodyEvents2D::Kind>(L, 2);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    auto slot = [main, function = listener.function](const BodyEvents2D::Event& event) {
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
    lua::Owners::pushConnection(L, listener, events.onEvent(kind, std::move(slot), {.owner = listener.lifetime}));
    return 1;
}

void BodyEvents2DBinding::install(lua_State* L) {
    lua::nodes::ComponentEvents::add(L, "body2d", &lua::Binding::native<&create>);
    lua::ClassBuilder<BodyEvents2D>(L).property("component", &lua::Binding::native<&getComponent>).function("on", &lua::Binding::native<&on>).install();
}

} // namespace haylen::lua::physics2d
