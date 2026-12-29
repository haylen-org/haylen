#include "2d/physics/Shapes2DService.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

#include "2d/physics/ContractTypes2D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::physics2d {

// The loan of a query holds the shape without owning it, since the shape outlives the call that lends it.
Shapes2DService::Loan::Loan(Shapes2DService& owner, const CollisionShape2D& shape) : service(owner), handle(owner.lend(std::shared_ptr<const CollisionShape2D>(std::shared_ptr<const void>(), &shape))) {}

Shapes2DService::Loan::~Loan() {
    service.endLoan(handle);
}

Shapes2DService::~Shapes2DService() {
    stop();
}

void Shapes2DService::stop() noexcept {
    const std::scoped_lock lock(mutex);
    std::vector<HaylenHandle> made;
    // clang-format off
    entries.forEach([&made](HaylenHandle handle, const Entry& entry) {
        if (entry.made) {
            made.push_back(handle);
        }
    });
    // clang-format on
    std::ranges::for_each(made, [this](HaylenHandle handle) { endLoanLocked(handle); });
    owners.reset();
}

HaylenHandle Shapes2DService::lend(std::shared_ptr<const CollisionShape2D> shape) {
    if (shape == nullptr) {
        return 0;
    }

    const std::scoped_lock lock(mutex);
    return entries.add({.shape = std::move(shape)});
}

void Shapes2DService::endLoan(HaylenHandle handle) noexcept {
    const std::scoped_lock lock(mutex);
    endLoanLocked(handle);
}

std::shared_ptr<const CollisionShape2D> Shapes2DService::find(HaylenHandle handle) const {
    if (handle == 0) {
        return nullptr;
    }

    const std::scoped_lock lock(mutex);
    return findLocked(handle);
}

HaylenHandle Shapes2DService::create(HaylenOwner owner, const Shapes2DClient::Options& options) {
    const core::Lifetime lifetime = owners->toLifetime(owner);
    std::shared_ptr<const CollisionShape2D> shape = core::ContractError::asInvalidResult([&] { return CollisionShape2D::make(toGeometry(options)); });
    HaylenHandle handle = 0;
    {
        const std::scoped_lock lock(mutex);
        handle = entries.add({.shape = std::move(shape), .made = true});
    }

    const core::Connection ending = lifetime.onEnd([this, handle] { endLoan(handle); });
    const std::scoped_lock lock(mutex);
    entries.find(handle)->ending = ending;
    return handle;
}

void Shapes2DService::release(HaylenHandle shape) {
    const std::scoped_lock lock(mutex);
    static_cast<void>(findLocked(shape));
    if (!entries.find(shape)->made) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The engine lent the shape {}, so it ends the loan itself. Release only the shapes that \"create\" made.", shape));
    }

    endLoanLocked(shape);
}

CollisionShape2D::Geometry Shapes2DService::toGeometry(const Shapes2DClient::Options& options) const {
    // clang-format off
    const auto readPoints = [&options] {
        std::vector<math::Vec2> points;
        points.reserve(options.points.size());
        for (const HaylenVec2 point : options.points) {
            points.push_back(core::ContractValues::fromC(point));
        }

        return points;
    };
    // clang-format on

    switch (core::ContractEnums::convert<CollisionShape2D::Kind>(options.kind, "kind of a shape")) {
    case CollisionShape2D::Kind::Circle:
        return CollisionShape2D::Circle{.radius = options.radius};
    case CollisionShape2D::Kind::Box:
        return CollisionShape2D::Box{.size = options.size};
    case CollisionShape2D::Kind::Capsule:
        return CollisionShape2D::Capsule{.first = options.first, .second = options.second, .radius = options.radius};
    case CollisionShape2D::Kind::Segment:
        return CollisionShape2D::Segment{.first = options.first, .second = options.second};
    case CollisionShape2D::Kind::Polygon:
        return CollisionShape2D::Polygon{.points = readPoints()};
    case CollisionShape2D::Kind::Chain:
        return CollisionShape2D::Chain{.points = readPoints(), .loop = options.loop, .ghosts = options.ghosts ? std::optional(CollisionShape2D::Chain::Ghosts{.before = options.before, .after = options.after}) : std::nullopt};
    case CollisionShape2D::Kind::Compound:
        break;
    }

    CollisionShape2D::Compound compound;
    compound.children.reserve(options.children.size());
    for (const HaylenPhysics2DShapes2DChild& child : options.children) {
        compound.children.push_back(toChild(Shapes2DClient::Child::fromC(child)));
    }

    return compound;
}

CollisionShape2D::Child Shapes2DService::toChild(const Shapes2DClient::Child& child) const {
    CollisionShape2D::Child made{.shape = find(child.shape), .position = child.position, .rotation = child.rotation};
    if (child.ownMaterial) {
        made.material = ContractTypes2D::fromContract(child.material);
    }
    if (child.ownFilter) {
        made.filter = ContractTypes2D::fromContract(child.filter);
    }
    if (core::ContractEnums::check(child.sensor, "sensor of a child") != Shapes2DClient::ChildSensor::Inherit) {
        made.sensor = child.sensor == Shapes2DClient::ChildSensor::Sensor;
    }

    return made;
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
            described.ghosts = geometry.ghosts.has_value();
            if (geometry.ghosts) {
                described.before = geometry.ghosts->before;
                described.after = geometry.ghosts->after;
            }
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
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The shape {} was released or never lent. A shape that \"create\" made stays until \"release\" or the end of its owner, and one of a body stays while the body holds it.", shape));
    }

    const auto* compound = std::get_if<CollisionShape2D::Compound>(&entry->shape->getGeometry());
    const std::size_t count = compound == nullptr ? 0 : compound->children.size();
    if (index >= count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The shape has {} children, so it has no child {}.", count, index));
    }

    entry->children.resize(count);
    const CollisionShape2D::Child& child = compound->children[index];
    if (entry->children[index] == 0) {
        const HaylenHandle lent = entries.add({.shape = child.shape});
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
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The shape {} was released or never lent. A shape that \"create\" made stays until \"release\" or the end of its owner, and one of a body stays while the body holds it.", handle));
    }

    return entry->shape;
}

void Shapes2DService::endLoanLocked(HaylenHandle handle) noexcept {
    if (handle == 0) {
        return;
    }

    std::optional<Entry> removed = entries.remove(handle);
    if (!removed) {
        return;
    }

    removed->ending.disconnect();
    for (const HaylenHandle child : removed->children) {
        endLoanLocked(child);
    }
}

void Shapes2DService::writePoints(HaylenSink sink, const std::vector<math::Vec2>& points) {
    for (const math::Vec2 point : points) {
        ContractTypes2D::write(sink, Shapes2DClient::Point{.value = point});
    }
}

} // namespace haylen::physics2d
