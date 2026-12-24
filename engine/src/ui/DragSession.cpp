#include "haylen/ui/DragSession.hpp"

#include <algorithm>

#include "haylen/ui/Backend.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::ui {

void DragSession::hold(const PayloadView& value, const Backend& backend, math::Vec2 pressStart, math::Vec2 pressPosition) {
    payload.type.assign(value.type);
    payload.source.assign(value.source);
    payload.item.assign(value.item);
    payload.image.assign(value.image);
    start = pressStart;
    position = pressPosition;
    dragging = &backend;
    device = Device::Pointer;
    active = true;
    held = true;
    releasing = false;
    released = false;
    delivered = false;
}

void DragSession::release(math::Vec2 pressPosition) noexcept {
    if (!isDragged() || released) {
        return;
    }

    position = pressPosition;
    releasing = true;
}

void DragSession::carry(const PayloadView& value) {
    payload.type.assign(value.type);
    payload.source.assign(value.source);
    payload.item.assign(value.item);
    payload.image.assign(value.image);
    start = {};
    position = {};
    device = Device::Focus;
    active = true;
    held = false;
    releasing = false;
    released = false;
    delivered = false;
}

void DragSession::cancel() noexcept {
    active = false;
}

void DragSession::leave(const Backend& backend) noexcept {
    if (isDragged() && dragging == &backend) {
        active = false;
    }
}

// A drag of the pointer lives while its source holds it in every frame. A drag whose pointer lifted before the frame lets go where it lifted, so every target takes it in this frame whether it draws before or after the source, and a drag that its source let go of later is dropped through the next frame. Either way it ends after that, taken or not. The press of the areas tells both, since it also follows a finger that the UI holds from its pointer while a field edits.
void DragSession::advance(const Backend& backend) noexcept {
    if (!isDragged() || dragging != &backend) {
        return;
    }

    const ScrollArbiter::Press& press = backend.getScrollArbiter().getPress();
    const bool lifted = !released && press.lifted;
    if (lifted && !releasing) {
        position = backend.getPointer().getLastPosition();
    }

    if (releasing || lifted) {
        released = true;
    } else if (!held || !press.down) {
        active = false;
    }

    held = false;
    releasing = false;
}

bool DragSession::isAcceptedBy(std::span<const std::string> types) const noexcept {
    return active && std::ranges::find(types, payload.type) != types.end();
}

void DragSession::takeDrop() noexcept {
    delivered = true;
    if (device == Device::Focus) {
        active = false;
    }
}

} // namespace haylen::ui
