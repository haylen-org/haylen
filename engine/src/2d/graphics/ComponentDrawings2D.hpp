#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>

#include "2d/graphics/DrawLists2DService.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics2d {

// What the components of plugins in the group `drawable2d` show, by the objects of their values. A plugin gives a component its drawing from the moment it makes the values on, before the component joins its node, so a component that comes to life through a copy, a prefab or a rollback of its tree never draws without one.
class ComponentDrawings2D final {
  public:
    // A list in the space of the node, the area that picks and pointers take, the area that the list paints when the plugin tells it, and the place of the component among the other draws beside that of its node.
    struct Drawing {
        std::shared_ptr<const DrawLists2DService::List> list{};
        math::Rect2D content{};
        math::Rect2D drawn{};
        DrawOrder2D order{};
    };

    // The drawing of one component, with the area that its list paints, worked out again only once the plugin changed the list.
    struct Entry {
        Drawing drawing{};
        std::optional<std::uint64_t> measured{};
        math::Rect2D painted{};
    };

    // Lasts while a pool makes a component, whose values may take a drawing before the pool holds them. A drawing of values that joined no node ends with the last scope.
    class MakingScope final {
      public:
        explicit MakingScope(ComponentDrawings2D& owner) noexcept : drawings(owner) {
            ++drawings.making;
        }
        ~MakingScope();

        MakingScope(const MakingScope&) = delete;
        MakingScope& operator=(const MakingScope&) = delete;

      private:
        ComponentDrawings2D& drawings;
    };

    // Shows the drawing in the component of the values. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for an object that is the values of no component that a 2D tree draws.
    void set(const void* values, Drawing drawing);

    // Returns the entry of a component that joined its pool, with the drawing that it took while its plugin made it.
    [[nodiscard]] std::shared_ptr<Entry> join(const void* values);

    // Lets go of the drawing of a component that leaves its pool.
    void leave(const void* values) noexcept;

  private:
    std::unordered_map<const void*, std::shared_ptr<Entry>> joined;
    std::unordered_map<const void*, Drawing> waiting;
    std::size_t making = 0;
};

} // namespace haylen::graphics2d
