#include "haylen/3d/physics/Fracture3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::physics3d {

Fracture3D::Fracture3D(PhysicsWorld3D& owner, const Options& settings) : world(owner), options(settings), random(settings.seed) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    hook = world.addStepHook(PhysicsWorld3D::StepPhase::After, [this](float deltaSeconds) { update(deltaSeconds); });
}

Fracture3D::~Fracture3D() {
    destroy();
}

void Fracture3D::destroy() noexcept {
    destroyed = true;
    hook.disconnect();
    entries.clear();
    pieces.clear();
    breaks.clear();
}

void Fracture3D::check(const Options& value) {
    if (value.maxPieces == 0) {
        throw std::invalid_argument("A 3D fracture keeps at least one piece, so \"maxPieces\" must be above zero.");
    }

    if (std::isnan(value.pieceLifetime) || value.pieceLifetime <= 0.0F) {
        throw std::invalid_argument("The \"pieceLifetime\" of a 3D fracture must be a number of seconds above zero, or infinity to keep the pieces.");
    }

    if (!std::isfinite(value.minPieceSize) || value.minPieceSize < CollisionShape3D::kMinHullSpread) {
        throw std::invalid_argument("The \"minPieceSize\" of a 3D fracture must be a finite number of meters of at least a millimeter.");
    }
}

void Fracture3D::setOptions(const Options& value) {
    check(value);
    options = value;
}

void Fracture3D::checkCuttable(const CollisionShape3D& shape) {
    switch (shape.getKind()) {
    case CollisionShape3D::Kind::Sphere:
    case CollisionShape3D::Kind::Box:
    case CollisionShape3D::Kind::Capsule:
    case CollisionShape3D::Kind::TaperedCapsule:
    case CollisionShape3D::Kind::Cylinder:
    case CollisionShape3D::Kind::TaperedCylinder:
    case CollisionShape3D::Kind::ConvexHull:
        return;
    default:
        break;
    }

    throw std::invalid_argument(std::format("A body breaks into cut pieces only with a solid convex shape, and a shape of the kind \"{}\" is not one. Give the body its pieces, such as those of \"haylen app bake fracture\".", core::EnumNames<CollisionShape3D::Kind>::name(shape.getKind())));
}

void Fracture3D::add(const Body3D& body, Breakable breakable) {
    if (body.getWorldKey() != world.getKey() || !body.isValid() || body.getType() != Body3D::Type::Dynamic) {
        throw std::invalid_argument("A 3D fracture breaks live dynamic bodies of its own world.");
    }

    if (!std::isfinite(breakable.energy) || breakable.energy <= 0.0F) {
        throw std::invalid_argument("The \"energy\" that breaks a body must be a finite number of joules above zero.");
    }

    if (breakable.cuts < 1 || breakable.cuts > kMaxCuts) {
        throw std::invalid_argument(std::format("A body breaks by 1 to {} \"cuts\".", kMaxCuts));
    }

    const std::string_view backend = world.getBackendName();
    for (const Piece& piece : breakable.pieces) {
        if (!piece.shape || piece.shape->getBackendName() != backend || !piece.shape->isSolid()) {
            throw std::invalid_argument("Each piece of a body takes a solid shape of the backend of its world.");
        }

        const float turn = piece.rotation.getLength();
        if (!piece.position.isFinite() || !std::isfinite(turn) || std::abs(turn - 1.0F) > kRotationTolerance) {
            throw std::invalid_argument("Each piece of a body takes a place of finite numbers and a rotation of length one.");
        }
    }

    if (breakable.pieces.empty()) {
        checkCuttable(*body.getShape());
    }

    Body3D::Events events = body.getEvents();
    events.hit = true;
    Body3D changed = body;
    changed.setEvents(events);
    if (const std::optional<std::size_t> found = find(body)) {
        entries[*found].breakable = std::move(breakable);
        return;
    }

    entries.push_back({.body = body, .breakable = std::move(breakable)});
}

void Fracture3D::remove(const Body3D& body) noexcept {
    std::erase_if(entries, [&body](const Entry& entry) { return entry.body == body; });
}

bool Fracture3D::contains(const Body3D& body) const noexcept {
    return find(body).has_value();
}

std::optional<std::size_t> Fracture3D::find(const Body3D& body) const noexcept {
    const auto found = std::ranges::find(entries, body, &Entry::body);
    return found != entries.end() ? std::optional(static_cast<std::size_t>(found - entries.begin())) : std::nullopt;
}

std::vector<Body3D> Fracture3D::shatter(const Body3D& body, math::Vec3 point) {
    const std::optional<std::size_t> found = find(body);
    if (!found || !body.isValid()) {
        throw std::invalid_argument("A 3D fracture shatters only the live bodies that it holds.");
    }

    if (!point.isFinite()) {
        throw std::invalid_argument("A 3D fracture shatters a body at a point of finite numbers.");
    }

    breakAt(*found, point, 0.0F);
    return breaks.back().pieces;
}

// The energy of a hit is the kinetic energy that the closing speed carries for the two masses together, the mass of a body alone against a static or kinematic body. Each body breaks once, by its strongest hit. A hook of the step that ran before may have destroyed a body of a hit, which has no mass left to read.
void Fracture3D::update(float deltaSeconds) {
    breaks.clear();
    entries.erase(std::remove_if(entries.begin(), entries.end(), [](const Entry& entry) { return !entry.body.isValid(); }), entries.end());
    std::vector<std::pair<std::size_t, std::pair<math::Vec3, float>>> struck;
    for (const ContactEvent3D& contact : world.getContactHits()) {
        if (!contact.first.isValid() || !contact.second.isValid()) {
            continue;
        }

        const float firstMass = contact.first.getType() == Body3D::Type::Dynamic ? contact.first.getMass() : 0.0F;
        const float secondMass = contact.second.getType() == Body3D::Type::Dynamic ? contact.second.getMass() : 0.0F;
        const float together = firstMass > 0.0F && secondMass > 0.0F ? firstMass * secondMass / (firstMass + secondMass) : std::max(firstMass, secondMass);
        const float energy = 0.5F * together * contact.speed * contact.speed;
        const math::Vec3 point = contact.pointCount > 0 ? contact.points[0].point : contact.first.getWorldCenter();
        for (const Body3D& body : {contact.first, contact.second}) {
            const std::optional<std::size_t> found = find(body);
            if (!found || energy < entries[*found].breakable.energy) {
                continue;
            }

            const auto known = std::ranges::find(struck, *found, &std::pair<std::size_t, std::pair<math::Vec3, float>>::first);
            if (known == struck.end()) {
                struck.push_back({*found, {point, energy}});
            } else if (energy > known->second.second) {
                known->second = {point, energy};
            }
        }
    }

    // Breaking erases entries, so the struck entries break from the last to the first.
    std::ranges::sort(struck, std::greater{}, &std::pair<std::size_t, std::pair<math::Vec3, float>>::first);
    for (const auto& [entry, hit] : struck) {
        breakAt(entry, hit.first, hit.second);
    }

    ageAndTrim(deltaSeconds);
}

// The pieces take the velocity of the body at their own centers of mass, so a spinning body flies apart as it spun. A failure halfway, such as a world that holds no more bodies, leaves the body whole and breakable.
void Fracture3D::breakAt(std::size_t entry, math::Vec3 point, float energy) {
    Body3D body = entries[entry].body;
    const Breakable breakable = entries[entry].breakable;
    const Body3D::Transform transform = body.getTransform();
    const std::shared_ptr<const CollisionShape3D> shape = body.getShape();
    std::vector<Piece> parts = breakable.pieces;
    if (parts.empty()) {
        const math::Vec3 local = transform.rotation.getInverse().rotate(point - transform.position);
        parts = cut(world.getBackend(), *shape, local, breakable.cuts, random.nextU64(), options.minPieceSize);
    }

    Body3D::Options made{
        .motionQuality = body.getMotionQuality(),
        .locks = body.getMotionLocks(),
        .linearDamping = body.getLinearDamping(),
        .angularDamping = body.getAngularDamping(),
        .gravityScale = body.getGravityScale(),
        .maxLinearSpeed = body.getMaxLinearSpeed(),
        .maxAngularSpeed = body.getMaxAngularSpeed(),
        .friction = body.getFriction(),
        .restitution = body.getRestitution(),
        .frictionCombine = body.getFrictionCombine(),
        .restitutionCombine = body.getRestitutionCombine(),
        .sleepEnabled = body.isSleepEnabled(),
        .sensor = body.isSensor(),
        .collideWithStatic = body.isCollidingWithStatic(),
        .enhancedInternalEdgeRemoval = body.hasEnhancedInternalEdgeRemoval(),
        .enabled = body.isEnabled(),
        .filter = body.getFilter(),
        .events = body.getEvents(),
    };
    made.events.hit = false;
    const float volume = shape->getVolume();
    const float density = volume > 0.0F ? body.getMass() / volume : 1000.0F;
    Break broken{.body = body, .point = point, .energy = energy};
    try {
        for (const Piece& part : parts) {
            const math::Vec3 middle = transform.position + transform.rotation.rotate(part.position);
            made.shape = part.shape;
            made.position = middle;
            made.rotation = transform.rotation * part.rotation;
            made.angularVelocity = body.getAngularVelocity();
            made.mass = part.shape->getVolume() * density;
            Body3D& piece = broken.pieces.emplace_back(world.addBody(made));
            const math::Vec3 velocity = body.getVelocityAt(piece.getWorldCenter());
            const float speed = velocity.getLength();
            piece.setLinearVelocity(speed > made.maxLinearSpeed ? velocity * (kSpeedShare * made.maxLinearSpeed / speed) : velocity);
        }
    } catch (...) {
        for (Body3D& piece : broken.pieces) {
            piece.destroy();
        }

        throw;
    }

    entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(entry));
    body.destroy();
    for (const Body3D& piece : broken.pieces) {
        pieces.push_back({.body = piece});
    }

    breaks.push_back(std::move(broken));
}

void Fracture3D::ageAndTrim(float deltaSeconds) {
    for (LivePiece& piece : pieces) {
        piece.age += deltaSeconds;
        if (piece.body.isValid() && piece.age >= options.pieceLifetime) {
            piece.body.destroy();
        }
    }

    std::erase_if(pieces, [](const LivePiece& piece) { return !piece.body.isValid(); });
    while (pieces.size() > options.maxPieces) {
        pieces.front().body.destroy();
        pieces.erase(pieces.begin());
    }
}

// A side of a cut is as thick as its farthest corner from the plane.
float Fracture3D::getThickness(std::span<const math::Vec3> points, const math::Plane3D& plane) noexcept {
    float thickness = 0.0F;
    for (const math::Vec3& point : points) {
        thickness = std::max(thickness, std::abs(plane.getSignedDistance(point)));
    }

    return thickness;
}

// A piece between two planes that nearly meet is thin across its faces, however far it reaches from the plane that cut it last.
float Fracture3D::getThickness(std::span<const math::Vec3> triangles) {
    const std::vector<math::Vec3> points = weld({triangles.begin(), triangles.end()});
    float thickness = std::numeric_limits<float>::max();
    for (std::size_t first = 0; first + 2 < triangles.size(); first += 3) {
        const math::Vec3 facing = math::Vec3::cross(triangles[first + 1] - triangles[first], triangles[first + 2] - triangles[first]);
        if (facing != math::Vec3{}) {
            thickness = std::min(thickness, getThickness(points, math::Plane3D::fromPoint(facing, triangles[first])));
        }
    }

    return thickness;
}

// A shape thinner than the least piece, such as a pane of glass, breaks into pieces as thick as itself.
float Fracture3D::getLeastThickness(const CollisionShape3D& shape, float minPieceSize) {
    return std::min(minPieceSize, getThickness(shape.getTriangles()) * kThicknessShare);
}

std::vector<math::Vec3> Fracture3D::weld(std::vector<math::Vec3> points) {
    const auto before = [](math::Vec3 lhs, math::Vec3 rhs) { return std::tie(lhs.x, lhs.y, lhs.z) < std::tie(rhs.x, rhs.y, rhs.z); };
    std::ranges::sort(points, before);
    const auto repeated = std::ranges::unique(points);
    points.erase(repeated.begin(), repeated.end());
    return points;
}

std::vector<math::Vec3> Fracture3D::clip(std::span<const math::Vec3> triangles, const math::Plane3D& plane) {
    std::vector<math::Vec3> kept;
    for (std::size_t first = 0; first + 2 < triangles.size(); first += 3) {
        for (std::size_t corner = 0; corner < 3; ++corner) {
            const math::Vec3 from = triangles[first + corner];
            const math::Vec3 to = triangles[first + (corner + 1) % 3];
            const float fromDistance = plane.getSignedDistance(from);
            const float toDistance = plane.getSignedDistance(to);
            if (fromDistance <= 0.0F) {
                kept.push_back(from);
            }

            if ((fromDistance < 0.0F && toDistance > 0.0F) || (fromDistance > 0.0F && toDistance < 0.0F)) {
                const float share = fromDistance / (fromDistance - toDistance);
                kept.push_back(from + (to - from) * share);
            }
        }
    }

    return weld(std::move(kept));
}

// The hull is centered on the middle of its corners, which keeps its points near its origin as a hull needs.
std::shared_ptr<const CollisionShape3D> Fracture3D::makeHull(const Backend3D& backend, std::vector<math::Vec3> points, math::Vec3& middle) {
    math::Vec3 sum{};
    for (const math::Vec3& point : points) {
        sum = sum + point;
    }

    middle = sum / static_cast<float>(points.size());
    for (math::Vec3& point : points) {
        point = point - middle;
    }

    return backend.createShape({.geometry = CollisionShape3D::ConvexHull{.points = std::move(points), .convexRadius = 0.0F}});
}

std::vector<Fracture3D::Piece> Fracture3D::cut(const Backend3D& backend, const CollisionShape3D& shape, math::Vec3 point, int cuts, std::uint64_t seed, float minPieceSize) {
    checkCuttable(shape);
    if (!point.isFinite()) {
        throw std::invalid_argument("A shape is cut through a point of finite numbers.");
    }

    if (cuts < 1 || cuts > kMaxCuts) {
        throw std::invalid_argument(std::format("A shape is cut by 1 to {} planes.", kMaxCuts));
    }

    // Each piece keeps the triangles of its surface and the place of its origin in the space of the shape.
    struct Part {
        std::vector<math::Vec3> triangles;
        math::Vec3 offset{};
        std::shared_ptr<const CollisionShape3D> shape;
    };

    const float least = getLeastThickness(shape, minPieceSize);
    math::Random random(seed);
    std::vector<Part> parts{{.triangles = shape.getTriangles(), .offset = {}, .shape = {}}};
    for (int index = 0; index < cuts; ++index) {
        const math::Vec3 normal = random.onSphere();
        std::vector<Part> next;
        for (Part& part : parts) {
            const math::Plane3D plane = math::Plane3D::fromPoint(normal, point - part.offset);
            const std::vector<math::Vec3> behind = clip(part.triangles, plane);
            const std::vector<math::Vec3> front = clip(part.triangles, {.normal = -plane.normal, .distance = -plane.distance});
            if (behind.size() < 4 || front.size() < 4 || getThickness(behind, plane) < least || getThickness(front, plane) < least) {
                next.push_back(std::move(part));
                continue;
            }

            std::array<Part, 2> halves;
            for (std::size_t half = 0; half < halves.size(); ++half) {
                math::Vec3 middle{};
                halves[half].shape = makeHull(backend, half == 0 ? behind : front, middle);
                halves[half].triangles = halves[half].shape->getTriangles();
                halves[half].offset = part.offset + middle;
            }

            if (getThickness(halves[0].triangles) < least || getThickness(halves[1].triangles) < least) {
                next.push_back(std::move(part));
                continue;
            }

            std::ranges::move(halves, std::back_inserter(next));
        }

        parts = std::move(next);
    }

    std::vector<Piece> made;
    for (Part& part : parts) {
        if (!part.shape) {
            math::Vec3 middle{};
            part.shape = makeHull(backend, weld(part.triangles), middle);
            part.offset = part.offset + middle;
        }

        made.push_back({.shape = part.shape, .position = part.offset});
    }

    return made;
}

// The cell of each point is the shape clipped by the plane halfway to every other point, and a point whose cell turns too thin gives no piece.
std::vector<Fracture3D::Piece> Fracture3D::splitVoronoi(const Backend3D& backend, const CollisionShape3D& shape, std::size_t count, std::uint64_t seed, float minPieceSize) {
    checkCuttable(shape);
    if (count < 2 || count > kMaxVoronoiPieces) {
        throw std::invalid_argument(std::format("A shape splits into 2 to {} pieces.", kMaxVoronoiPieces));
    }

    const float least = getLeastThickness(shape, minPieceSize);
    const std::vector<math::Vec3> surface = shape.getTriangles();
    const math::Box3D bounds = shape.getBounds();
    math::Random random(seed);
    std::vector<math::Vec3> sites;
    for (std::size_t attempt = 0; sites.size() < count && attempt < count * 64; ++attempt) {
        const math::Vec3 site = random.inBox(bounds);
        bool inside = true;
        for (std::size_t first = 0; first + 2 < surface.size() && inside; first += 3) {
            const math::Vec3 facing = math::Vec3::cross(surface[first + 1] - surface[first], surface[first + 2] - surface[first]);
            inside = math::Vec3::dot(facing, site - surface[first]) < 0.0F;
        }

        if (inside) {
            sites.push_back(site);
        }
    }

    std::vector<Piece> made;
    for (std::size_t index = 0; index < sites.size(); ++index) {
        std::vector<math::Vec3> triangles = surface;
        math::Vec3 offset{};
        std::vector<math::Vec3> corners;
        bool thin = false;
        for (std::size_t other = 0; other < sites.size() && !thin; ++other) {
            if (other == index || sites[other] == sites[index]) {
                continue;
            }

            const math::Vec3 halfway = (sites[index] + sites[other]) * 0.5F - offset;
            const math::Plane3D plane = math::Plane3D::fromPoint(sites[other] - sites[index], halfway);
            corners = clip(triangles, plane);
            thin = corners.size() < 4 || getThickness(corners, plane) < least;
            if (thin) {
                break;
            }

            math::Vec3 middle{};
            const std::shared_ptr<const CollisionShape3D> hull = makeHull(backend, corners, middle);
            offset = offset + middle;
            triangles = hull->getTriangles();
        }

        if (thin || getThickness(triangles) < least) {
            continue;
        }

        math::Vec3 middle{};
        made.push_back({.shape = makeHull(backend, weld(triangles), middle)});
        made.back().position = offset + middle;
    }

    return made;
}

std::vector<Fracture3D::Piece> Fracture3D::piecesFromGltf(const Backend3D& backend, const gltf::GltfDocument3D& document, std::size_t node) {
    std::vector<Piece> made;
    for (const gltf::GltfScene3D& scene : document.scenes) {
        const bool ofNode = scene.extras.is_object() && scene.extras.contains("fracture") && scene.extras["fracture"].is_object() && scene.extras["fracture"].value("node", std::numeric_limits<std::size_t>::max()) == node;
        if (!ofNode) {
            continue;
        }

        for (const std::size_t root : scene.nodes) {
            const gltf::GltfNode3D& piece = document.nodes[root];
            made.push_back({.shape = backend.createShape({.geometry = CollisionShape3D::ConvexHull::fromGltf(document, root)}), .position = piece.translation, .rotation = piece.rotation});
        }
    }

    if (made.empty()) {
        throw std::invalid_argument(std::format("The glTF file \"{}\" holds no pieces of the node {}. Bake them with \"haylen app bake fracture\".", document.file, node));
    }

    return made;
}

} // namespace haylen::physics3d
