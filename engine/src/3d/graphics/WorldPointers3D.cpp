#include "3d/graphics/WorldPointers3D.hpp"

#include <algorithm>
#include <optional>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::graphics3d {

void WorldPointers3D::stop() noexcept {
    screen = nullptr;
    views.clear();
}

// The parts of a world hear of a view one after the other, so only the view that arrived last can be the same one.
void WorldPointers3D::noticeView(const RenderWorld3D::View& view) {
    if (!view.screenOrder || screen == nullptr) {
        return;
    }

    const auto known = std::ranges::find_if(views, [this](const std::shared_ptr<ScreenView>& entry) { return entry.get() == screen->getLast(); });
    if (known != views.end() && (*known)->shows(view)) {
        return;
    }

    const auto free = std::ranges::find_if(views, [](const std::shared_ptr<ScreenView>& entry) { return entry.use_count() == 1; });
    if (free != views.end()) {
        (*free)->show(view);
        screen->add(*free);
        return;
    }

    screen->add(views.emplace_back(std::make_shared<ScreenView>(*engine, view)));
}

WorldPointers3D::ScreenView::ScreenView(core::Engine& owner, const RenderWorld3D::View& view) : engine(&owner) {
    show(view);
}

void WorldPointers3D::ScreenView::show(const RenderWorld3D::View& view) {
    world = view.world;
    camera = view.camera;
    destination = view.destination;
    order = *view.screenOrder;
    origin = view.world->getOrigin();
}

bool WorldPointers3D::ScreenView::shows(const RenderWorld3D::View& view) const {
    return order == *view.screenOrder && world.lock() == view.world && camera == view.camera;
}

bool WorldPointers3D::ScreenView::covers(math::Vec2 point) const {
    const math::Rect2D& whole = destination;
    const math::Rect2D part = camera.scissor.value_or(camera.viewport);
    const math::Rect2D drawn{whole.x + part.x * whole.width, whole.y + part.y * whole.height, part.width * whole.width, part.height * whole.height};
    return drawn.contains(point) && camera.getViewArea(whole).contains(point);
}

nodes::PointerView::Aim WorldPointers3D::ScreenView::getAim(math::Vec2 point) const {
    const math::Ray3D ray = camera.getRay(point, destination);
    return {ray.origin.x, ray.origin.y, ray.origin.z, ray.direction.x, ray.direction.y, ray.direction.z};
}

bool WorldPointers3D::ScreenView::cast(const ui::PointerEvent& event, math::Vec2 point) {
    const std::shared_ptr<RenderWorld3D> shown = world.lock();
    return shown && shown->point(event, camera.getRay(point, destination), getReach());
}

nodes::PointerView::Sight WorldPointers3D::ScreenView::look(math::Vec2 point) const {
    const std::shared_ptr<RenderWorld3D> shown = world.lock();
    const std::optional<RenderWorld3D::Hit> hit = shown ? shown->castPointer(camera.getRay(point, destination), false, getReach()) : std::nullopt;
    if (!hit) {
        return {.world = shown.get()};
    }

    const std::uint64_t thing = (static_cast<std::uint64_t>(hit->instance.generation) << 32U) | hit->instance.slot;
    return {.world = shown.get(), .thing = thing, .part = hit->copy, .point = hit->point};
}

void WorldPointers3D::ScreenView::follow() {
    const std::shared_ptr<RenderWorld3D> shown = world.lock();
    if (shown && shown->getOrigin() != origin) {
        camera.shiftOrigin(shown->getOrigin() - origin);
        origin = shown->getOrigin();
    }
}

RenderWorld3D::RaycastOptions WorldPointers3D::ScreenView::getReach() const {
    return {.layers = camera.layers, .camera = &camera, .viewSize = Graphics3DPlugin::getViewSize(*engine, camera, destination)};
}

} // namespace haylen::graphics3d
