#include "2d/graphics/PointerComponent2D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "nodes/PointerFields.hpp"

namespace haylen::graphics2d {

PointerComponent2D::PointerComponent2D(core::TypeRegistry& types) : ComponentType(types.add<PointerTarget2D>()), shared(std::make_shared<NodePointers2D::Shared>()) {}

void PointerComponent2D::beginFrame(nodes::ScreenPointers* screen, double seconds, const input::GestureRecognizer::Settings& gestures, float doubleClickInterval, float pixelsPerPoint) {
    shared->screen = screen;
    shared->clock->beginFrame(seconds, gestures, doubleClickInterval, pixelsPerPoint);
}

void PointerComponent2D::stop() noexcept {
    shared->screen = nullptr;
}

PointerComponent2D::Found PointerComponent2D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<const Pool&>(place.pool).at(place.index);
}

bool PointerComponent2D::point(nodes2d::NodeTree2D& tree, const ui::PointerEvent& event, math::Vec2 point) const {
    const auto* pool = static_cast<const Pool*>(tree.getComponents().findComponents(*this));
    if (pool == nullptr) {
        return false;
    }

    // A listener may destroy the tree with its pool.
    const std::shared_ptr<NodePointers2D> pointers = pool->getPointers();
    return pointers->point(event, point, {});
}

core::Connection PointerComponent2D::listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const {
    const Pointer2D pointer(component);
    const Pointer2D::Kind kind = nodes::ComponentEvents::read<Pointer2D::Kind>(*this, event);
    return pointer.onEvent(kind, [slot = std::move(slot)](const Pointer2D::Event& told) { slot(core::Variant::fromMap(nodes::PointerFields::describe(told))); }, nodes::ComponentEvents::convert<const Pointer2D::Event&>(std::move(options)));
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 2D alone.
std::unique_ptr<nodes::ComponentPool> PointerComponent2D::createPool(nodes::NodeTree& tree) const {
    shared->type = weak_from_this();
    return std::make_unique<Pool>(*this, shared, static_cast<nodes2d::NodeTree2D&>(tree));
}

PointerComponent2D::Pool::Pool(const PointerComponent2D& pointerType, std::shared_ptr<NodePointers2D::Shared> services, nodes2d::NodeTree2D& tree) : ViewedPool2D(pointerType), shared(std::move(services)), pointers(std::make_shared<NodePointers2D>(shared, tree)) {
    shared->clock->add(pointers);
}

PointerComponent2D::Pool::~Pool() {
    for (const std::shared_ptr<PointerTarget2D>& target : targets) {
        target->alive = false;
    }

    pointers->detach();
}

void PointerComponent2D::Pool::add(const nodes::Node& node) {
    auto target = std::make_shared<PointerTarget2D>();
    target->node = nodes2d::Node2D::from(node);
    targets.push_back(std::move(target));
}

// The store runs no phase for a type without components, so the last one that leaves ends the hearing of the tree itself.
void PointerComponent2D::Pool::remove(std::size_t index) {
    targets[index]->alive = false;
    targets[index] = std::move(targets.back());
    targets.pop_back();
    pointers->setHearing(!targets.empty());
}

void PointerComponent2D::Pool::apply(std::size_t index) {
    targets[index]->check();
}

void PointerComponent2D::Pool::run(nodes::Phase, const Batch& batch) {
    bool hearing = false;
    for (std::size_t index = 0; index < targets.size(); ++index) {
        PointerTarget2D& target = *targets[index];
        target.active = batch.active[index] != 0;
        target.frame = shared->clock->getFrame();
        hearing = hearing || (target.active && target.interactive);
    }

    pointers->setHearing(hearing);
}

bool PointerComponent2D::Pool::isAnimating(std::span<const std::uint8_t>) const {
    return pointers->isWaiting();
}

void PointerComponent2D::Pool::see(const Renderer2D::ScreenPlacement& placement) {
    pointers->setPointsPerUnit(placement.pixelsPerUnit / shared->clock->getPixelsPerPoint());
    if (!pointers->isHearing() || shared->screen == nullptr) {
        return;
    }

    const auto free = std::ranges::find_if(views, [](const std::shared_ptr<ScreenView>& entry) { return entry.use_count() == 1; });
    if (free != views.end()) {
        (*free)->show(placement);
        shared->screen->add(*free);
        return;
    }

    shared->screen->add(views.emplace_back(std::make_shared<ScreenView>(pointers, placement)));
}

nodes::PointerView::Aim PointerComponent2D::Pool::ScreenView::getAim(math::Vec2 point) const {
    const math::Vec2 aim = toWorld(point);
    return {aim.x, aim.y, 0.0F, 0.0F, 0.0F, 0.0F};
}

bool PointerComponent2D::Pool::ScreenView::cast(const ui::PointerEvent& event, math::Vec2 point) {
    const std::shared_ptr<NodePointers2D> shown = pointers.lock();
    return shown && shown->point(event, toWorld(point), getSorting());
}

nodes::PointerView::Sight PointerComponent2D::Pool::ScreenView::look(math::Vec2 point) const {
    const std::shared_ptr<NodePointers2D> shown = pointers.lock();
    const math::Vec2 aim = toWorld(point);
    const std::optional<PointerSpace2D::Hit> hit = shown ? shown->findHit(aim, getSorting()) : std::nullopt;
    if (!hit) {
        return {.world = shown.get()};
    }

    return {.world = shown.get(), .thing = hit->node.getKey(), .point = {aim.x, aim.y, 0.0F}};
}

} // namespace haylen::graphics2d
