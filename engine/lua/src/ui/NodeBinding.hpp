#pragma once

#include <memory>

#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeHandle.hpp"

struct lua_State;

namespace haylen::lua::ui {

// Installs the `UiNode` class, the handle to a node of a GUI whose properties Lua reads and writes by the names that its kind describes, so tweens animate them like the fields of a table. The handle reads as gone once its node left its GUI.
class NodeBinding final {
  public:
    struct Node {
        std::weak_ptr<haylen::ui::Gui> gui;
        haylen::ui::NodeHandle handle;
    };

    static void install(lua_State* L);
    static void push(lua_State* L, const std::shared_ptr<haylen::ui::Gui>& gui, const haylen::ui::Component& component);

  private:
    [[nodiscard]] static haylen::ui::Component& checkComponent(lua_State* L);
    [[nodiscard]] static const haylen::core::TypeDescriptor::Property& checkProperty(lua_State* L, const haylen::ui::Component& component);

    static int get(lua_State* L);
    static int set(lua_State* L);
    static int kind(lua_State* L);
    static int id(lua_State* L);
    static int callAsync(lua_State* L);
    static int emit(lua_State* L);
};

} // namespace haylen::lua::ui

namespace haylen::lua {

template <> struct Type<haylen::lua::ui::NodeBinding::Node> {
    static constexpr const char* kName = "haylen.UiNode";
    using Storage = haylen::lua::ui::NodeBinding::Node;
};

} // namespace haylen::lua
