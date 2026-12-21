#include "2d/physics/Shapes2DService.hpp"

#include <format>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

#include "2d/physics/ContractTypes2D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics2d {

// The loan of a query holds the shape without owning it, since the shape outlives the call that lends it.
Shapes2DService::Loan::Loan(Shapes2DService& owner, const CollisionShape2D& shape) : service(owner), handle(owner.lend(std::shared_ptr<const CollisionShape2D>(std::shared_ptr<const void>(), &shape))) {}

Shapes2DService::Loan::~Loan() {
    service.release(handle);
}

HaylenHandle Shapes2DService::lend(std::shared_ptr<const CollisionShape2D> shape) {
    if (shape == nullptr) {
        return 0;
    }

    const std::scoped_lock lock(mutex);
    return entries.add({.shape = std::move(shape), .children = {}});
}

void Shapes2DService::release(HaylenHandle handle) noexcept {
    const std::scoped_lock lock(mutex);
    releaseLocked(handle);
}

std::shared_ptr<const CollisionShape2D> Shapes2DService::find(HaylenHandle handle) const {
    if (handle == 0) {
        return nullptr;
    }

    const std::scoped_lock lock(mutex);
    return findLocked(handle);
}

Shapes2DClient::Shape Shapes2DService::getShape(HaylenHandle shape) {
    const std::shared_ptr<const CollisionShape2D> found = require(shape);
    Shapes2DClient::Shape described{.kind = ContractTypes2D::toEnum<Shapes2DClient::ShapeKind>(found->getKind())};
    // clang-format off
    std::visit([&described, &found](const auto& geometry) {
        using Geometry = std::decay_t<decltype(geometry)>;
        if constexpr (std::is_same_v<Geometry, CollisionShape2D::Circle>) {
            described.radius = geometry.radius;
        } else if constexpr (std::is_same_v<Geometry, CollisionShape2D::Box>) {
            described.size = geometry.size;
        } else if constexpr (std::is_same_v<Geometry, CollisionShape2D::Capsule>) {
            described.first = geometry.first;
            described.second = geometry.second;
            described.radius = geometry.radius;
        } else if constexpr (std::is_same_v<Geometry, CollisionShape2D::Segment>) {
            described.first = geometry.first;
            described.second = geometry.second;
        } else if constexpr (std::is_same_v<Geometry, CollisionShape2D::Polygon>) {
            described.points = static_cast<std::uint32_t>(geometry.points.size());
            described.pieces = static_cast<std::uint32_t>(found->getPieces().size());
        } else if constexpr (std::is_same_v<Geometry, CollisionShape2D::Chain>) {
            described.points = static_cast<std::uint32_t>(geometry.points.size());
            described.loop = geometry.loop;
        } else {
            described.children = static_cast<std::uint32_t>(geometry.children.size());
        }
    }, found->getGeometry());
    // clang-format on
    return described;
}

// Only polygons and chains have points, so the other shapes write none.
void Shapes2DService::readPoints(HaylenHandle shape, HaylenSink points) {
    const std::shared_ptr<const CollisionShape2D> found = require(shape);
    if (const auto* polygon = std::get_if<CollisionShape2D::Polygon>(&found->getGeometry())) {
        writePoints(points, polygon->points);
    } else if (const auto* chain = std::get_if<CollisionShape2D::Chain>(&found->getGeometry())) {
        writePoints(points, chain->points);
    }
}

void Shapes2DService::readPiece(HaylenHandle shape, std::uint32_t piece, HaylenSink points) {
    const std::shared_ptr<const CollisionShape2D> found = require(shape);
    const std::vector<std::vector<math::Vec2>>& pieces = found->getPieces();
    if (piece >= pieces.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The shape has {} convex pieces, so it has no piece {}.", pieces.size(), piece));
    }

    writePoints(points, pieces[piece]);
}

// A child is lent the first time a backend reads it and stays lent while its compound does.
Shapes2DClient::Child Shapes2DService::getChild(HaylenHandle shape, std::uint32_t index) {
    const std::scoped_lock lock(mutex);
    Entry* entry = entries.find(shape);
    if (entry == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The shape {} was released or never lent.", shape));
    }

    const auto* compound = std::get_if<CollisionShape2D::Compound>(&entry->shape->getGeometry());
    const std::size_t count = compound == nullptr ? 0 : compound->children.size();
    if (index >= count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The shape has {} children, so it has no child {}.", count, index));
    }

    entry->children.resize(count);
    const CollisionShape2D::Child& child = compound->children[index];
    if (entry->children[index] == 0) {
        const HaylenHandle lent = entries.add({.shape = child.shape, .children = {}});
        entry = entries.find(shape);
        entry->children[index] = lent;
    }

    Shapes2DClient::Child described{.shape = entry->children[index], .position = child.position, .rotation = child.rotation};
    if (child.material) {
        described.material = ContractTypes2D::toContract(*child.material);
        described.ownMaterial = true;
    }
    if (child.filter) {
        described.filter = ContractTypes2D::toContract(*child.filter);
        described.ownFilter = true;
    }
    if (child.sensor) {
        described.sensor = *child.sensor ? Shapes2DClient::ChildSensor::Sensor : Shapes2DClient::ChildSensor::Solid;
    }

    return described;
}

std::shared_ptr<const CollisionShape2D> Shapes2DService::require(HaylenHandle handle) const {
    const std::scoped_lock lock(mutex);
    return findLocked(handle);
}

std::shared_ptr<const CollisionShape2D> Shapes2DService::findLocked(HaylenHandle handle) const {
    const Entry* entry = entries.find(handle);
    if (entry == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The shape {} was released or never lent.", handle));
    }

    return entry->shape;
}

void Shapes2DService::releaseLocked(HaylenHandle handle) noexcept {
    if (handle == 0) {
        return;
    }

    std::optional<Entry> removed = entries.remove(handle);
    if (!removed) {
        return;
    }

    for (const HaylenHandle child : removed->children) {
        releaseLocked(child);
    }
}

void Shapes2DService::writePoints(HaylenSink sink, const std::vector<math::Vec2>& points) {
    for (const math::Vec2 point : points) {
        ContractTypes2D::write(sink, Shapes2DClient::Point{.value = point});
    }
}

} // namespace haylen::physics2d
