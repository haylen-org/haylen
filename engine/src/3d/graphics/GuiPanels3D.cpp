#include "3d/graphics/GuiPanels3D.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "3d/graphics/BillboardKit3D.hpp"
#include "haylen/3d/graphics/GuiPanel3D.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Ui.hpp"

namespace haylen::graphics3d {

GuiPanels3D::GuiPanels3D(core::Engine& owner, ui::Ui& interface, std::shared_ptr<BillboardKit3D> sharedKit, std::shared_ptr<WorldPointers3D> worldPointers, core::Lifetime lifetime) : engine(&owner), ui(&interface), kit(std::move(sharedKit)), pointers(std::move(worldPointers)), watcher(std::make_shared<Presses>(*this)) {
    ui->addLayer(watcher, std::move(lifetime));
}

void GuiPanels3D::stop() noexcept {
    ui->removeLayer(*watcher);
    engine = nullptr;
    ui = nullptr;
    focused = nullptr;
}

void GuiPanels3D::add(GuiPanel3D& panel) {
    panels.push_back(&panel);
}

void GuiPanels3D::remove(const GuiPanel3D& panel) noexcept {
    std::erase(panels, &panel);
    if (focused == panel.getSurface().get()) {
        focused = nullptr;
    }
}

void GuiPanels3D::focus(const ui::Surface& surface) {
    ui->setFocusedSurface(&surface);
    focused = &surface;
}

bool GuiPanels3D::endViews() noexcept {
    for (GuiPanel3D* panel : panels) {
        panel->endViews();
    }

    drew = true;
    return !std::exchange(stale, false);
}

bool GuiPanels3D::settle() {
    const bool wasMoving = std::exchange(moving, false);
    if (!std::exchange(drew, false)) {
        return wasMoving;
    }

    ++frame;
    bool changed = false;
    for (GuiPanel3D* panel : panels) {
        changed = panel->settle() || changed;
    }

    return changed || wasMoving;
}

bool GuiPanels3D::Presses::hitTest(math::Vec2) const {
    return false;
}

bool GuiPanels3D::Presses::handlePointer(const ui::PointerEvent& event) {
    if (event.kind == ui::PointerEvent::Kind::Down && panels.focused != nullptr) {
        const ui::Surface* held = std::exchange(panels.focused, nullptr);
        if (panels.ui->getFocusedSurface() == held) {
            panels.ui->setFocusedSurface(nullptr);
        }
    }

    return false;
}

} // namespace haylen::graphics3d
