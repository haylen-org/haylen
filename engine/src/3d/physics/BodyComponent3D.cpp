#include "3d/physics/BodyComponent3D.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/physics/ComponentValues3D.hpp"
#include "haylen/3d/nodes/NodePlacer3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/SensorEvent3D.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::physics3d {

BodyComponent3D::BodyComponent3D(core::TypeRegistry& types, std::shared_ptr<const TreeWorlds3D> attachments, std::shared_ptr<const VehicleComponent3D> vehicles) : ComponentType(types.add<Settings>()), worlds(std::move(attachments)), vehicleType(std::move(vehicles)) {}

void BodyComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("BodyComponent3D");
    type.defaults();
    type.field<&Settings::type>("type", {.flags = saved});
    type.field<&Settings::shape>("shape", {.flags = saved});
    type.field<&Settings::size>("size", {.flags = saved, .unit = "meters"});
    type.field<&Settings::mass>("mass", {.flags = saved, .unit = "kilograms"});
    type.field<&Settings::friction>("friction", {.flags = saved});
    type.field<&Settings::restitution>("restitution", {.flags = saved});
    type.field<&Settings::linearDamping>("linearDamping", {.flags = saved});
    type.field<&Settings::angularDamping>("angularDamping", {.flags = saved});
    type.field<&Settings::gravityScale>("gravityScale", {.flags = saved});
    type.field<&Settings::sensor>("sensor", {.flags = saved});
    type.nested<&Settings::events, &Body3D::Events::contact>("contactEvents", {.flags = saved});
    type.nested<&Settings::events, &Body3D::Events::hit>("hitEvents", {.flags = saved});
    type.nested<&Settings::events, &Body3D::Events::sensor>("sensorEvents", {.flags = saved});
    type.field<&Settings::sync>("sync", {.flags = saved});
}

std::optional<Body3D> BodyComponent3D::findBody(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    const Entry& entry = static_cast<const Pool&>(place.pool).at(place.index);
    if (!entry.body || !entry.body->isValid()) {
        return std::nullopt;
    }

    return entry.body;
}

nodes3d::Node3D BodyComponent3D::findNode(const nodes3d::NodeTree3D& tree, const Body3D& body) const noexcept {
    const nodes::ComponentStore& components = tree.getComponents();
    if (const auto* bodies = static_cast<const Pool*>(components.findComponents(*this))) {
        if (const nodes3d::Node3D node = bodies->findNode(body); node.isValid()) {
            return node;
        }
    }

    const auto* vehicles = static_cast<const VehicleComponent3D::Pool*>(components.findComponents(*vehicleType));
    return vehicles != nullptr ? vehicles->findNode(body) : nodes3d::Node3D();
}

BodyEvents3D::Signals& BodyComponent3D::getSignals(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<Pool&>(place.pool).getSignals(place.index);
}

core::Connection BodyComponent3D::listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const {
    const BodyEvents3D events(component);
    const BodyEvents3D::Kind kind = nodes::ComponentEvents::read<BodyEvents3D::Kind>(*this, event);
    return events.onEvent(kind, [slot = std::move(slot)](const BodyEvents3D::Event& told) { slot(describe(told)); }, nodes::ComponentEvents::convert<const BodyEvents3D::Event&>(std::move(options)));
}

core::Variant BodyComponent3D::describe(const BodyEvents3D::Event& event) {
    using core::Variant;
    const ContactEvent3D& contact = event.contact;
    std::vector<std::pair<std::string, Variant>> fields{{"body", Variant::fromInteger(static_cast<std::int64_t>(contact.first.getId()))}, {"other", Variant::fromInteger(static_cast<std::int64_t>(contact.second.getId()))}, {"node", Variant::of(event.node.isValid() ? event.node.getKey() : 0)}};
    if (event.kind == BodyEvents3D::Kind::ContactBegin || event.kind == BodyEvents3D::Kind::ContactEnd || event.kind == BodyEvents3D::Kind::Hit) {
        std::vector<Variant> points;
        for (const ContactPoint3D& point : contact.getPoints()) {
            points.push_back(Variant::fromMap({{"point", Variant::of(point.point)}, {"separation", Variant::of(point.separation)}, {"normalImpulse", Variant::of(point.normalImpulse)}}));
        }

        fields.emplace_back("normal", Variant::of(contact.normal));
        fields.emplace_back("speed", Variant::of(contact.speed));
        fields.emplace_back("tangentImpulse", Variant::of(contact.tangentImpulse));
        fields.emplace_back("points", Variant::fromList(std::move(points)));
    }

    return Variant::fromMap(std::move(fields));
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> BodyComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

BodyComponent3D::Pool::Pool(const BodyComponent3D& bodyType, nodes3d::NodeTree3D& owner) noexcept : ComponentPool(bodyType), worlds(bodyType.worlds), clock(bodyType.clock), tree(owner) {
    tree.setTrackingPlaces(true);
}

BodyComponent3D::Pool::~Pool() {
    tree.setTrackingPlaces(false);
    attach(nullptr);
    for (Entry& entry : entries) {
        release(entry);
    }
}

void BodyComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes3d::Node3D::from(node)});
    active.push_back(1);
    pending.push_back(entries.size() - 1);
    bySlot[node.getIndex()] = entries.size() - 1;
}

// The last entry moves into the place that frees, so every list that names it by its place follows it there.
void BodyComponent3D::Pool::remove(std::size_t index) {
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

void BodyComponent3D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const Settings& settings = entry.settings;
    constexpr std::string_view kComponent = "body3d";
    ComponentValues3D::requireFinite(kComponent, "size", settings.size);
    if (settings.mass) {
        ComponentValues3D::requireFinite(kComponent, "mass", *settings.mass);
    }
    ComponentValues3D::requireFinite(kComponent, "friction", settings.friction);
    ComponentValues3D::requireFinite(kComponent, "restitution", settings.restitution);
    ComponentValues3D::requireFinite(kComponent, "linearDamping", settings.linearDamping);
    ComponentValues3D::requireFinite(kComponent, "angularDamping", settings.angularDamping);
    ComponentValues3D::requireFinite(kComponent, "gravityScale", settings.gravityScale);
    if (settings.type == Body3D::Type::Static && settings.sync != Sync::Type) {
        throw std::invalid_argument("The property \"sync\" of the \"body3d\" component of a static body must be \"type\", since a static body never moves.");
    }
    if (!entry.pending) {
        entry.pending = true;
        pending.push_back(index);
    }
}

// A tree that changes its world lets go of every body first. The run then follows the nodes that turned on or off, builds what waits, reads where the nodes that bodies follow stand and places the nodes of the bodies that move them.
void BodyComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<PhysicsWorld3D> world = worlds->find(tree);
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
    readGoals();
    followPlaced();
    placeAwake(*world, batch);

    // The places that the bodies gave their nodes in this run are no places that somebody else set.
    written.clear();
    tree.takePlaced(written);
}

BodyEvents3D::Signals& BodyComponent3D::Pool::getSignals(std::size_t index) {
    Entry& entry = entries[index];
    if (!entry.signals) {
        entry.signals = std::make_shared<BodyEvents3D::Signals>();
        ++listenedCount;
    }

    return *entry.signals;
}

void BodyComponent3D::Pool::attach(const std::shared_ptr<PhysicsWorld3D>& world) {
    if (attached) {
        followHook.disconnect();
        reportHook.disconnect();
        originHook.disconnect();
    }

    attached = world;
    if (attached) {
        followHook = attached->addStepHook(PhysicsWorld3D::StepPhase::Before, [this](float stepSeconds) { prepareStep(stepSeconds); });
        reportHook = attached->addStepHook(PhysicsWorld3D::StepPhase::After, [this](float) { report(); });
        originHook = attached->addOriginHook([this](math::Vec3 offset) { shift(offset); });
    }
}

void BodyComponent3D::Pool::report() const {
    if (listenedCount == 0) {
        return;
    }

    using Kind = BodyEvents3D::Kind;
    std::vector<Notice> notices;
    const PhysicsWorld3D& world = *attached;
    for (const auto& [kind, contacts] : {std::pair(Kind::ContactBegin, &world.getContactBegins()), std::pair(Kind::ContactEnd, &world.getContactEnds()), std::pair(Kind::Hit, &world.getContactHits())}) {
        for (const ContactEvent3D& contact : *contacts) {
            collect(kind, contact, notices);
        }
    }

    for (const auto& [kind, overlaps] : {std::pair(Kind::SensorBegin, &world.getSensorBegins()), std::pair(Kind::SensorEnd, &world.getSensorEnds())}) {
        for (const SensorEvent3D& overlap : *overlaps) {
            collect(kind, {.first = overlap.sensor, .second = overlap.visitor}, notices);
        }
    }

    for (const Notice& notice : notices) {
        (*notice.signals)[static_cast<std::size_t>(notice.event.kind)].emit(notice.event);
    }
}

void BodyComponent3D::Pool::collect(BodyEvents3D::Kind kind, const ContactEvent3D& contact, std::vector<Notice>& notices) const {
    collectSide(kind, contact, notices);

    ContactEvent3D turned = contact;
    std::swap(turned.first, turned.second);
    turned.normal = -contact.normal;
    collectSide(kind, turned, notices);
}

nodes3d::Node3D BodyComponent3D::Pool::findNode(const Body3D& body) const noexcept {
    const auto found = byBody.find(body.getId());
    return found != byBody.end() && entries[found->second].body == body ? entries[found->second].node : nodes3d::Node3D();
}

void BodyComponent3D::Pool::collectSide(BodyEvents3D::Kind kind, const ContactEvent3D& contact, std::vector<Notice>& notices) const {
    const auto found = byBody.find(contact.first.getId());
    if (found == byBody.end()) {
        return;
    }

    const std::shared_ptr<BodyEvents3D::Signals>& signals = entries[found->second].signals;
    if (!signals || (*signals)[static_cast<std::size_t>(kind)].size() == 0) {
        return;
    }

    notices.push_back({.signals = signals, .event = {.kind = kind, .contact = contact, .node = static_cast<const BodyComponent3D&>(getType()).findNode(tree, contact.second)}});
}

void BodyComponent3D::Pool::releaseAll() {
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
void BodyComponent3D::Pool::release(Entry& entry) {
    if (entry.body && entry.body->isValid()) {
        entry.body->destroy();
    }

    entry.body.reset();
    entry.world.reset();
    entry.goal.reset();
}

void BodyComponent3D::Pool::followActive(const Batch& batch) {
    if (std::ranges::equal(active, batch.active)) {
        return;
    }

    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (active[index] == batch.active[index]) {
            continue;
        }

        active[index] = batch.active[index];
        Entry& entry = entries[index];
        entry.goal.reset();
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
void BodyComponent3D::Pool::rest(const Entry& entry) {
    Body3D body = *entry.body;
    body.setEnabled(false);
    if (body.getType() != Body3D::Type::Static) {
        body.setLinearVelocity({});
        body.setAngularVelocity({});
    }
}

void BodyComponent3D::Pool::resume(const Entry& entry) {
    Body3D body = *entry.body;
    body.setTransform({.position = entry.node.getWorldPosition(), .rotation = entry.node.getWorldRotation()});
    body.setEnabled(true);
}

void BodyComponent3D::Pool::forget(std::size_t index) {
    const Entry& entry = entries[index];
    if (!entry.body) {
        return;
    }

    const std::uint64_t id = entry.body->getId();
    byBody.erase(id);
    std::erase(following, id);
}

// A body whose node is off waits for its node to turn on. A body that does not build waits for a change of its properties, while the bodies after it keep their turn for the next run.
void BodyComponent3D::Pool::buildPending(const std::shared_ptr<PhysicsWorld3D>& world, const Batch& batch) {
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

void BodyComponent3D::Pool::build(std::size_t index, const std::shared_ptr<PhysicsWorld3D>& world) {
    forget(index);
    Entry& entry = entries[index];
    release(entry);

    const Settings& settings = entry.settings;
    CollisionShape3D::Settings shapeOptions;
    switch (settings.shape) {
    case Shape::Box:
        shapeOptions.geometry = CollisionShape3D::Box{.size = settings.size};
        break;
    case Shape::Sphere:
        shapeOptions.geometry = CollisionShape3D::Sphere{.radius = settings.size.x * 0.5F};
        break;
    case Shape::Capsule:
        shapeOptions.geometry = CollisionShape3D::Capsule{.height = settings.size.y, .radius = settings.size.x * 0.5F};
        break;
    case Shape::Cylinder:
        shapeOptions.geometry = CollisionShape3D::Cylinder{.height = settings.size.y, .radius = settings.size.x * 0.5F};
        break;
    }

    try {
        const Body3D::Options options{.type = settings.type, .shape = world->getBackend().createShape(shapeOptions), .position = entry.node.getWorldPosition(), .rotation = entry.node.getWorldRotation(), .mass = settings.mass, .linearDamping = settings.linearDamping, .angularDamping = settings.angularDamping, .gravityScale = settings.gravityScale, .friction = settings.friction, .restitution = settings.restitution, .sensor = settings.sensor, .events = settings.events};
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

void BodyComponent3D::Pool::readGoals() {
    for (const std::uint64_t id : following) {
        const std::size_t index = byBody.at(id);
        Entry& entry = entries[index];
        if (active[index] != 0) {
            entry.goal = Body3D::Transform{.position = entry.node.getWorldPosition(), .rotation = entry.node.getWorldRotation()};
        }
    }
}

// A place that a script gives a node in a fixed step counts in that step, so the steps that a match plays again after a rollback move the body as they did the first time.
void BodyComponent3D::Pool::prepareStep(float stepSeconds) {
    followPlaced();
    follow(stepSeconds);
}

// A body moves through its velocities, so it pushes and carries what it meets. The steps that the frame still owes share the way, so the body moves evenly on a display slower than the steps and never passes its node on a faster one.
void BodyComponent3D::Pool::follow(float stepSeconds) const {
    if (stepSeconds <= 0.0F) {
        return;
    }

    const auto owedSteps = clock != nullptr ? static_cast<float>(clock->getOwedFixedSteps()) : 0.0F;
    const float seconds = stepSeconds * (1.0F + owedSteps);
    for (const std::uint64_t id : following) {
        const Entry& entry = entries[byBody.at(id)];
        if (entry.goal && entry.body->isValid()) {
            Body3D body = *entry.body;
            body.moveTo(*entry.goal, seconds);
        }
    }
}

void BodyComponent3D::Pool::shift(math::Vec3 offset) {
    for (const std::uint64_t id : following) {
        Entry& entry = entries[byBody.at(id)];
        if (entry.goal) {
            entry.goal->position -= offset;
        }
    }
}

// A place that the app gives the node of a body that moves its node, such as a respawn, teleports the body there with its velocities, so the picture and the collision never part. What the app did not set stays as the body has it, since the node of a body in a world that interpolates shows it between two steps.
void BodyComponent3D::Pool::followPlaced() {
    written.clear();
    tree.takePlaced(written);
    for (const nodes::NodeTree::Placed& node : written) {
        const auto found = bySlot.find(node.slot);
        if (found == bySlot.end() || active[found->second] == 0) {
            continue;
        }

        const Entry& entry = entries[found->second];
        if (movesNode(entry.settings) && entry.body && entry.body->isValid()) {
            Body3D body = *entry.body;
            body.setTransform({.position = node.position ? entry.node.getWorldPosition() : body.getPosition(), .rotation = node.rotation ? entry.node.getWorldRotation() : body.getRotation()});
            body.setAwake(true);
        }
    }
}

void BodyComponent3D::Pool::placeAwake(PhysicsWorld3D& world, const Batch& batch) {
    world.collectAwakeBodies(awake);
    placing.clear();
    for (const Body3D& body : awake) {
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
bool BodyComponent3D::Pool::place(const Entry& entry, bool blend) const {
    const Body3D& body = *entry.body;
    const bool interpolate = blend && entry.world->isInterpolating() && clock != nullptr;
    const Body3D::Transform shown = interpolate ? entry.world->getInterpolatedTransform(body, static_cast<float>(clock->getInterpolation())) : body.getTransform();
    nodes3d::Node3D node = entry.node;
    if (!nodes3d::NodePlacer3D::placeInWorld(node, shown.position)) {
        return false;
    }

    node.setWorldRotation(shown.rotation);
    return true;
}

bool BodyComponent3D::Pool::followsNode(const Settings& settings) noexcept {
    return settings.sync == Sync::Node || (settings.sync == Sync::Type && settings.type == Body3D::Type::Kinematic);
}

bool BodyComponent3D::Pool::movesNode(const Settings& settings) noexcept {
    return settings.sync == Sync::Body || (settings.sync == Sync::Type && settings.type == Body3D::Type::Dynamic);
}

} // namespace haylen::physics3d
