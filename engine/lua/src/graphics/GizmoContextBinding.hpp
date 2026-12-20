#pragma once

#include <memory>

#include "graphics/ScriptedGizmoHandle.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::lua::graphics::ScriptedGizmoHandle::CallContext> {
    static constexpr const char* kName = "haylen.GizmoContext";
    using Storage = std::shared_ptr<haylen::lua::graphics::ScriptedGizmoHandle::CallContext>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics {

// Installs the `GizmoContext` class, what a gizmo hands the functions of a handler that `gizmo:addHandle` added: the mode, the place and the axes of the gizmo, its size, the steps of its snapping, and the geometry of the view that measures distances to handles and the travel of a drag, the same that the handles of the engine use. It works only while the call of its handler runs.
class GizmoContextBinding final {
  public:
    static void install(lua_State* L);

    // Pushes a new context object for a handler and returns its state, which the handle fills before each call.
    static std::shared_ptr<ScriptedGizmoHandle::CallContext> create(lua_State* L);

  private:
    // Returns the context at index 1 while its call runs, and throws otherwise.
    [[nodiscard]] static const ScriptedGizmoHandle::CallContext& check(lua_State* L);
    [[nodiscard]] static const haylen::graphics::GizmoView& checkView(lua_State* L);

    static int mode(lua_State* L);
    static int origin(lua_State* L);
    static int axes(lua_State* L);
    static int rotation(lua_State* L);
    static int size(lua_State* L);
    static int unit(lua_State* L);
    static int moveStep(lua_State* L);
    static int rotateStep(lua_State* L);
    static int scaleStep(lua_State* L);
    static int project(lua_State* L);
    static int ray(lua_State* L);
    static int direction(lua_State* L);
    static int unitLength(lua_State* L);
    static int pointDistance(lua_State* L);
    static int segmentDistance(lua_State* L);
    static int ringDistance(lua_State* L);
    static int ringGrabPoint(lua_State* L);
    static int axisTravel(lua_State* L);
    static int planeTravel(lua_State* L);
    static int cast(lua_State* L);
    static int axisOpacity(lua_State* L);
    static int planeOpacity(lua_State* L);
    static int snap(lua_State* L);
};

} // namespace haylen::lua::graphics
