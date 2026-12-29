#include "2d/graphics/NodePointers2D.hpp"

#include <algorithm>
#include <cmath>

#include "2d/graphics/DrawItem2D.hpp"
#include "2d/graphics/PointerComponent2D.hpp"
#include "haylen/graphics/GizmoDrag.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::graphics2d {

void NodePointers2D::detach() noexcept {
    contacts.clear();
    pinches.clear();
    tree = nullptr;
    hearing = false;
}

// A finger does not hover, so a component hears only the fingers that went down on it.
bool NodePointers2D::point(const ui::PointerEvent& event, math::Vec2 point, const Sorting& sorting) {
    using EventKind = ui::PointerEvent::Kind;
    if (event.kind == EventKind::Leave) {
        dropPointer(event);
        return false;
    }

    const Contact* known = find(event);
    const bool pressed = known != nullptr && known->press;
    const bool touch = event.device == ui::PointerEvent::Device::Touch;
    const bool ends = event.kind == EventKind::Up || event.kind == EventKind::Cancel;
    if (event.kind == EventKind::Wheel || (!known && ends) || (touch && !pressed && event.kind != EventKind::Down)) {
        return false;
    }

    const std::optional<PointerSpace2D::Hit> hit = findHit(point, sorting);
    if (!hit && known != nullptr && !pressed) {
        dropPointer(event);
        return false;
    }

    return handle(event, point, hit ? &*hit : nullptr);
}

void NodePointers2D::dropPointer(const ui::PointerEvent& event) {
    const Contact* known = find(event);
    if (known == nullptr) {
        return;
    }

    ui::PointerEvent ending = event;
    if (known->press) {
        ending.kind = ui::PointerEvent::Kind::Cancel;
        static_cast<void>(handle(ending, known->aim, nullptr));
    }

    ending.kind = ui::PointerEvent::Kind::Leave;
    static_cast<void>(handle(ending, {}, nullptr));
}

bool NodePointers2D::isUsingPointer(const ui::PointerEvent& event) const {
    return keepsPointer(event);
}

template <typename Pool> std::optional<std::size_t> NodePointers2D::Column<Pool>::find(std::uint32_t node) const noexcept {
    return node < indices.size() && indices[node] != nodes::ComponentStore::kAbsent ? std::optional<std::size_t>(indices[node]) : std::nullopt;
}

// The walk goes down the tree as the drawer does, parents before their children, and each node belongs to the innermost component around it that hears pointers.
std::optional<PointerSpace2D::Hit> NodePointers2D::findHit(math::Vec2 point, const Sorting& sorting) const {
    const std::shared_ptr<const nodes::ComponentType> type = shared->type.lock();
    if (!hearing || !type) {
        return std::nullopt;
    }

    tree->update();
    drawables.clear();
    shapes.clear();
    around.clear();
    Column<PointerComponent2D::Pool> pointers;
    nodes::ComponentStore& store = tree->getComponents();
    for (std::size_t place = 0; place < store.getColumnCount(); ++place) {
        const nodes::ComponentStore::Column column = store.getColumn(place);
        if (&column.pool.getType() == type.get()) {
            pointers = {.pool = static_cast<const PointerComponent2D::Pool*>(&column.pool), .indices = column.indices};
        } else if (const auto* drawable = dynamic_cast<const DrawablePool2D*>(&column.pool)) {
            drawables.push_back({.pool = drawable, .indices = column.indices});
        } else if (const auto* shape = dynamic_cast<const nodes2d::ShapePool2D*>(&column.pool)) {
            shapes.push_back({.pool = shape, .indices = column.indices});
        }
    }

    std::optional<Candidate> best;
    // clang-format off
    const auto leave = [this, &best] {
        Candidate& left = around.back();
        if (left.rank && (!best || *best->rank < *left.rank)) {
            best = std::move(left);
        }

        around.pop_back();
    };
    // clang-format on

    const std::span<const std::uint32_t> order = tree->getOrder();
    const std::span<const std::uint32_t> ends = tree->getSubtreeEnds();
    for (std::size_t place = 0; place < order.size();) {
        while (!around.empty() && around.back().end <= place) {
            leave();
        }

        const std::uint32_t node = order[place];
        const nodes2d::WorldState2D& world = tree->getWorldState(node);
        if (!world.visible) {
            place = ends[place];
            continue;
        }

        const std::optional<std::size_t> component = pointers.pool != nullptr ? pointers.find(node) : std::nullopt;
        if (const Target target = component ? pointers.pool->at(*component).target : nullptr; target && hears(*target)) {
            Candidate entered{.target = target, .end = ends[place], .node = target->node};
            if (holdsPoint(*target, node, point)) {
                entered.holds = true;
                entered.rank = getRank({.layer = world.layer, .depth = world.depth, .y = world.transform.getTranslation().y + world.sortOffset}, sorting, place);
            }

            around.push_back(std::move(entered));
        }

        if (!around.empty()) {
            meet(around.back(), node, place, point, sorting);
        }

        ++place;
    }

    while (!around.empty()) {
        leave();
    }

    return best ? std::optional(PointerSpace2D::Hit{.target = best->target, .node = best->node, .point = point}) : std::nullopt;
}

void NodePointers2D::meet(Candidate& candidate, std::uint32_t node, std::size_t place, math::Vec2 point, const Sorting& sorting) const {
    const bool content = candidate.target->shape == Pointer2D::Shape::Content;
    if (!content && !candidate.holds) {
        return;
    }

    // A node holds at most one drawable, so the first pool that holds the node is the one.
    for (const Column<DrawablePool2D>& column : drawables) {
        const std::optional<std::size_t> index = column.find(node);
        if (!index) {
            continue;
        }

        const nodes2d::WorldState2D& world = tree->getWorldState(node);
        const Rank rank = getRank(column.pool->getStanding(*index, world), sorting, place);
        if (candidate.rank && rank < *candidate.rank) {
            return;
        }

        if (content) {
            const std::optional<DrawablePool2D::Bounds> bounds = column.pool->getBounds(*index, world);
            const std::optional<math::Vec2> local = toLocal(world, point);
            if (!bounds || !local || !bounds->content.contains(*local)) {
                return;
            }

            candidate.node = tree->getNodeAt(node);
        }

        candidate.rank = rank;
        return;
    }
}

bool NodePointers2D::holdsPoint(const PointerTarget2D& target, std::uint32_t node, math::Vec2 point) const {
    if (target.shape == Pointer2D::Shape::Content) {
        return false;
    }

    if (target.shape == Pointer2D::Shape::Body) {
        // clang-format off
        return std::ranges::any_of(shapes, [node, point](const Column<nodes2d::ShapePool2D>& column) {
            const std::optional<std::size_t> index = column.find(node);
            return index && column.pool->holdsPoint(*index, point);
        });
        // clang-format on
    }

    const std::optional<math::Vec2> local = toLocal(tree->getWorldState(node), point);
    if (!local) {
        return false;
    }

    if (target.shape == Pointer2D::Shape::Circle) {
        return (*local - target.offset).getLength() <= target.size.x * 0.5F;
    }

    return math::Rect2D::fromCenter(target.offset, target.size).contains(*local);
}

std::optional<math::Vec2> NodePointers2D::toLocal(const nodes2d::WorldState2D& world, math::Vec2 point) {
    return world.transform.isInvertible() ? std::optional(world.transform.getInverse().apply(point)) : std::nullopt;
}

NodePointers2D::Rank NodePointers2D::getRank(const DrawablePool2D::Standing& standing, const Sorting& sorting, std::size_t place) noexcept {
    return {DrawItem2D::makeKey({.layer = standing.layer, .depth = standing.depth}, sorting.layerOffset, sorting.mode, standing.y), place};
}

NodePointers2D::Spot NodePointers2D::findSpot(const PointerSpace2D::Hit& hit, bool) {
    return {.target = hit.target, .node = hit.node};
}

bool NodePointers2D::hasAimTravelled(const Press& press, math::Vec2 point) const noexcept {
    return (point - press.aim).getLength() * pointsPerUnit >= kMouseSlopPoints;
}

NodePointers2D::Path NodePointers2D::makePath(const Press& press) {
    const PointerTarget2D& target = *press.target;
    if (target.drag != Pointer2D::Drag::Axis) {
        return {};
    }

    const math::Vec2 direction = target.direction.getNormalized();
    if (target.space == graphics::Gizmo::Space::World) {
        return {.axis = direction};
    }

    return {.axis = math::Transform2D::rotation(target.node.getWorldRotation()).applyVector(direction)};
}

std::optional<math::Vec2> NodePointers2D::measure(const Press& press, math::Vec2 point) {
    const math::Vec2 travel = point - press.aim;
    const float step = press.target->snap;
    if (const std::optional<math::Vec2>& axis = press.drag->path.axis) {
        return *axis * graphics::GizmoDrag::snap(math::Vec2::dot(travel, *axis), step);
    }

    return math::Vec2{graphics::GizmoDrag::snap(travel.x, step), graphics::GizmoDrag::snap(travel.y, step)};
}

void NodePointers2D::place(nodes2d::Node2D node, math::Vec2 position) {
    const nodes2d::Node2D parent = node.getParent();
    if (!parent.isValid() || parent.getWorldTransform().isInvertible()) {
        node.setWorldPosition(position);
    }
}

// The y axis points down, so the angle grows clockwise on the screen.
float NodePointers2D::getTurn(math::Vec2 from, math::Vec2 to, Plane) noexcept {
    return std::atan2(math::Vec2::cross(from, to), math::Vec2::dot(from, to));
}

} // namespace haylen::graphics2d
