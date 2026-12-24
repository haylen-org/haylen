#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/graphics/Gizmo.hpp"
#include "haylen/graphics/GizmoHandle.hpp"
#include "haylen/graphics/GizmoMode.hpp"
#include "haylen/graphics/GizmoPiece.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "toolkit/WeakReference.hpp"

namespace haylen::lua::graphics {

// A handle of a gizmo that a script answers: the functions of its handler table measure, grab, drag and draw it, with the same contract as the handles of the engine, so a script adds a handle of any shape for what it edits, such as the range of a light or the cone of a spot. It holds the handler and its context weakly, because the gizmo object keeps them in its user value, so a handler that refers back to its gizmo keeps nothing alive. Every call runs in a protected call on the main thread, and a failure raises from the call of the gizmo that reached the handle.
class ScriptedGizmoHandle final : public haylen::graphics::GizmoHandle {
  public:
    // What the gizmo hands the handler in one call, which the `GizmoContext` object of the handler reads while the call runs.
    struct CallContext {
        haylen::graphics::GizmoHandle::Context values{};
        std::optional<haylen::graphics::GizmoView> view{};
        bool active = false;
    };

    // Takes the handler table and the context object at their indexes, with the name and the modes that the handler gives.
    ScriptedGizmoHandle(lua_State* L, int handlerIndex, int contextIndex, std::string handleName, const haylen::graphics::Gizmo::Modes& handleModes, std::shared_ptr<CallContext> shared);

    // Whether the table at the index is the handler of this handle.
    [[nodiscard]] bool isHandler(lua_State* L, int index) const;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return name;
    }
    [[nodiscard]] float getOpacity(const Context& context) const override;
    [[nodiscard]] std::optional<float> getDistance(const Context& context, const haylen::math::Ray3D& ray) const override;
    [[nodiscard]] std::optional<haylen::math::Vec2> getGrabPoint(const Context& context) const override;
    void begin(const Context& context, const haylen::math::Ray3D& ray, bool steered) override;
    bool drag(const Context& context, const haylen::math::Ray3D& ray) override;
    void end() override;
    void draw(const Context& context, State handleState, float opacity, std::vector<haylen::graphics::GizmoPiece>& pieces) const override;

  private:
    static constexpr std::array<std::string_view, 4> kPieceFields{"shape", "transform", "color", "tube"};

    // Opens the context of a call for the handler and closes it when the call ends, also on a failure. A call inside another one, which a handler makes as it asks the gizmo for something, gives the outer one its context back.
    class Entry final {
      public:
        Entry(CallContext& target, const Context& context);
        // Opens the context of a call that the gizmo hands no view, the end of a drag, with the values of the call before it.
        explicit Entry(CallContext& target);
        ~Entry();

        Entry(const Entry&) = delete;
        Entry& operator=(const Entry&) = delete;

      private:
        CallContext& call;
        CallContext before;
    };

    [[nodiscard]] bool isShown(haylen::graphics::GizmoMode mode) const noexcept;

    // Pushes the function of the handler under the field and its context object, and returns whether the handler has that function.
    [[nodiscard]] bool pushCall(lua_State* L, const char* field) const;

    // Reads the piece of the table on the top of the stack.
    [[nodiscard]] static haylen::graphics::GizmoPiece readPiece(lua_State* L);

    lua_State* state;
    lua::WeakReference handler;
    lua::WeakReference contextObject;
    std::string name;
    haylen::graphics::Gizmo::Modes modes;
    std::shared_ptr<CallContext> call;
};

} // namespace haylen::lua::graphics
