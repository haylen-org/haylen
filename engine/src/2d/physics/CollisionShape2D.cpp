#include "haylen/2d/physics/CollisionShape2D.hpp"

#include <cmath>
#include <stdexcept>

#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Polygon2D.hpp"

namespace haylen::physics2d {

CollisionShape2D::CollisionShape2D(Geometry value) : geometry(std::move(value)) {
    switch (getKind()) {
    case Kind::Circle:
        requirePositive("A physics circle needs a positive, finite radius.", std::get<Circle>(geometry).radius);
        break;
    case Kind::Box: {
        const math::Vec2 size = std::get<Box>(geometry).size;
        requirePositive("A physics box needs a positive, finite size.", size.x);
        requirePositive("A physics box needs a positive, finite size.", size.y);
        break;
    }
    case Kind::Capsule: {
        const Capsule& capsule = std::get<Capsule>(geometry);
        requirePositive("A physics capsule needs a positive, finite radius.", capsule.radius);
        requireFinite("A physics capsule needs finite centers.", capsule.first);
        requireFinite("A physics capsule needs finite centers.", capsule.second);
        break;
    }
    case Kind::Segment: {
        const Segment& segment = std::get<Segment>(geometry);
        requireFinite("A physics segment needs finite ends.", segment.first);
        requireFinite("A physics segment needs finite ends.", segment.second);
        if (segment.first == segment.second) {
            throw std::invalid_argument("A physics segment needs two different ends.");
        }

        break;
    }
    case Kind::Polygon:
        split(std::get<Polygon>(geometry));
        break;
    case Kind::Chain:
        checkChain(std::get<Chain>(geometry));
        break;
    case Kind::Compound:
        for (const Child& child : std::get<Compound>(geometry).children) {
            checkChild(child);
        }

        break;
    }
}

std::shared_ptr<const CollisionShape2D> CollisionShape2D::make(Geometry value) {
    return std::make_shared<const CollisionShape2D>(std::move(value));
}

void CollisionShape2D::requirePositive(const char* message, float value) {
    if (!std::isfinite(value) || value <= 0.0F) {
        throw std::invalid_argument(message);
    }
}

void CollisionShape2D::requireFinite(const char* message, math::Vec2 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument(message);
    }
}

void CollisionShape2D::split(const Polygon& polygon) {
    if (polygon.points.size() < 3) {
        throw std::invalid_argument("A physics polygon needs at least three points.");
    }

    for (const math::Vec2 point : polygon.points) {
        requireFinite("A physics polygon needs finite points.", point);
    }

    if (polygon.points.size() <= kMaxPieceVertices && math::Geometry2D::isConvex(polygon.points)) {
        pieces.push_back(polygon.points);
        return;
    }

    const std::vector<std::vector<math::Vec2>> outline{polygon.points};
    pieces = math::Polygon2D::decompose(outline, kMaxPieceVertices);
    if (pieces.empty()) {
        throw std::invalid_argument("A physics polygon needs an outline with an area.");
    }
}

void CollisionShape2D::checkChain(const Chain& chain) {
    for (const math::Vec2 point : chain.points) {
        requireFinite("A physics chain needs finite points.", point);
    }

    if (chain.ghosts) {
        requireFinite("The ghosts of a physics chain need finite points.", chain.ghosts->before);
        requireFinite("The ghosts of a physics chain need finite points.", chain.ghosts->after);
        if (chain.loop) {
            throw std::invalid_argument("Only an open physics chain takes ghosts, since a loop goes on with its own points.");
        }
    }

    if (chain.points.size() < (chain.loop ? 4U : 2U)) {
        throw std::invalid_argument("A physics chain needs at least four points for a loop and two for an open chain.");
    }
}

void CollisionShape2D::checkChild(const Child& child) {
    if (!child.shape) {
        throw std::invalid_argument("Every child of a physics compound needs a shape.");
    }

    if (child.shape->getKind() == Kind::Compound) {
        throw std::invalid_argument("A child of a physics compound cannot be a compound. List its children in the compound instead.");
    }

    requireFinite("A child of a physics compound needs a finite position.", child.position);
    if (!std::isfinite(child.rotation)) {
        throw std::invalid_argument("A child of a physics compound needs a finite rotation.");
    }

    if (child.material) {
        child.material->validate();
    }

    if (child.sensor.value_or(false) && child.shape->getKind() == Kind::Chain) {
        throw std::invalid_argument("A physics chain cannot be a sensor.");
    }
}

} // namespace haylen::physics2d
