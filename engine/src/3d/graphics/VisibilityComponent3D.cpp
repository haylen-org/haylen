#include "3d/graphics/VisibilityComponent3D.hpp"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <utility>

#include "haylen/core/FailureList.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

VisibilityComponent3D::VisibilityComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType) : ComponentType(types.add<Settings>()), shared(std::make_shared<Shared>(Shared{.meshes = std::move(meshType)})) {}

void VisibilityComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("VisibilityComponent3D");
    type.defaults();
    type.field<&Settings::center>("center", {.flags = saved, .unit = "meters"});
    type.field<&Settings::size>("size", {.flags = saved, .unit = "meters"});
    type.field<&Settings::renderTargets>("renderTargets", {.flags = saved});
    type.property<&Settings::isOnScreen>("onScreen", {.flags = {.inspect = true}});
}

void VisibilityComponent3D::stop() noexcept {
    shared->meshes.reset();
    news.clear();
}

std::shared_ptr<VisibilityComponent3D::Watch> VisibilityComponent3D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<const Pool&>(place.pool).at(place.index);
}

core::Connection VisibilityComponent3D::listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const {
    const Visibility3D visibility(component);
    const Visibility3D::Event kind = nodes::ComponentEvents::read<Visibility3D::Event>(*this, event);
    auto typed = [slot = std::move(slot)] { slot({}); };
    auto typedOptions = nodes::ComponentEvents::convert<>(std::move(options));
    return kind == Visibility3D::Event::Enter ? visibility.onEnter(std::move(typed), std::move(typedOptions)) : visibility.onExit(std::move(typed), std::move(typedOptions));
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> VisibilityComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, shared, static_cast<nodes3d::NodeTree3D&>(tree));
}

void VisibilityComponent3D::endViews() {
    for (const std::weak_ptr<Sight>& entry : shared->trees) {
        const std::shared_ptr<Sight> sight = entry.lock();
        if (!sight || sight->frame != shared->frame) {
            continue;
        }

        for (const std::shared_ptr<Watch>& watch : sight->watches) {
            const bool seen = std::exchange(watch->seen, false);
            if (std::exchange(watch->settings.onScreen, seen) != seen) {
                news.push_back({.watch = watch, .entered = seen});
            }
        }
    }
}

// The listeners run code of the app, which may add and remove components and draw, so they hear notices that nothing adds to.
void VisibilityComponent3D::beginFrame() {
    ++shared->frame;
    std::swap(news, telling);
    core::FailureList failures;
    for (const Notice& notice : telling) {
        if (notice.watch->removed) {
            continue;
        }

        try {
            (notice.entered ? notice.watch->entered : notice.watch->exited).emit();
        } catch (const std::exception&) {
            failures.add(std::current_exception());
        }
    }

    telling.clear();
    failures.raise();
}

// It keeps no instance in the world.
void VisibilityComponent3D::Sight::prepare(RenderWorld3D&) {}

void VisibilityComponent3D::Sight::leave(RenderWorld3D&) noexcept {}

// A box near a corner of the view may count as seen though it lies outside, as in the culling of the meshes.
void VisibilityComponent3D::Sight::see(const RenderWorld3D::View& view) {
    const math::Rect2D area = view.camera.getViewArea(view.destination);
    if (view.hidden || watches.empty() || !(area.width > 0.0F && area.height > 0.0F)) {
        return;
    }

    const math::Frustum3D frustum = view.camera.getFrustum(area, view.destination);
    for (const std::shared_ptr<Watch>& watch : watches) {
        const Settings& settings = watch->settings;
        if (watch->seen || !watch->active || (!view.screenOrder && !settings.renderTargets) || (view.camera.layers & watch->node.getLayers()) == 0 || !watch->node.isWorldVisible()) {
            continue;
        }

        const math::Box3D box = math::Box3D::fromCenter(settings.center, settings.size).transformed(watch->node.getWorldMatrix());
        watch->seen = frustum.classify(box) != math::Frustum3D::Containment::Outside;
    }
}

VisibilityComponent3D::Pool::Pool(const VisibilityComponent3D& visibilityType, std::shared_ptr<Shared> services, nodes3d::NodeTree3D& owner) : ComponentPool(visibilityType), shared(std::move(services)), tree(owner), sight(std::make_shared<Sight>()) {
    std::erase_if(shared->trees, [](const std::weak_ptr<Sight>& entry) { return entry.expired(); });
    shared->trees.push_back(sight);
}

VisibilityComponent3D::Pool::~Pool() {
    for (const std::shared_ptr<Watch>& watch : sight->watches) {
        watch->removed = true;
    }

    if (attached) {
        attached->removePart(*sight);
    }
}

void VisibilityComponent3D::Pool::add(const nodes::Node& node) {
    auto watch = std::make_shared<Watch>();
    watch->node = nodes3d::Node3D::from(node);
    sight->watches.push_back(std::move(watch));
}

void VisibilityComponent3D::Pool::remove(std::size_t index) {
    std::vector<std::shared_ptr<Watch>>& watches = sight->watches;
    watches[index]->removed = true;
    watches[index] = std::move(watches.back());
    watches.pop_back();
}

void VisibilityComponent3D::Pool::apply(std::size_t index) {
    const Settings& settings = sight->watches[index]->settings;
    if (!settings.center.isFinite() || !settings.size.isFinite() || settings.size.x < 0.0F || settings.size.y < 0.0F || settings.size.z < 0.0F) {
        throw std::invalid_argument("The box of a \"visibility3d\" component takes a finite \"center\" and a finite \"size\" of at least 0.");
    }
}

// The render world of a tree comes with the first thing that shows in it, so each frame looks for it.
void VisibilityComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<RenderWorld3D> world = shared->meshes ? shared->meshes->find(tree) : nullptr;
    if (world != attached) {
        if (attached) {
            attached->removePart(*sight);
        }

        attached = world;
        if (world) {
            world->addPart(sight);
        }
    }

    sight->frame = shared->frame;
    for (std::size_t index = 0; index < batch.active.size(); ++index) {
        sight->watches[index]->active = batch.active[index] != 0;
    }
}

} // namespace haylen::graphics3d
