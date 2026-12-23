#include "3d/graphics/PointerComponent3D.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>

#include "haylen/3d/nodes/Node3D.hpp"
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

void PointerComponent3D::beginFrame(double seconds, const input::GestureRecognizer::Settings& gestures, float pixelsPerPoint) {
    ++shared->frame;
    shared->seconds += seconds;
    shared->longPressDuration = gestures.longPressDuration;
    shared->clickInterval = gestures.doubleTapInterval;
    shared->pixelsPerPoint = pixelsPerPoint;
    updating.clear();
    for (const std::weak_ptr<NodePointers3D>& entry : shared->trees) {
        if (std::shared_ptr<NodePointers3D> pointers = entry.lock()) {
            updating.push_back(std::move(pointers));
        }
    }

    std::exception_ptr failure;
    for (const std::shared_ptr<NodePointers3D>& pointers : updating) {
        try {
            pointers->update();
        } catch (const std::exception&) {
            failure = failure ? failure : std::current_exception();
        }
    }

    updating.clear();
    if (failure) {
        std::rethrow_exception(failure);
    }
}

PointerComponent3D::Found PointerComponent3D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<const Pool&>(place.pool).at(place.index);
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
