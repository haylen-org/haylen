#include "3d/graphics/DebugDraw3DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::DebugDraw3D;

// Each drawer keeps one object of its drawing, which reaches the drawing of the view that the drawer fills only during the call, so a drawer allocates nothing in a frame. The function leaves with its owner.
haylen::graphics3d::Renderer3D::DebugDrawer DebugDraw3DBinding::makeDrawer(lua_State* L, int function, int owner) {
    auto callback = std::make_shared<lua::Owners::Function>(L, function, owner);
    lua::Userdata::emplace<Target>(L);
    auto object = std::make_shared<lua::Reference>(L, -1);
    lua_pop(L, 1);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    return [callback, object, main](DebugDraw3D& draw) {
        if (!callback->push(main)) {
            return;
        }

        object->push(main);
        Target& target = lua::Userdata::check<Target>(main, -1);
        target.draw = &draw;
        try {
            lua::Runtime::protectedCall(main, 1, 0);
        } catch (...) {
            target.draw = nullptr;
            throw;
        }

        target.draw = nullptr;
    };
    // clang-format on
}

DebugDraw3D& DebugDraw3DBinding::check(lua_State* L) {
    const Target& target = lua::Userdata::check<Target>(L, 1);
    if (target.draw == nullptr) {
        throw std::runtime_error("A debug drawing of 3D draws only during the call of its drawer. Draw in the function that \"graphics3d.addDebugDrawer\" calls.");
    }

    return *target.draw;
}

// The options at the index, whose names the fields accept, give the thickness in points of the screen and whether surfaces hide the lines, which start at 2 and on.
DebugDraw3D::Style DebugDraw3DBinding::readStyle(lua_State* L, int index, lua::Table::FieldNames accepted) {
    DebugDraw3D::Style style;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {accepted})) {
        fields->read("thickness", style.thickness);
        fields->read("depthTest", style.depthTest);
    }

    if (!(style.thickness > 0.0F)) {
        throw std::runtime_error("The option \"thickness\" of a debug drawing of 3D must be a number of points above 0.");
    }

    return style;
}

// Draws a line with `draw:line(from, to, color[, {thickness, depthTest}])`.
int DebugDraw3DBinding::line(lua_State* L) {
    DebugDraw3D& draw = check(L);
    draw.drawLine(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<math::Color>(L, 4), readStyle(L, 5, kStyleFields));
    return 0;
}

// The world that the view shows, as `draw.world`.
int DebugDraw3DBinding::getWorld(lua_State* L) {
    std::shared_ptr<haylen::graphics3d::RenderWorld3D> world = check(L).getWorld();
    if (world) {
        lua::Userdata::emplace<haylen::graphics3d::RenderWorld3D>(L, std::move(world));
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// Draws a box with `draw:box(center, halfExtents, color[, {thickness, depthTest, rotation, transform}])`, along the axes of the world unless a rotation turns it or a matrix takes its corners.
int DebugDraw3DBinding::box(lua_State* L) {
    DebugDraw3D& draw = check(L);
    std::optional<math::Quat> rotation;
    std::optional<math::Mat4> transform;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 5, {kBoxFields})) {
        fields->read("rotation", rotation);
        fields->read("transform", transform);
    }

    if (rotation && transform) {
        throw std::runtime_error("A box of a debug drawing of 3D takes the option \"rotation\" or the option \"transform\", not both. Turn the box in the matrix of \"transform\".");
    }

    const math::Vec3 center = lua::Stack::read<math::Vec3>(L, 2);
    const math::Vec3 halfExtents = lua::Stack::read<math::Vec3>(L, 3);
    const math::Color color = lua::Stack::read<math::Color>(L, 4);
    const DebugDraw3D::Style style = readStyle(L, 5, kBoxFields);
    if (transform) {
        draw.drawBox({center - halfExtents, center + halfExtents}, *transform, color, style);
    } else {
        draw.drawBox(center, halfExtents, rotation.value_or(math::Quat::identity()), color, style);
    }

    return 0;
}

// Draws a sphere with `draw:sphere(center, radius, color[, {thickness, depthTest}])`.
int DebugDraw3DBinding::sphere(lua_State* L) {
    DebugDraw3D& draw = check(L);
    draw.drawSphere(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<float>(L, 3), lua::Stack::read<math::Color>(L, 4), readStyle(L, 5, kStyleFields));
    return 0;
}

// Draws a circle with `draw:circle(center, normal, radius, color[, {thickness, depthTest}])`.
int DebugDraw3DBinding::circle(lua_State* L) {
    DebugDraw3D& draw = check(L);
    draw.drawCircle(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<math::Color>(L, 5), readStyle(L, 6, kStyleFields));
    return 0;
}

// Draws a capsule with `draw:capsule(from, to, radius, color[, {thickness, depthTest}])` between the centers of its caps.
int DebugDraw3DBinding::capsule(lua_State* L) {
    DebugDraw3D& draw = check(L);
    draw.drawCapsule(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<math::Color>(L, 5), readStyle(L, 6, kStyleFields));
    return 0;
}

// Draws a cylinder with `draw:cylinder(from, to, radius, color[, {thickness, depthTest}])` between the centers of its ends.
int DebugDraw3DBinding::cylinder(lua_State* L) {
    DebugDraw3D& draw = check(L);
    draw.drawCylinder(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<math::Color>(L, 5), readStyle(L, 6, kStyleFields));
    return 0;
}

// Draws an arrow with `draw:arrow(from, to, color[, {thickness, depthTest}])`.
int DebugDraw3DBinding::arrow(lua_State* L) {
    DebugDraw3D& draw = check(L);
    draw.drawArrow(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<math::Color>(L, 4), readStyle(L, 5, kStyleFields));
    return 0;
}

// Draws a label with `draw:text(position, text, color[, {size}])`, centered above the point over every surface, with its size in points of the screen.
int DebugDraw3DBinding::text(lua_State* L) {
    DebugDraw3D& draw = check(L);
    float size = DebugDraw3D::kLabelSize;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 5, {kTextFields})) {
        fields->read("size", size);
    }

    if (!(size > 0.0F)) {
        throw std::runtime_error("The option \"size\" of a label of a debug drawing of 3D must be a number of points above 0.");
    }

    draw.drawText(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<std::string_view>(L, 3), size, lua::Stack::read<math::Color>(L, 4));
    return 0;
}

void DebugDraw3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<Target>(L)
        .property("world", &lua::Binding::native<&getWorld>)
        .function("line", &lua::Binding::native<&line>)
        .function("box", &lua::Binding::native<&box>)
        .function("sphere", &lua::Binding::native<&sphere>)
        .function("circle", &lua::Binding::native<&circle>)
        .function("capsule", &lua::Binding::native<&capsule>)
        .function("cylinder", &lua::Binding::native<&cylinder>)
        .function("arrow", &lua::Binding::native<&arrow>)
        .function("text", &lua::Binding::native<&text>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
