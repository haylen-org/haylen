#include "haylen/3d/physics/Chain3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics3d {

Chain3D::Chain3D(PhysicsWorld3D& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check();
    build();
    originHook = world.addOriginHook([this](math::Vec3 offset) { shift(offset); });
    world.addHelper(*this);
}

Chain3D::~Chain3D() {
    destroy();
}

void Chain3D::check() const {
    if (options.links < 1 || options.links > kMaxLinks) {
        throw std::invalid_argument(std::format("A 3D chain needs from 1 to {} \"links\", and it has {}.", kMaxLinks, options.links));
    }

    if (!options.start.isFinite() || !options.end.isFinite() || (options.end - options.start).getLength() <= 0.0F) {
        throw std::invalid_argument("A 3D chain needs a \"start\" and an \"end\" of finite numbers in two different places.");
    }

    if (!options.shape && (!std::isfinite(options.radius) || options.radius <= 0.0F)) {
        throw std::invalid_argument("A 3D chain without a \"shape\" needs a \"radius\" above zero for the capsules of its links.");
    }

    if ((options.startBody && options.pinStart) || (options.endBody && options.pinEnd)) {
        throw std::invalid_argument("An end of a 3D chain hangs from a body or is pinned to the world, so give it \"startBody\" or \"pinStart\", and \"endBody\" or \"pinEnd\", but not both.");
    }

    for (const std::optional<Body3D>* body : {&options.startBody, &options.endBody}) {
        if (*body && ((*body)->getWorldKey() != world.getKey() || !(*body)->isValid())) {
            throw std::invalid_argument("The \"startBody\" and \"endBody\" of a 3D chain must be live bodies of its world.");
        }
    }
}

std::shared_ptr<const CollisionShape3D> Chain3D::linkShape() const {
    if (options.shape) {
        return options.shape;
    }

    const float height = std::max(linkLength, options.radius * 2.0F + 1.0e-3F);
    return world.getBackend().createShape({.geometry = CollisionShape3D::Capsule{.height = height, .radius = options.radius}});
}

Chain3D::Anchor Chain3D::anchorOn(const std::optional<Body3D>& body, math::Vec3 point) {
    if (!body) {
        return {.local = point};
    }

    const Body3D::Transform transform = body->getTransform();
    return {.body = body, .local = transform.rotation.getInverse().rotate(point - transform.position)};
}

math::Vec3 Chain3D::pointOf(const Anchor& anchor) {
    if (!anchor.body) {
        return anchor.local;
    }

    const Body3D::Transform transform = anchor.body->getTransform();
    return transform.position + transform.rotation.rotate(anchor.local);
}

// The side is 1 for the end of a link toward the start of the chain and -1 for the one toward its end.
math::Vec3 Chain3D::endOf(const Body3D& link, float side) const {
    const Body3D::Transform transform = link.getTransform();
    return transform.position + transform.rotation.rotate({0.0F, side * linkLength * 0.5F, 0.0F});
}

// Each link stands with its `y` toward the start. The tether of a link holds its far end, the end toward the end of the chain, within the length of the links up to it from the start.
void Chain3D::build() {
    const math::Vec3 span = options.end - options.start;
    const math::Vec3 direction = span.getNormalized();
    linkLength = span.getLength() / static_cast<float>(options.links);
    const math::Quat rotation = math::Quat::between({0.0F, 1.0F, 0.0F}, -direction);
    const std::shared_ptr<const CollisionShape3D> shape = linkShape();
    const bool hangs = options.startBody || options.pinStart;
    first = anchorOn(options.startBody, options.start);
    last = anchorOn(options.endBody, options.end);

    try {
        links.reserve(static_cast<std::size_t>(options.links));
        for (int index = 0; index < options.links; ++index) {
            const math::Vec3 center = options.start + direction * (linkLength * (static_cast<float>(index) + 0.5F));
            const Body3D body = world.addBody({.shape = shape, .position = center, .rotation = rotation, .mass = options.mass, .linearDamping = options.linearDamping, .angularDamping = options.angularDamping, .filter = options.filter});
            links.push_back({.body = body});
        }

        const Joint3D::Options joint{.breakForce = options.breakForce};
        for (std::size_t index = 0; index < links.size(); ++index) {
            const math::Vec3 point = options.start + direction * (linkLength * static_cast<float>(index));
            Joint3D::Options held = joint;
            held.point = point;
            if (index > 0) {
                links[index].joint = world.addJoint(Joint3D::Type::Point, links[index - 1].body, links[index].body, held);
            } else if (options.startBody) {
                links[index].joint = world.addJoint(Joint3D::Type::Point, *options.startBody, links[index].body, held);
            } else if (options.pinStart) {
                links[index].joint = world.addJoint(Joint3D::Type::Point, links[index].body, std::nullopt, held);
            }
        }

        Joint3D::Options ending = joint;
        ending.point = options.end;
        if (options.endBody) {
            endJoint = world.addJoint(Joint3D::Type::Point, links.back().body, *options.endBody, ending);
        } else if (options.pinEnd) {
            endJoint = world.addJoint(Joint3D::Type::Point, links.back().body, std::nullopt, ending);
        }

        if (options.tethers && hangs) {
            for (std::size_t index = 0; index < links.size(); ++index) {
                const float reach = linkLength * static_cast<float>(index + 1);
                const math::Vec3 farEnd = options.start + direction * reach;
                const Joint3D::Options limit{.point = farEnd, .secondPoint = options.start, .lower = 0.0F, .upper = reach};
                links[index].tether = options.startBody ? world.addJoint(Joint3D::Type::Distance, links[index].body, *options.startBody, limit) : world.addJoint(Joint3D::Type::Distance, links[index].body, std::nullopt, limit);
            }

            if (options.endBody) {
                endTether = world.addJoint(Joint3D::Type::Distance, *options.endBody, first.body, {.point = options.end, .secondPoint = options.start, .lower = 0.0F, .upper = getLength()});
            }

            tethered = true;
            cut = links.size();
            hook = world.addStepHook(PhysicsWorld3D::StepPhase::After, [this](float) { cutBroken(); });
        }
    } catch (...) {
        destroy();
        throw;
    }
}

void Chain3D::destroy() noexcept {
    if (destroyed) {
        return;
    }

    destroyed = true;
    tethered = false;
    world.removeHelper(*this);
    hook.disconnect();
    originHook.disconnect();
    if (endTether && endTether->isValid()) {
        endTether->destroy();
    }

    if (endJoint && endJoint->isValid()) {
        endJoint->destroy();
    }

    for (Link& link : links) {
        if (link.body.isValid()) {
            link.body.destroy();
        }
    }
}

bool Chain3D::isValid() const noexcept {
    return !destroyed && !links.empty() && links.front().body.isValid();
}

void Chain3D::requireLive() const {
    if (!isValid()) {
        throw std::logic_error("The 3D chain was destroyed.");
    }
}

Body3D Chain3D::getLink(std::size_t index) const {
    return links.at(index).body;
}

std::optional<Joint3D> Chain3D::getJoint(std::size_t index) const {
    if (index == links.size()) {
        return endJoint;
    }

    return links.at(index).joint;
}

void Chain3D::setTethered(bool value) {
    requireLive();
    if (!options.tethers || !(options.startBody || options.pinStart)) {
        throw std::logic_error("This 3D chain was made without tethers, or hangs free, so it has none to turn on or off.");
    }

    tethered = value;
    for (Link& link : links) {
        if (link.tether && link.tether->isValid()) {
            link.tether->setEnabled(value);
        }
    }

    if (endTether && endTether->isValid()) {
        endTether->setEnabled(value);
    }
}

float Chain3D::getStretch() const {
    requireLive();
    float stretch = 0.0F;
    for (std::size_t index = 0; index < links.size(); ++index) {
        const Link& link = links[index];
        if (!link.joint || !link.joint->isValid()) {
            continue;
        }

        const math::Vec3 before = index > 0 ? endOf(links[index - 1].body, -1.0F) : pointOf(first);
        stretch += (before - endOf(link.body, 1.0F)).getLength();
    }

    if (endJoint && endJoint->isValid()) {
        stretch += (endOf(links.back().body, -1.0F) - pointOf(last)).getLength();
    }

    return stretch;
}

// An end pinned to the world lies at a point of the world, so it moves with its origin.
void Chain3D::shift(math::Vec3 offset) {
    for (Anchor* anchor : {&first, &last}) {
        if (!anchor->body) {
            anchor->local -= offset;
        }
    }
}

// The joint of a link ties it to everything before it, so once that joint goes, the link and every link past it have nothing that holds them to the start, and their tethers and the tether of the end go with it. Only the links that still hang from the start are looked at, so a joint is found the step after it went whenever it breaks.
void Chain3D::cutBroken() {
    std::size_t hanging = 0;
    while (hanging < cut) {
        const Link& link = links[hanging];
        if (!link.body.isValid() || (link.joint && !link.joint->isValid())) {
            break;
        }

        ++hanging;
    }

    const bool endHeld = hanging == links.size() && (!endJoint || endJoint->isValid());
    if (endHeld) {
        return;
    }

    for (std::size_t index = hanging; index < cut; ++index) {
        if (links[index].tether && links[index].tether->isValid()) {
            links[index].tether->destroy();
        }
    }

    if (endTether && endTether->isValid()) {
        endTether->destroy();
    }

    cut = hanging;
}

void Chain3D::saveState(WorldState3D::Writer& state) const {
    state.write(tethered);
    state.write(first.local);
    state.write(last.local);
}

// The joints of the tethers turn on or off with the state of the simulation.
bool Chain3D::restoreState(WorldState3D::Reader& state) {
    return state.read(tethered) && state.read(first.local) && state.read(last.local);
}

void Chain3D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
    hash.mix(static_cast<std::uint64_t>(links.size()));
    hash.mix(static_cast<std::uint64_t>(cut));
}

void Chain3D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    physics::StateBytes::mix(hash, {first.local.x, first.local.y, first.local.z, last.local.x, last.local.y, last.local.z});
    hash.mix(tethered ? 1U : 0U);
}

} // namespace haylen::physics3d
