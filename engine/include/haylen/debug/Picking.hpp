#pragma once

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::debug {

// Picks what the app draws under a press on the screen, for the selection of the inspector in development, and follows where the selected thing draws. Whatever draws things that the app can edit offers each of them while a pick or a selection is active, by a tag that names it: the renderer of 2D offers sprites and the nodes of trees, the renderer of 3D the mesh instances of its worlds and the nodes of 3D that own them, and every other drawer, the ones of plugins too, offers its own the same way. The frame after a press finds the hit that draws over the others, and the selection then takes its placement every frame it draws.
class Picking final {
  public:
    // Names a thing that draws: an owner, such as an object of the app, and an item inside it, such as the key of a node of a tree, or 0 for the owner itself.
    struct Tag {
        std::uint64_t owner = 0;
        std::uint64_t item = 0;

        friend bool operator==(const Tag&, const Tag&) = default;
    };

    // Where a thing draws and what moves it: the position, rotation and scale that the app edits, the transform from the space of that position to the design units of the screen, and the corners of what it draws on the screen.
    struct Placement {
        math::Vec2 position{};
        float rotation = 0.0F;
        math::Vec2 scale{1.0F, 1.0F};
        math::Transform2D frame{};
        std::array<math::Vec2, 4> outline{};
    };

    // Where a thing of 3D draws: its transform in the space of its parent, which the app edits, the matrix that takes that space to the world, the box that bounds what it draws in its own space, and the view of the camera that draws it, the matrix from the world to clip space, with depth from 0 at the near plane to 1 at the far plane, over the area of the view in the design units of the screen. A thing that nothing moves shows its box without a gizmo.
    struct Placement3D {
        math::Mat4 transform = math::Mat4::identity();
        math::Mat4 parent = math::Mat4::identity();
        math::Box3D bounds{};
        math::Mat4 viewProjection = math::Mat4::identity();
        math::Rect2D area{};
        bool movable = true;
    };

    // Moves the things of 3D that a drawer offers, which hands itself over with each of them.
    class Mover3D {
      public:
        virtual ~Mover3D() = default;

        // Gives the thing of the tag the transform in the space of its parent, as the gizmo of the selection left it.
        virtual void move(const Tag& tag, const math::Mat4& transform) = 0;
    };

    // Which of two hits draws over the other: a canvas or a view of 3D of a higher order over a lower one, a later canvas over an earlier one and a higher layer over a lower one, while of two hits of 2D of the same depth the one offered later draws over the other, of two hits of 3D of the same depth the nearer one, and a hit of 2D draws over a hit of 3D of the same depth.
    struct Depth {
        int canvasOrder = 0;
        std::size_t canvas = 0;
        int layer = 0;

        friend auto operator<=>(const Depth&, const Depth&) = default;
    };

    // Looks for what draws under the point of the screen, in design units, through the draws of the next frame.
    void request(math::Vec2 point) noexcept;

    // Starts a frame: a pick that was requested looks for its hit through the draws of this frame, and the selection waits for its placement.
    void beginFrame() noexcept;

    // Whether the draws of this frame offer themselves, which they do while a pick looks for its hit or a selection follows its thing.
    [[nodiscard]] bool isActive() const noexcept {
        return searching.has_value() || selected.has_value();
    }

    // Whether a pick looks for its hit in this frame, so the drawers record what their tags name.
    [[nodiscard]] bool isSearching() const noexcept {
        return searching.has_value();
    }

    // Offers a thing that draws in this frame, which becomes the hit when its outline holds the point of the pick and it draws over the hit before it, and the placement of the selection when its tag is the selected one.
    void offer(const Tag& tag, const Placement& placement, const Depth& depth) noexcept;

    // Offers a thing of 3D that draws in this frame, which becomes the hit when the drawer found it under the point of the pick, at the distance along the ray of the view through that point, and it draws over the hit before it, and the placement of the selection when its tag is the selected one. The mover takes the transform of a selection that is movable until the next frame starts.
    void offer(const Tag& tag, const Placement3D& placement, const Depth& depth, std::optional<float> distance, Mover3D& mover) noexcept;

    // The point of the screen, in design units, that a pick looks under in this frame.
    [[nodiscard]] const std::optional<math::Vec2>& getSearchPoint() const noexcept {
        return searching;
    }

    // The owner of the tags of an object, which its address names while it lives.
    [[nodiscard]] static std::uint64_t ownerOf(const void* address) noexcept;

    // Ends the search of the frame and returns whether a pick looked for its hit, with the tag of the hit, or no tag when nothing drew under the point.
    [[nodiscard]] bool takeResult(std::optional<Tag>& hit) noexcept;

    void select(const Tag& tag) noexcept;
    void clear() noexcept;
    [[nodiscard]] const std::optional<Tag>& getSelected() const noexcept {
        return selected;
    }

    // Where the selection drew in this frame, or nothing while it did not draw, as a thing of 2D or of 3D.
    [[nodiscard]] const std::optional<Placement>& getPlacement() const noexcept {
        return placement;
    }
    [[nodiscard]] const std::optional<Placement3D>& getPlacement3D() const noexcept {
        return placement3D;
    }

    // Gives the selection of 3D that drew in this frame another transform in the space of its parent, through what offered it. Does nothing for a selection that did not draw or that nothing moves, and throws what its mover throws.
    void move(const math::Mat4& transform);

  private:
    // A hit of the search, with the depth that ranks it and, for a hit of 3D, its distance along the ray of the pick.
    struct Hit {
        Tag tag;
        Depth depth;
        std::optional<float> distance{};
    };

    std::optional<math::Vec2> requested;
    std::optional<math::Vec2> searching;
    std::optional<Hit> best;
    std::optional<Tag> selected;
    std::optional<Placement> placement;
    std::optional<Placement3D> placement3D;

    // What offered the placement of 3D of this frame.
    Mover3D* mover3D = nullptr;
};

} // namespace haylen::debug
