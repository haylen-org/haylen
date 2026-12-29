#pragma once

#include <lua.hpp>

#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "input/InputBinding.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/ComponentEvents.hpp"
#include "nodes/NodeBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::nodes {

// What the bindings of `Pointer2D` and `Pointer3D` share: the handle of a component that hears pointers, with its state and its listeners. The class that derives from this one sets the fields of an event that its dimension tells besides, with `setSpace`.
template <typename Derived, typename Pointer> class PointerBinding {
  public:
    // Returns the pointers of a component with `pointer(component)`.
    static int create(lua_State* L) {
        lua::Userdata::emplace<Pointer>(L, lua::Userdata::check<haylen::nodes::Component>(L, 1));
        return 1;
    }

  protected:
    static void install(lua_State* L, const char* type) {
        ComponentEvents::add(L, type, &lua::Binding::native<&create>);
        // clang-format off
        lua::ClassBuilder<Pointer>(L)
            .property("component", &lua::Binding::native<&getComponent>)
            .property("hovered", &lua::Binding::native<&isHovered>)
            .property("pressed", &lua::Binding::native<&isPressed>)
            .property("dragging", &lua::Binding::native<&isDragging>)
            .function("on", &lua::Binding::native<&on>)
            .function("cancel", &lua::Binding::native<&cancel>)
            .install();
        // clang-format on
    }

  private:
    using Event = typename Pointer::Event;

    static void pushEvent(lua_State* L, const Event& event) {
        lua_createtable(L, 0, 23);
        Derived::setSpace(L, event);
        lua::Stack::push(L, event.device);
        lua_setfield(L, -2, "device");
        lua::Stack::push(L, event.id);
        lua_setfield(L, -2, "id");
        lua::Stack::push(L, event.button);
        lua_setfield(L, -2, "button");
        lua::input::InputBinding::pushModifiers(L, event.modifiers);
        lua_setfield(L, -2, "modifiers");
        NodeBinding::pushNode(L, event.node);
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
        lua::Stack::push(L, event.rotation);
        lua_setfield(L, -2, "rotation");
    }

    static int getComponent(lua_State* L) {
        ComponentBinding::push(L, lua::Userdata::check<Pointer>(L, 1).getComponent());
        return 1;
    }

    static int isHovered(lua_State* L) {
        lua::Stack::push(L, lua::Userdata::check<Pointer>(L, 1).isHovered());
        return 1;
    }

    static int isPressed(lua_State* L) {
        lua::Stack::push(L, lua::Userdata::check<Pointer>(L, 1).isPressed());
        return 1;
    }

    static int isDragging(lua_State* L) {
        lua::Stack::push(L, lua::Userdata::check<Pointer>(L, 1).isDragging());
        return 1;
    }

    static int cancel(lua_State* L) {
        lua::Userdata::check<Pointer>(L, 1).cancel();
        return 0;
    }

    static int on(lua_State* L) {
        const Pointer& pointer = lua::Userdata::check<Pointer>(L, 1);
        const auto kind = lua::Stack::read<typename Pointer::Kind>(L, 2);
        const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4);
        lua_State* main = lua::Runtime::getMainThread(L);
        // clang-format off
        auto slot = [main, function = listener.function](const Event& event) {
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
};

} // namespace haylen::lua::nodes
