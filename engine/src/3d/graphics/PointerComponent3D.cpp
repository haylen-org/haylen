#include "3d/graphics/PointerComponent3D.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

PointerComponent3D::PointerComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType) : ComponentType(types.add<PointerTarget3D>()), shared(std::make_shared<NodePointers3D::Shared>(NodePointers3D::Shared{.meshes = std::move(meshType)})) {}

void PointerComponent3D::connect(std::shared_ptr<BehaviorComponent3D> graphs, ModelCopies3D* models, std::shared_ptr<WorldPointers3D> screen) {
    shared->type = weak_from_this();
    shared->behaviors = std::move(graphs);
    shared->copies = models;
    shared->screen = std::move(screen);
}

void PointerComponent3D::stop() noexcept {
    shared->meshes.reset();
    shared->behaviors.reset();
    shared->screen.reset();
    shared->copies = nullptr;
}

void PointerComponent3D::beginFrame(double seconds, const input::GestureRecognizer::Settings& gestures, float doubleClickInterval, float pixelsPerPoint) {
    ++shared->frame;
    shared->seconds += seconds;
    shared->longPressDuration = gestures.longPressDuration;
    shared->pressSeries = gestures.getPressSeries(doubleClickInterval);
    shared->pixelsPerPoint = pixelsPerPoint;
    updating.clear();
    for (const std::weak_ptr<NodePointers3D>& entry : shared->trees) {
        if (std::shared_ptr<NodePointers3D> pointers = entry.lock()) {
            updating.push_back(std::move(pointers));
        }
    }

    core::FailureList failures;
    for (const std::shared_ptr<NodePointers3D>& pointers : updating) {
        try {
            pointers->update();
        } catch (const std::exception&) {
            failures.add(std::current_exception());
        }
    }

    updating.clear();
    failures.raise();
}

PointerComponent3D::Found PointerComponent3D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<const Pool&>(place.pool).at(place.index);
}

core::Connection PointerComponent3D::listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const {
    const Pointer3D pointer(component);
    const Pointer3D::Kind kind = nodes::ComponentEvents::read<Pointer3D::Kind>(*this, event);
    return pointer.onEvent(kind, [slot = std::move(slot)](const Pointer3D::Event& told) { slot(describe(told)); }, nodes::ComponentEvents::convert<const Pointer3D::Event&>(std::move(options)));
}

core::Variant PointerComponent3D::describe(const Pointer3D::Event& event) {
    using core::Variant;
    std::vector<std::pair<std::string, Variant>> fields{
        {"device", Variant::of(core::EnumNames<ui::PointerEvent::Device>::name(event.device))}, {"id", Variant::fromInteger(static_cast<std::int64_t>(event.id))}, {"button", Variant::of(core::EnumNames<input::MouseButton>::name(event.button))}, {"modifiers", Variant::fromMap({{"shift", Variant::of(event.modifiers.shift)}, {"control", Variant::of(event.modifiers.control)}, {"alt", Variant::of(event.modifiers.alt)}, {"super", Variant::of(event.modifiers.super)}})}, {"ray", Variant::fromMap({{"origin", Variant::of(event.ray.origin)}, {"direction", Variant::of(event.ray.direction)}})}, {"node", Variant::of(event.node.getKey())}, {"point", Variant::of(event.point)}, {"clicks", Variant::of(event.clicks)}, {"cancelled", Variant::of(event.cancelled)}, {"travel", Variant::of(event.travel)}, {"delta", Variant::of(event.delta)}, {"scale", Variant::of(event.scale)}, {"turn", Variant::of(event.turn)},
    };
    if (event.hit) {
        const RenderWorld3D::Hit& hit = *event.hit;
        fields.emplace_back("copy", Variant::of(hit.copy));
        fields.emplace_back("submesh", Variant::of(hit.submesh));
        fields.emplace_back("normal", Variant::of(hit.normal));
        fields.emplace_back("smoothNormal", Variant::of(hit.smoothNormal));
        fields.emplace_back("uv", Variant::of(hit.uv));
        fields.emplace_back("front", Variant::of(hit.front));
        fields.emplace_back("cap", Variant::of(hit.cap));
        fields.emplace_back("distance", Variant::of(hit.distance));
        if (!hit.cap) {
            fields.emplace_back("triangle", Variant::of(hit.triangle));
        }
    }

    return Variant::fromMap(std::move(fields));
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> PointerComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, shared, static_cast<nodes3d::NodeTree3D&>(tree));
}

PointerComponent3D::Pool::Pool(const PointerComponent3D& pointerType, std::shared_ptr<NodePointers3D::Shared> services, nodes3d::NodeTree3D& owner) : ComponentPool(pointerType), shared(std::move(services)), tree(owner), pointers(std::make_shared<NodePointers3D>(shared, owner)) {
    std::erase_if(shared->trees, [](const std::weak_ptr<NodePointers3D>& entry) { return entry.expired(); });
    shared->trees.push_back(pointers);
}

PointerComponent3D::Pool::~Pool() {
    for (const std::shared_ptr<PointerTarget3D>& target : targets) {
        target->alive = false;
    }

    if (attached) {
        attached->removePart(*pointers);
    }

    pointers->detach();
}

void PointerComponent3D::Pool::add(const nodes::Node& node) {
    auto target = std::make_shared<PointerTarget3D>();
    target->node = nodes3d::Node3D::from(node);
    targets.push_back(std::move(target));
}

// The store runs no phase for a type without components, so the last one that leaves ends the hearing of the tree itself.
void PointerComponent3D::Pool::remove(std::size_t index) {
    targets[index]->alive = false;
    targets[index] = std::move(targets.back());
    targets.pop_back();
    pointers->setHearing(!targets.empty());
}

void PointerComponent3D::Pool::apply(std::size_t index) {
    targets[index]->check();
}

void PointerComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<RenderWorld3D> world = shared->meshes ? shared->meshes->find(tree) : nullptr;
    if (world != attached) {
        if (attached) {
            attached->removePart(*pointers);
        }

        attached = world;
        pointers->setWorld(world);
        if (world) {
            world->addPart(pointers);
        }
    }

    bool hearing = false;
    for (std::size_t index = 0; index < targets.size(); ++index) {
        PointerTarget3D& target = *targets[index];
        target.active = batch.active[index] != 0;
        target.frame = shared->frame;
        hearing = hearing || (target.active && target.interactive);
    }

    pointers->setHearing(hearing);
}

bool PointerComponent3D::Pool::isAnimating(std::span<const std::uint8_t>) const {
    return pointers->isWaiting();
}

} // namespace haylen::graphics3d
