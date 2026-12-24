#include "graphics/ScriptedGizmoHandle.hpp"

#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics {

using haylen::graphics::GizmoMode;
using haylen::graphics::GizmoPiece;

ScriptedGizmoHandle::ScriptedGizmoHandle(lua_State* L, int handlerIndex, int contextIndex, std::string handleName, const haylen::graphics::Gizmo::Modes& handleModes, std::shared_ptr<CallContext> shared) : state(lua::Runtime::getMainThread(L)), handler(L, handlerIndex), contextObject(L, contextIndex), name(std::move(handleName)), modes(handleModes), call(std::move(shared)) {}

ScriptedGizmoHandle::Entry::Entry(CallContext& target, const Context& context) : call(target), before(target) {
    call.values = context;
    call.view = context.view != nullptr ? std::optional(*context.view) : std::nullopt;
    call.active = true;
}

ScriptedGizmoHandle::Entry::Entry(CallContext& target) : call(target), before(target) {
    call.view.reset();
    call.active = true;
}

ScriptedGizmoHandle::Entry::~Entry() {
    if (before.active) {
        call = before;
    } else {
        call.active = false;
    }
}

bool ScriptedGizmoHandle::isHandler(lua_State* L, int index) const {
    const int absolute = lua_absindex(L, index);
    if (!handler.push(L)) {
        return false;
    }

    const bool same = lua_rawequal(L, -1, absolute) != 0;
    lua_pop(L, 1);
    return same;
}

bool ScriptedGizmoHandle::isShown(GizmoMode mode) const noexcept {
    switch (mode) {
    case GizmoMode::Move:
        return modes.move;
    case GizmoMode::Rotate:
        return modes.rotate;
    case GizmoMode::Scale:
        return modes.scale;
    }

    return false;
}

bool ScriptedGizmoHandle::pushCall(lua_State* L, const char* field) const {
    if (!handler.push(L)) {
        return false;
    }

    lua_getfield(L, -1, field);
    lua_remove(L, -2);
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        return false;
    }

    if (!contextObject.push(L)) {
        lua_pop(L, 1);
        return false;
    }

    return true;
}

// A handler without `opacity` shows fully in the modes it names.
float ScriptedGizmoHandle::getOpacity(const Context& context) const {
    if (!isShown(context.mode)) {
        return 0.0F;
    }

    float opacity = 1.0F;
    const Entry entry(*call, context);
    // clang-format off
    lua::Runtime::protectedRun(state, [this, &opacity](lua_State* L) {
        if (!pushCall(L, "opacity")) {
            return;
        }

        lua_call(L, 1, 1);
        opacity = lua::Stack::read<float>(L, -1);
        lua_pop(L, 1);
        if (!std::isfinite(opacity) || opacity < 0.0F || opacity > 1.0F) {
            throw std::runtime_error(std::format("The \"opacity\" of the gizmo handle \"{}\" must return a number from 0 to 1.", name));
        }
    });
    // clang-format on
    return opacity;
}

std::optional<float> ScriptedGizmoHandle::getDistance(const Context& context, const haylen::math::Ray3D& ray) const {
    std::optional<float> distance;
    const Entry entry(*call, context);
    // clang-format off
    lua::Runtime::protectedRun(state, [this, &distance, &ray](lua_State* L) {
        if (!pushCall(L, "distance")) {
            return;
        }

        lua::Stack::push(L, ray);
        lua_call(L, 2, 1);
        distance = lua::Stack::read<std::optional<float>>(L, -1);
        lua_pop(L, 1);
        if (distance && (!std::isfinite(*distance) || *distance < 0.0F)) {
            throw std::runtime_error(std::format("The \"distance\" of the gizmo handle \"{}\" must return a number of 0 or more, or nil.", name));
        }
    });
    // clang-format on
    return distance;
}

std::optional<haylen::math::Vec2> ScriptedGizmoHandle::getGrabPoint(const Context& context) const {
    std::optional<haylen::math::Vec2> point;
    const Entry entry(*call, context);
    // clang-format off
    lua::Runtime::protectedRun(state, [this, &point](lua_State* L) {
        if (!pushCall(L, "grabPoint")) {
            return;
        }

        lua_call(L, 1, 1);
        point = lua::Stack::read<std::optional<haylen::math::Vec2>>(L, -1);
        lua_pop(L, 1);
    });
    // clang-format on
    return point;
}

void ScriptedGizmoHandle::begin(const Context& context, const haylen::math::Ray3D& ray, bool steered) {
    const Entry entry(*call, context);
    // clang-format off
    lua::Runtime::protectedRun(state, [this, &ray, steered](lua_State* L) {
        if (!pushCall(L, "begin")) {
            return;
        }

        lua::Stack::push(L, ray);
        lua_pushboolean(L, steered ? 1 : 0);
        lua_call(L, 3, 0);
    });
    // clang-format on
}

// A handler reports a change by returning `true` from `drag`.
bool ScriptedGizmoHandle::drag(const Context& context, const haylen::math::Ray3D& ray) {
    bool changed = false;
    const Entry entry(*call, context);
    // clang-format off
    lua::Runtime::protectedRun(state, [this, &changed, &ray](lua_State* L) {
        if (!pushCall(L, "drag")) {
            return;
        }

        lua::Stack::push(L, ray);
        lua_call(L, 2, 1);
        changed = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
    });
    // clang-format on
    return changed;
}

// The handler hears the end of a drag through `finish`, since `end` is a word of Lua, and its context is closed then.
void ScriptedGizmoHandle::end() {
    const Entry entry(*call);
    // clang-format off
    lua::Runtime::protectedRun(state, [this](lua_State* L) {
        if (!pushCall(L, "finish")) {
            return;
        }

        lua_call(L, 1, 0);
    });
    // clang-format on
}

void ScriptedGizmoHandle::draw(const Context& context, State handleState, float opacity, std::vector<GizmoPiece>& pieces) const {
    const Entry entry(*call, context);
    // clang-format off
    lua::Runtime::protectedRun(state, [this, handleState, opacity, &pieces](lua_State* L) {
        if (!pushCall(L, "draw")) {
            return;
        }

        lua::Stack::push(L, handleState);
        lua_pushnumber(L, opacity);
        lua_call(L, 3, 1);
        if (lua_isnil(L, -1)) {
            lua_pop(L, 1);
            return;
        }

        if (!lua_istable(L, -1)) {
            throw std::runtime_error(std::format("The \"draw\" of the gizmo handle \"{}\" must return a list of pieces, or nil.", name));
        }

        const int list = lua_gettop(L);
        const lua_Integer count = luaL_len(L, list);
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_geti(L, list, item);
            pieces.push_back(readPiece(L));
            lua_pop(L, 1);
        }

        lua_pop(L, 1);
    });
    // clang-format on
}

GizmoPiece ScriptedGizmoHandle::readPiece(lua_State* L) {
    if (!lua_istable(L, -1)) {
        throw std::runtime_error("Each piece that the \"draw\" of a gizmo handle returns must be a table with its \"shape\", \"transform\", \"color\" and \"tube\".");
    }

    const int index = lua_gettop(L);
    const lua::Options fields(L, index, {kPieceFields});
    GizmoPiece piece{};
    fields.read("shape", piece.shape);
    fields.read("transform", piece.transform);
    fields.read("color", piece.color);
    fields.read("tube", piece.tube);
    return piece;
}

} // namespace haylen::lua::graphics
