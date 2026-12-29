#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "2d/graphics/PointerSpace2D.hpp"
#include "2d/graphics/PointerTarget2D.hpp"
#include "haylen/2d/graphics/DrawablePool2D.hpp"
#include "haylen/2d/graphics/Pointer2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/nodes/ShapePool2D.hpp"
#include "haylen/2d/nodes/WorldState2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/PointerWorld.hpp"
#include "haylen/nodes/ScreenPointers.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "nodes/PointerClock.hpp"
#include "nodes/PointerContacts.hpp"

namespace haylen::graphics2d {

// The pointers over the nodes of a tree with `pointer2d` components. It finds the component that draws over the others under a point of the world, by a walk of the tree that only a pointer that presses, moves or rests over a canvas of the tree asks for.
class NodePointers2D final : public nodes::PointerWorld, public nodes::PointerContacts<NodePointers2D, PointerSpace2D> {
  public:
    // What the pointers of every tree share: the type of the component, the pointers of the screen, null in an app without them, and the time.
    struct Shared {
        std::weak_ptr<const nodes::ComponentType> type{};
        nodes::ScreenPointers* screen = nullptr;
        std::shared_ptr<nodes::PointerClock> clock = std::make_shared<nodes::PointerClock>();
    };

    // How a canvas sorts what it draws of the tree.
    struct Sorting {
        Renderer2D::SortMode mode = Renderer2D::SortMode::Layer;
        int layerOffset = 0;
    };

    NodePointers2D(const std::shared_ptr<Shared>& services, nodes2d::NodeTree2D& owner) noexcept : PointerContacts(services->clock), shared(services), tree(&owner) {}

    // Whether a component of the tree hears pointers, without which no canvas of it casts one.
    void setHearing(bool value) noexcept {
        hearing = value;
    }
    [[nodiscard]] bool isHearing() const noexcept {
        return hearing;
    }

    // Keeps the points of the screen in a unit of the world where the tree shows, by which an aim without a place on the screen travels.
    void setPointsPerUnit(float value) noexcept {
        pointsPerUnit = value;
    }

    // Lets go of the tree, which ends before the views that show it may.
    void detach() noexcept;

    // Hands the nodes a pointer at a point of the world, and returns whether a component took it. A component that took a press holds every later event of that pointer until it is released, wherever it goes.
    bool point(const ui::PointerEvent& event, math::Vec2 point, const Sorting& sorting);

    // Finds the component over the others that hears a pointer at a point of the world, with the node that the pointer meets.
    [[nodiscard]] std::optional<PointerSpace2D::Hit> findHit(math::Vec2 point, const Sorting& sorting) const;

    [[nodiscard]] bool hasPointers() const noexcept override {
        return !contacts.empty();
    }
    [[nodiscard]] bool isUsingPointer(const ui::PointerEvent& event) const override;
    void dropPointer(const ui::PointerEvent& event) override;

  private:
    friend class nodes::PointerContacts<NodePointers2D, PointerSpace2D>;

    // The place of a draw among those of a canvas, the later of two equal ones over the other.
    using Rank = std::pair<std::uint64_t, std::size_t>;

    // A component on the way down the tree, with the end of its subtree in the order of the tree, whether its own shape holds the point, and the draw over the others that it met there.
    struct Candidate {
        Target target{};
        std::size_t end = 0;
        bool holds = false;
        std::optional<Rank> rank{};
        nodes2d::Node2D node{};
    };

    // The components of one type of the tree by the index of the node.
    template <typename Pool> struct Column {
        const Pool* pool = nullptr;
        std::span<const std::uint32_t> indices{};

        [[nodiscard]] std::optional<std::size_t> find(std::uint32_t node) const noexcept;
    };

    // Whether the shape that a component names, a rectangle, a circle or the body of its node, holds the point.
    [[nodiscard]] bool holdsPoint(const PointerTarget2D& target, std::uint32_t node, math::Vec2 point) const;
    [[nodiscard]] static std::optional<math::Vec2> toLocal(const nodes2d::WorldState2D& world, math::Vec2 point);
    [[nodiscard]] static Rank getRank(const DrawablePool2D::Standing& standing, const Sorting& sorting, std::size_t place) noexcept;

    // Meets what a node draws: its content for a component that takes that for its shape, and only its place among the draws for one with a shape of its own.
    void meet(Candidate& candidate, std::uint32_t node, std::size_t place, math::Vec2 point, const Sorting& sorting) const;

    [[nodiscard]] static Spot findSpot(const PointerSpace2D::Hit& hit, bool pressing);
    [[nodiscard]] bool hasAimTravelled(const Press& press, math::Vec2 point) const noexcept;
    [[nodiscard]] static Path makePath(const Press& press);
    [[nodiscard]] static std::optional<math::Vec2> measure(const Press& press, math::Vec2 point);

    // Moves a node, or leaves one under a parent scaled to nothing where it is, which has no place to go to.
    static void place(nodes2d::Node2D node, math::Vec2 position);
    [[nodiscard]] static Plane facePinch(const Press&, math::Vec2) noexcept {
        return {};
    }
    [[nodiscard]] static std::optional<math::Vec2> cast(math::Vec2 aim, Plane, math::Vec2) noexcept {
        return aim;
    }
    [[nodiscard]] static float getTurn(math::Vec2 from, math::Vec2 to, Plane plane) noexcept;
    static void describeAim(Pointer2D::Event&, math::Vec2, const PointerSpace2D::Hit*) noexcept {}

    // The origin of a 2D world never moves.
    [[nodiscard]] static int getShift() noexcept {
        return 0;
    }
    static void catchUp(Pointer2D::Event&, int) noexcept {}
    static void feedHover(const Contact&) noexcept {}
    static void feedClick(const Contact&, const Spot&, math::Vec2) noexcept {}

    std::shared_ptr<Shared> shared;
    nodes2d::NodeTree2D* tree;
    bool hearing = false;
    float pointsPerUnit = 1.0F;

    // The pools that a walk reads and the components around the node that it stands at, whose storage the next walk reuses.
    mutable std::vector<Column<DrawablePool2D>> drawables;
    mutable std::vector<Column<nodes2d::ShapePool2D>> shapes;
    mutable std::vector<Candidate> around;
};

} // namespace haylen::graphics2d
