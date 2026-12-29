#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/3d/graphics/Gizmo3D.hpp"
#include "haylen/graphics/Gizmo.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Gizmo3D> {
    static constexpr const char* kName = "haylen.Gizmo3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Gizmo3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Gizmo3D` class of `haylen.graphics3d`, the transform gizmo of an editor in a 3D world, which moves, rotates and scales a transform through handles that a camera shows, with the devices of the engine or the input that the app hands it, and carries the point handles and the scripted handles that scripts add for what they edit besides the transform.
class Gizmo3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a gizmo with `newGizmo([options])`, whose options are the properties of a gizmo.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 21> kFields{"world", "modes", "mode", "space", "moveAxes", "rotateAxes", "scaleAxes", "viewMove", "viewRotate", "uniformScale", "size", "hitRadius", "touchHitRadius", "snap", "snapping", "steerSpeed", "layers", "visible", "position", "rotation", "scale"};
    static constexpr std::array<std::string_view, 12> kInputFields{"pointer", "ray", "down", "start", "touch", "reported", "steer", "mode", "nextMode", "toggleSpace", "nextHandle", "snap"};
    static constexpr std::array<std::string_view, 2> kPointerFields{"touch", "destination"};
    static constexpr std::array<std::string_view, 3> kDragFields{"touch", "destination", "reported"};
    static constexpr std::array<std::string_view, 3> kAxesFields{"x", "y", "z"};
    static constexpr std::array<std::string_view, 3> kSnapFields{"move", "rotate", "scale"};
    static constexpr std::array<std::string_view, 1> kReadFields{"gamepad"};
    static constexpr std::array<std::string_view, 8> kPointHandleFields{"name", "point", "anchor", "constraint", "direction", "color", "modes", "radius"};

    // A pointer that a function of the gizmo takes: the ray of the point that two numbers give or the ray itself, and the options that follow it.
    struct Pointer {
        haylen::math::Ray3D ray{};
        std::optional<haylen::math::Vec2> point{};
        bool touch = false;
        bool reported = true;
        haylen::math::Rect2D destination{};
    };

    [[nodiscard]] static haylen::graphics3d::Gizmo3D& check(lua_State* L);
    [[nodiscard]] static haylen::graphics::Gizmo::Options readOptions(lua_State* L, const lua::Options& fields, int index, haylen::graphics::Gizmo::Options options);
    [[nodiscard]] static haylen::graphics::Gizmo::Modes readModes(lua_State* L, int index);
    static void pushModes(lua_State* L, const haylen::graphics::Gizmo::Modes& modes);
    [[nodiscard]] static haylen::graphics::Gizmo::Axes readAxes(lua_State* L, int index, std::string_view option);
    static void pushAxes(lua_State* L, const haylen::graphics::Gizmo::Axes& axes);
    [[nodiscard]] static haylen::graphics::Gizmo::Snap readSnap(lua_State* L, int index);
    static void pushSnap(lua_State* L, const haylen::graphics::Gizmo::Snap& snap);
    [[nodiscard]] static haylen::graphics::Gizmo::Input readInput(lua_State* L, int index);

    // Reads the pointer at the index: a ray, or two numbers of a point of the destination, then the options of the names.
    [[nodiscard]] static Pointer readPointer(lua_State* L, const haylen::graphics3d::Camera3D& camera, int index, lua::Table::FieldNames names = kPointerFields);
    [[nodiscard]] static haylen::graphics::GizmoView getView(const haylen::graphics3d::Camera3D& camera, const haylen::math::Rect2D& destination);

    // Pushes the name of a handle, or `nil` for none.
    static void pushHandle(lua_State* L, const haylen::graphics::GizmoHandle* handle);

    template <auto Field> static int getOption(lua_State* L) {
        lua::Stack::push(L, check(L).getGizmo().getOptions().*Field);
        return 1;
    }
    template <auto Field> static int setOption(lua_State* L) {
        haylen::graphics::Gizmo& gizmo = check(L).getGizmo();
        haylen::graphics::Gizmo::Options options = gizmo.getOptions();
        using Value = std::remove_cvref_t<decltype(options.*Field)>;
        options.*Field = lua::Stack::read<Value>(L, 3);
        gizmo.setOptions(options);
        return 0;
    }

    static int getWorld(lua_State* L);
    static int setWorld(lua_State* L);
    static int getVisible(lua_State* L);
    static int setVisible(lua_State* L);
    static int getLayers(lua_State* L);
    static int setLayers(lua_State* L);
    static int getPosition(lua_State* L);
    static int setPosition(lua_State* L);
    static int getRotation(lua_State* L);
    static int setRotation(lua_State* L);
    static int getScale(lua_State* L);
    static int setScale(lua_State* L);
    static int getMode(lua_State* L);
    static int setMode(lua_State* L);
    static int getSpace(lua_State* L);
    static int setSpace(lua_State* L);
    static int getModes(lua_State* L);
    static int setModes(lua_State* L);
    static int getMoveAxes(lua_State* L);
    static int setMoveAxes(lua_State* L);
    static int getRotateAxes(lua_State* L);
    static int setRotateAxes(lua_State* L);
    static int getScaleAxes(lua_State* L);
    static int setScaleAxes(lua_State* L);
    static int getSnap(lua_State* L);
    static int setSnap(lua_State* L);
    static int isDragging(lua_State* L);
    static int isSteering(lua_State* L);
    static int getHeld(lua_State* L);
    static int getHovered(lua_State* L);
    static int getFocus(lua_State* L);
    static int readInputTable(lua_State* L);
    static int update(lua_State* L);
    static int draw(lua_State* L);
    static int hit(lua_State* L);
    static int hover(lua_State* L);
    static int press(lua_State* L);
    static int drag(lua_State* L);
    static int release(lua_State* L);
    static int focusNext(lua_State* L);
    static int steer(lua_State* L);
    static int nextMode(lua_State* L);
    static int addPointHandle(lua_State* L);
    static int addHandle(lua_State* L);
    // Pushes the table of the user value of the gizmo at index 1 that keeps the handlers of its scripted handles and their contexts, made the first time.
    static void pushHandlers(lua_State* L);
    static int removeHandle(lua_State* L);
};

} // namespace haylen::lua::graphics3d
