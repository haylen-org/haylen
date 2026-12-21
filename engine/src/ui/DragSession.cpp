#include "haylen/ui/DragSession.hpp"

#include <algorithm>

namespace haylen::ui {

void DragSession::hold(const PayloadView& value, math::Vec2 pressStart, math::Vec2 pressPosition) {
    payload.type.assign(value.type);
    payload.source.assign(value.source);
    payload.item.assign(value.item);
    payload.image.assign(value.image);
    start = pressStart;
    position = pressPosition;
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

// A drag of the pointer lives while its source holds it in every frame. A drag whose pointer lifted before the frame lets go where it lifted, so every target takes it in this frame whether it draws before or after the source, and a drag that its source let go of later is dropped through the next frame. Either way it ends after that, taken or not.
void DragSession::advance(bool pointerDown, math::Vec2 lastPosition) noexcept {
    if (!isDragged()) {
        return;
    }

    const bool lifted = !released && !pointerDown;
    if (lifted && !releasing) {
        position = lastPosition;
    }

    if (releasing || lifted) {
        released = true;
    } else if (!held) {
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
