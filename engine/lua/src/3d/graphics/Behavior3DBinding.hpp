#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/3d/graphics/Behavior3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Behavior3D> {
    static constexpr const char* kName = "haylen.Behavior3D";
    using Storage = haylen::graphics3d::Behavior3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Behavior3D` class of `haylen.graphics3d`, which controls the behavior graph of a copy of a model, and holds the functions of the module that find the nodes that a pointer selects and hovers and that add operations to the graphs.
class Behavior3DBinding final {
  public:
    static void install(lua_State* L);
    static void push(lua_State* L, const haylen::graphics3d::Behavior3D& behavior);

    // Returns the behavior of a `behavior3d` component with `behavior(component)`.
    static int create(lua_State* L);

    // Hand the behavior graphs of a render world the press and the place of a pointer with `selectNode(world, ray[, {controller, layers}])` and `hoverNode(world, ray[, {controller, layers}])`, whose ray is nil once the pointer left the world. They return `{root, node, point, distance}` for the node that took it, or nil.
    static int selectNode(lua_State* L);
    static int hoverNode(lua_State* L);

    // Adds an operation of an extension with `addBehaviorOperation(extension, name, definition[, {owner}])` and returns the connection that removes it.
    static int addOperation(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kPickFields{"controller", "layers"};
    static constexpr std::array<std::string_view, 3> kPointerFields{"controller", "point", "origin"};
    static constexpr std::array<std::string_view, 1> kOwnerFields{"owner"};

    // The pointer that presses or hovers in the world, with the layers of the camera that the person looks through.
    struct Pick {
        std::int32_t controller = 0;
        std::uint32_t layers = 0xFFFFFFFFU;
    };

    [[nodiscard]] static Pick readPick(lua_State* L, int index);
    [[nodiscard]] static haylen::graphics3d::Behavior3D::Pointer readPointer(lua_State* L, int index);
    static void pushPicked(lua_State* L, const std::optional<haylen::graphics3d::Graphics3DPlugin::PickedNode>& picked);

    // The event of the graph with the id, or an error that says why the graph has none.
    [[nodiscard]] static const haylen::nodes3d::BehaviorGraphData3D::Event& checkEvent(const haylen::graphics3d::Behavior3D& behavior, std::string_view id);

    static int getComponent(lua_State* L);
    static int getModel(lua_State* L);
    static int getGraph(lua_State* L);
    static int setGraph(lua_State* L);
    static int isPaused(lua_State* L);
    static int setPaused(lua_State* L);
    static int getProblem(lua_State* L);
    static int getTime(lua_State* L);
    static int getEvents(lua_State* L);
    static int getVariables(lua_State* L);
    static int emit(lua_State* L);
    static int on(lua_State* L);
    static int getVariable(lua_State* L);
    static int setVariable(lua_State* L);
    static int getProperty(lua_State* L);
    static int setProperty(lua_State* L);
    static int restart(lua_State* L);
    static int select(lua_State* L);
    static int hover(lua_State* L);
};

} // namespace haylen::lua::graphics3d
