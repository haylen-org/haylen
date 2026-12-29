#include "2d/physics/BodyComponent2D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/SensorEvent2D.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::physics2d {

BodyComponent2D::BodyComponent2D(core::TypeRegistry& types, std::shared_ptr<const TreeWorlds2D> attachments, const CollisionCategories2D& names) : ComponentType(types.add<Settings>()), worlds(std::move(attachments)), categories(names) {}

void BodyComponent2D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("BodyComponent2D");
    type.defaults();
    type.field<&Settings::type>("type", {.flags = saved});
    type.field<&Settings::shape>("shape", {.flags = saved});
    type.field<&Settings::size>("size", {.flags = saved});
    type.field<&Settings::points>("points", {.flags = saved});
    type.field<&Settings::loop>("loop", {.flags = saved});
    type.nested<&Settings::material, &PhysicsMaterial2D::density>("density", {.flags = saved, .unit = "kilograms per square meter"});
    type.nested<&Settings::material, &PhysicsMaterial2D::friction>("friction", {.flags = saved});
    type.nested<&Settings::material, &PhysicsMaterial2D::restitution>("restitution", {.flags = saved});
    type.nested<&Settings::material, &PhysicsMaterial2D::rollingResistance>("rollingResistance", {.flags = saved});
    type.nested<&Settings::material, &PhysicsMaterial2D::tangentSpeed>("tangentSpeed", {.flags = saved});
    type.nested<&Settings::material, &PhysicsMaterial2D::oneWay>("oneWay", {.flags = saved});
    type.field<&Settings::category>("category", {.flags = saved});
    type.field<&Settings::mask>("mask", {.flags = saved});
    type.field<&Settings::group>("group", {.flags = saved});
    type.field<&Settings::sensor>("sensor", {.flags = saved});
    type.nested<&Settings::events, &Body2D::Events::contact>("contactEvents", {.flags = saved});
    type.nested<&Settings::events, &Body2D::Events::persist>("persistEvents", {.flags = saved});
    type.nested<&Settings::events, &Body2D::Events::hit>("hitEvents", {.flags = saved});
    type.nested<&Settings::events, &Body2D::Events::sensor>("sensorEvents", {.flags = saved});
    type.nested<&Settings::events, &Body2D::Events::sleep>("sleepEvents", {.flags = saved});
    type.field<&Settings::linearDamping>("linearDamping", {.flags = saved});
    type.field<&Settings::angularDamping>("angularDamping", {.flags = saved});
    type.field<&Settings::gravityScale>("gravityScale", {.flags = saved});
    type.field<&Settings::sync>("sync", {.flags = saved});
}

std::optional<Body2D> BodyComponent2D::findBody(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    const Entry& entry = static_cast<const Pool&>(place.pool).at(place.index);
    if (!entry.body || !entry.body->isValid()) {
        return std::nullopt;
    }

    return entry.body;
}

nodes2d::Node2D BodyComponent2D::findNode(const nodes2d::NodeTree2D& tree, const Body2D& body) const noexcept {
    const auto* bodies = static_cast<const Pool*>(tree.getComponents().findComponents(*this));
    return bodies != nullptr ? bodies->findNode(body) : nodes2d::Node2D();
}

BodyEvents2D::Signals& BodyComponent2D::getSignals(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<Pool&>(place.pool).getSignals(place.index);
}

core::Connection BodyComponent2D::listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const {
    const BodyEvents2D events(component);
    const BodyEvents2D::Kind kind = nodes::ComponentEvents::read<BodyEvents2D::Kind>(*this, event);
    return events.onEvent(kind, [slot = std::move(slot)](const BodyEvents2D::Event& told) { slot(describe(told)); }, nodes::ComponentEvents::convert<const BodyEvents2D::Event&>(std::move(options)));
}

core::Variant BodyComponent2D::describe(const BodyEvents2D::Event& event) {
    using core::Variant;
    const ContactEvent2D& contact = event.contact;
    std::vector<std::pair<std::string, Variant>> fields{{"body", Variant::fromInteger(static_cast<std::int64_t>(contact.first.getId()))}, {"other", Variant::fromInteger(static_cast<std::int64_t>(contact.second.getId()))}, {"node", Variant::of(event.node.isValid() ? event.node.getKey() : 0)}};
    if (event.kind == BodyEvents2D::Kind::ContactBegin || event.kind == BodyEvents2D::Kind::ContactEnd || event.kind == BodyEvents2D::Kind::Hit) {
        std::vector<Variant> points;
        for (const ContactPoint2D& point : contact.getPoints()) {
            points.push_back(Variant::fromMap({{"point", Variant::of(point.point)}, {"separation", Variant::of(point.separation)}, {"normalImpulse", Variant::of(point.normalImpulse)}, {"tangentImpulse", Variant::of(point.tangentImpulse)}}));
        }

        fields.emplace_back("normal", Variant::of(contact.normal));
        fields.emplace_back("speed", Variant::of(contact.speed));
        fields.emplace_back("shape", Variant::of(contact.firstShape));
        fields.emplace_back("otherShape", Variant::of(contact.secondShape));
        fields.emplace_back("points", Variant::fromList(std::move(points)));
    }

    return Variant::fromMap(std::move(fields));
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 2D alone.
std::unique_ptr<nodes::ComponentPool> BodyComponent2D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes2d::NodeTree2D&>(tree));
}

BodyComponent2D::Pool::Pool(const BodyComponent2D& bodyType, nodes2d::NodeTree2D& owner) noexcept : ShapePool2D(bodyType), worlds(bodyType.worlds), categories(bodyType.categories), clock(bodyType.clock), tree(owner) {
    tree.setTrackingPlaces(true);
}

BodyComponent2D::Pool::~Pool() {
    tree.setTrackingPlaces(false);
    attach(nullptr);
    for (Entry& entry : entries) {
        release(entry);
    }
}

void BodyComponent2D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes2d::Node2D::from(node)});
    active.push_back(1);
    pending.push_back(entries.size() - 1);
    bySlot[node.getIndex()] = entries.size() - 1;
}

// The last entry moves into the place that frees, so every list that names it by its place follows it there.
void BodyComponent2D::Pool::remove(std::size_t index) {
    forget(index);
    release(entries[index]);
    listenedCount -= entries[index].signals ? 1U : 0U;
    const std::size_t last = entries.size() - 1;
    std::erase(pending, index);
    bySlot.erase(entries[index].node.getIndex());
    if (index != last) {
        entries[index] = std::move(entries[last]);
        active[index] = active[last];
        bySlot[entries[index].node.getIndex()] = index;
        std::ranges::replace(pending, last, index);
        if (entries[index].body) {
            byBody[entries[index].body->getId()] = index;
        }
    }

    entries.pop_back();
    active.pop_back();
}

// The shape and the filter come from the settings at once, so a write that they refuse goes back before the body builds.
void BodyComponent2D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const Settings& settings = entry.settings;
    requireFinite("linearDamping", settings.linearDamping);
    requireFinite("angularDamping", settings.angularDamping);
    requireFinite("gravityScale", settings.gravityScale);
    if (settings.type == Body2D::Type::Static && settings.sync != Sync::Type) {
        throw std::invalid_argument("The property \"sync\" of the \"body2d\" component of a static body must be \"type\", since a static body never moves.");
    }

    settings.material.validate();
    entry.filter = readFilter(settings);
    try {
        entry.shape = CollisionShape2D::make(readGeometry(settings));
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument("The shape of the \"body2d\" component does not build. " + std::string(error.what()));
    }

    if (!entry.pending) {
        entry.pending = true;
        pending.push_back(index);
    }
}

// A query refuses a point past what a world holds, which no body bounds.
bool BodyComponent2D::Pool::holdsPoint(std::size_t index, math::Vec2 point) const {
    const Entry& entry = entries[index];
    if (!entry.body || !entry.body->isValid() || !entry.body->getBounds().contains(point)) {
        return false;
    }

    entry.world->queryPoint(point, held, {.sensors = true});
    return std::ranges::find(held, *entry.body) != held.end();
}

// A tree that changes its world lets go of every body first. The run then follows the nodes that turned on or off, builds what waits, reads where the nodes that bodies follow stand and places the nodes of the bodies that move them.
void BodyComponent2D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<PhysicsWorld2D> world = worlds->find(tree);
    if (world != attached) {
        releaseAll();
        attach(world);
    }

    if (!world) {
        return;
    }

    ++runCount;
    followActive(batch);
    buildPending(world, batch);
    readGoals(batch);
    followPlaced();
    placeAwake(*world, batch);

    // The places that the bodies gave their nodes in this run are no places that somebody else set.
    written.clear();
    tree.takePlaced(written);
}

BodyEvents2D::Signals& BodyComponent2D::Pool::getSignals(std::size_t index) {
    Entry& entry = entries[index];
    if (!entry.signals) {
        entry.signals = std::make_shared<BodyEvents2D::Signals>();
        ++listenedCount;
    }

    return *entry.signals;
}

void BodyComponent2D::Pool::attach(const std::shared_ptr<PhysicsWorld2D>& world) {
    if (attached) {
        followHook.disconnect();
        reportHook.disconnect();
    }

    attached = world;
    if (attached) {
        followHook = attached->addStepHook(PhysicsWorld2D::StepPhase::Before, [this](float stepSeconds) { prepareStep(stepSeconds); });
        reportHook = attached->addStepHook(PhysicsWorld2D::StepPhase::After, [this](float) { report(); });
    }
}

void BodyComponent2D::Pool::report() const {
    if (listenedCount == 0) {
        return;
    }

    using Kind = BodyEvents2D::Kind;
    std::vector<Notice> notices;
    const PhysicsWorld2D& world = *attached;
    for (const auto& [kind, contacts] : {std::pair(Kind::ContactBegin, &world.getContactBegins()), std::pair(Kind::ContactEnd, &world.getContactEnds()), std::pair(Kind::Hit, &world.getContactHits())}) {
        for (const ContactEvent2D& contact : *contacts) {
            collect(kind, contact, notices);
        }
    }

    for (const auto& [kind, overlaps] : {std::pair(Kind::SensorBegin, &world.getSensorBegins()), std::pair(Kind::SensorEnd, &world.getSensorEnds())}) {
        for (const SensorEvent2D& overlap : *overlaps) {
            collect(kind, {.first = overlap.sensor, .second = overlap.visitor, .firstShape = overlap.sensorShape, .secondShape = overlap.visitorShape}, notices);
        }
    }

    for (const Notice& notice : notices) {
        (*notice.signals)[static_cast<std::size_t>(notice.event.kind)].emit(notice.event);
    }
}

void BodyComponent2D::Pool::collect(BodyEvents2D::Kind kind, const ContactEvent2D& contact, std::vector<Notice>& notices) const {
    collectSide(kind, contact, notices);

    ContactEvent2D turned = contact;
    std::swap(turned.first, turned.second);
    std::swap(turned.firstShape, turned.secondShape);
    turned.normal = -contact.normal;
    collectSide(kind, turned, notices);
}

nodes2d::Node2D BodyComponent2D::Pool::findNode(const Body2D& body) const noexcept {
    const auto found = byBody.find(body.getId());
    return found != byBody.end() && entries[found->second].body == body ? entries[found->second].node : nodes2d::Node2D();
}

void BodyComponent2D::Pool::collectSide(BodyEvents2D::Kind kind, const ContactEvent2D& contact, std::vector<Notice>& notices) const {
    const auto found = byBody.find(contact.first.getId());
    if (found == byBody.end()) {
        return;
    }

    const std::shared_ptr<BodyEvents2D::Signals>& signals = entries[found->second].signals;
    if (!signals || (*signals)[static_cast<std::size_t>(kind)].size() == 0) {
        return;
    }

    notices.push_back({.signals = signals, .event = {.kind = kind, .contact = contact, .node = findNode(contact.second)}});
}

void BodyComponent2D::Pool::releaseAll() {
    pending.clear();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        release(entries[index]);
        entries[index].pending = true;
        pending.push_back(index);
    }

    byBody.clear();
    following.clear();
    placed.clear();
}

// A body of a world that is gone is gone with it, so only a live body is destroyed.
void BodyComponent2D::Pool::release(Entry& entry) {
    if (entry.body && entry.body->isValid()) {
        entry.body->destroy();
    }

    entry.body.reset();
    entry.world.reset();
    entry.goal.reset();
}

void BodyComponent2D::Pool::followActive(const Batch& batch) {
    if (std::ranges::equal(active, batch.active)) {
        return;
    }

    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (active[index] == batch.active[index]) {
            continue;
        }

        active[index] = batch.active[index];
        const Entry& entry = entries[index];
        if (!entry.body || !entry.body->isValid()) {
            continue;
        }

        if (active[index] == 0) {
            rest(entry);
        } else {
            resume(entry);
        }
    }
}

// The body stops as it leaves and not as it returns, so a velocity that the app gives it while its node is off moves it once the node turns on.
void BodyComponent2D::Pool::rest(const Entry& entry) {
    Body2D body = *entry.body;
    body.setEnabled(false);
    if (body.getType() != Body2D::Type::Static) {
        body.setLinearVelocity({});
        body.setAngularVelocity(0.0F);
    }
}

void BodyComponent2D::Pool::resume(const Entry& entry) {
    Body2D body = *entry.body;
    body.setTransform(entry.node.getWorldPosition(), entry.node.getWorldRotation());
    body.setEnabled(true);
}

void BodyComponent2D::Pool::forget(std::size_t index) {
    const Entry& entry = entries[index];
    if (!entry.body) {
        return;
    }

    const std::uint64_t id = entry.body->getId();
    byBody.erase(id);
    std::erase(following, id);
}

// A body whose node is off waits for its node to turn on. A body that does not build waits for a change of its properties, while the bodies after it keep their turn for the next run.
void BodyComponent2D::Pool::buildPending(const std::shared_ptr<PhysicsWorld2D>& world, const Batch& batch) {
    std::swap(building, pending);
    pending.clear();
    for (std::size_t place = 0; place < building.size(); ++place) {
        const std::size_t index = building[place];
        if (batch.active[index] == 0) {
            pending.push_back(index);
            continue;
        }

        entries[index].pending = false;
        try {
            build(index, world);
        } catch (...) {
            pending.insert(pending.end(), building.begin() + static_cast<std::ptrdiff_t>(place) + 1, building.end());
            building.clear();
            throw;
        }
    }

    building.clear();
}

void BodyComponent2D::Pool::build(std::size_t index, const std::shared_ptr<PhysicsWorld2D>& world) {
    forget(index);
    Entry& entry = entries[index];
    release(entry);

    const Settings& settings = entry.settings;
    try {
        const Body2D::Options options{.type = settings.type, .shape = entry.shape, .material = settings.material, .filter = entry.filter, .sensor = settings.sensor, .events = settings.events, .position = entry.node.getWorldPosition(), .rotation = entry.node.getWorldRotation(), .linearDamping = settings.linearDamping, .angularDamping = settings.angularDamping, .gravityScale = settings.gravityScale};
        entry.body = world->addBody(options);
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument("The body of the node \"" + entry.node.getPath() + "\" does not build. " + error.what());
    }

    entry.world = world;
    const std::uint64_t id = entry.body->getId();
    byBody[id] = index;
    if (followsNode(settings)) {
        following.push_back(id);
    }
}

void BodyComponent2D::Pool::readGoals(const Batch& batch) {
    for (const std::uint64_t id : following) {
        const std::size_t index = byBody.at(id);
        Entry& entry = entries[index];
        entry.goal.reset();
        if (batch.active[index] != 0) {
            entry.goal = Body2D::Transform{.position = entry.node.getWorldPosition(), .rotation = entry.node.getWorldRotation()};
        }
    }
}

// A place that a script gives a node in a fixed step counts in that step, so the steps that a match plays again after a rollback move the body as they did the first time.
void BodyComponent2D::Pool::prepareStep(float stepSeconds) {
    followPlaced();
    follow(stepSeconds);
}

// A body moves through its velocities, so it pushes and carries what it meets. The steps that the frame still owes share the way, so the body moves evenly on a display slower than the steps and never passes its node on a faster one.
void BodyComponent2D::Pool::follow(float stepSeconds) const {
    if (stepSeconds <= 0.0F) {
        return;
    }

    const auto owedSteps = clock != nullptr ? static_cast<float>(clock->getOwedFixedSteps()) : 0.0F;
    const float seconds = stepSeconds * (1.0F + owedSteps);
    for (const std::uint64_t id : following) {
        const Entry& entry = entries[byBody.at(id)];
        if (entry.goal && entry.body->isValid()) {
            Body2D body = *entry.body;
            body.moveTo(entry.goal->position, entry.goal->rotation, seconds);
        }
    }
}

// A place that the app gives the node of a body that moves its node, such as a respawn, teleports the body there with its velocities, so the picture and the collision never part. What the app did not set stays as the body has it, since the node of a body in a world that interpolates shows it between two steps.
void BodyComponent2D::Pool::followPlaced() {
    written.clear();
    tree.takePlaced(written);
    for (const nodes::NodeTree::Placed& node : written) {
        const auto found = bySlot.find(node.slot);
        if (found == bySlot.end() || active[found->second] == 0) {
            continue;
        }

        const Entry& entry = entries[found->second];
        if (movesNode(entry.settings) && entry.body && entry.body->isValid()) {
            Body2D body = *entry.body;
            body.setTransform(node.position ? entry.node.getWorldPosition() : body.getPosition(), node.rotation ? entry.node.getWorldRotation() : body.getRotation());
            body.setAwake(true);
        }
    }
}

void BodyComponent2D::Pool::placeAwake(PhysicsWorld2D& world, const Batch& batch) {
    world.collectAwakeBodies(awake);
    placing.clear();
    for (const Body2D& body : awake) {
        const auto found = byBody.find(body.getId());
        if (found == byBody.end()) {
            continue;
        }

        Entry& entry = entries[found->second];
        if (!movesNode(entry.settings) || batch.active[found->second] == 0) {
            continue;
        }

        static_cast<void>(place(entry, true));
        entry.placedRun = runCount;
        placing.push_back(body.getId());
    }

    for (const std::uint64_t id : placed) {
        const auto found = byBody.find(id);
        if (found == byBody.end()) {
            continue;
        }

        const Entry& entry = entries[found->second];
        const bool rests = entry.placedRun != runCount && batch.active[found->second] != 0 && entry.body->isValid();
        if (rests && !place(entry, false)) {
            placing.push_back(id);
        }
    }

    std::swap(placed, placing);
}

// A world that interpolates blends a body that moves between its last two steps, and a body that rests stands where it is.
bool BodyComponent2D::Pool::place(const Entry& entry, bool blend) const {
    const Body2D& body = *entry.body;
    const bool interpolate = blend && entry.world->isInterpolating() && clock != nullptr;
    const Body2D::Transform shown = interpolate ? entry.world->getInterpolatedTransform(body, static_cast<float>(clock->getInterpolation())) : Body2D::Transform{.position = body.getPosition(), .rotation = body.getRotation()};
    nodes2d::Node2D node = entry.node;
    if (const nodes2d::Node2D parent = node.getParent(); parent.isValid() && !parent.getWorldTransform().isInvertible()) {
        return false;
    }

    node.setWorldPosition(shown.position);
    node.setWorldRotation(shown.rotation);
    return true;
}

// A body without category names takes the first category, and a body without a mask collides with every category.
CollisionFilter2D BodyComponent2D::Pool::readFilter(const Settings& settings) const {
    CollisionFilter2D filter{.group = settings.group};
    if (settings.category) {
        filter.category = readBits(*settings.category);
    }

    if (settings.mask) {
        filter.mask = readBits(*settings.mask);
    }

    return filter;
}

std::uint32_t BodyComponent2D::Pool::readBits(const std::vector<std::string>& names) const {
    std::uint32_t bits = 0;
    for (const std::string& name : names) {
        bits |= categories.getBit(name);
    }

    return bits;
}

// A capsule stands upright with its round ends inside its height, so a height no taller than its width makes a circle.
CollisionShape2D::Geometry BodyComponent2D::Pool::readGeometry(const Settings& settings) {
    switch (settings.shape) {
    case CollisionShape2D::Kind::Circle:
        return CollisionShape2D::Circle{.radius = settings.size.x * 0.5F};
    case CollisionShape2D::Kind::Box:
        return CollisionShape2D::Box{.size = settings.size};
    case CollisionShape2D::Kind::Capsule: {
        const float radius = settings.size.x * 0.5F;
        const float reach = std::max(settings.size.y * 0.5F - radius, 0.0F);
        return CollisionShape2D::Capsule{.first = {0.0F, -reach}, .second = {0.0F, reach}, .radius = radius};
    }
    case CollisionShape2D::Kind::Segment:
        if (settings.points.size() != 2) {
            throw std::invalid_argument("A segment takes its two ends in the property \"points\".");
        }

        return CollisionShape2D::Segment{.first = settings.points[0], .second = settings.points[1]};
    case CollisionShape2D::Kind::Polygon:
        return CollisionShape2D::Polygon{.points = settings.points};
    case CollisionShape2D::Kind::Chain:
        return CollisionShape2D::Chain{.points = settings.points, .loop = settings.loop};
    case CollisionShape2D::Kind::Compound:
        break;
    }

    throw std::invalid_argument("The component describes one shape, so its property \"shape\" takes \"circle\", \"box\", \"capsule\", \"segment\", \"polygon\" or \"chain\".");
}

void BodyComponent2D::Pool::requireFinite(std::string_view property, float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The property \"" + std::string(property) + "\" of the \"body2d\" component takes a finite number.");
    }
}

bool BodyComponent2D::Pool::followsNode(const Settings& settings) noexcept {
    return settings.sync == Sync::Node || (settings.sync == Sync::Type && settings.type == Body2D::Type::Kinematic);
}

bool BodyComponent2D::Pool::movesNode(const Settings& settings) noexcept {
    return settings.sync == Sync::Body || (settings.sync == Sync::Type && settings.type == Body2D::Type::Dynamic);
}

} // namespace haylen::physics2d
