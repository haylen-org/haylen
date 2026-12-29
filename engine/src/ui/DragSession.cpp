#include "haylen/ui/DragSession.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/ui/Backend.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::ui {

bool DragSession::hold(const Component& source, const PayloadView& value, const Pull& pull) {
    if (refused && dragging == &pull.backend) {
        return false;
    }

    if (!isDragged() || !isFrom(value.source, value.item)) {
        grab = pull.start - pull.home;
    }

    payload.type.assign(value.type);
    payload.source.assign(value.source);
    payload.item.assign(value.item);
    payload.image.assign(value.image);
    start = pull.start;
    position = pull.position;
    offset = pull.position - grab - pull.home;
    dragging = &pull.backend;
    holder = &source;
    device = Device::Pointer;
    active = true;
    held = true;
    releasing = false;
    released = false;
    delivered = false;
    returning = false;
    refused = false;
    return true;
}

void DragSession::release(math::Vec2 pressPosition) noexcept {
    if (!isDragged() || released) {
        return;
    }

    position = pressPosition;
    releasing = true;
}

void DragSession::carry(const Component& source, const PayloadView& value) {
    payload.type.assign(value.type);
    payload.source.assign(value.source);
    payload.item.assign(value.item);
    payload.image.assign(value.image);
    start = {};
    position = {};
    holder = &source;
    device = Device::Focus;
    active = true;
    held = false;
    releasing = false;
    released = false;
    delivered = false;
    returning = false;
}

void DragSession::cancel() noexcept {
    active = false;
}

void DragSession::handOver(const Component& from, const Component& to) noexcept {
    if (holder == &from) {
        holder = &to;
    }
}

void DragSession::forget(const Component& source) noexcept {
    if (holder == &source) {
        active = false;
        returning = false;
        holder = nullptr;
    }
}

void DragSession::putBack() noexcept {
    if (isDragged() && !released) {
        refused = true;
        finish();
    }
}

void DragSession::finish() noexcept {
    active = false;
    returning = !delivered;
}

bool DragSession::isPulling(const Component& source, std::string_view item) const noexcept {
    return isDragged() && holder == &source && payload.item == item;
}

std::optional<math::Vec2> DragSession::findOffset(const Component& source, std::string_view item) const noexcept {
    const bool gliding = returning && holder == &source && payload.item == item;
    return gliding || isPulling(source, item) ? std::optional(offset) : std::nullopt;
}

void DragSession::leave(const Backend& backend) noexcept {
    if (device == Device::Pointer && dragging == &backend) {
        active = false;
        returning = false;
    }
}

// A drag of the pointer lives while its source holds it in every frame. A drag whose pointer lifted before the frame lets go where it lifted, so every target takes it in this frame whether it draws before or after the source, and a drag that its source let go of later is dropped through the next frame. Either way it ends after that, taken or not. The pointer of the UI reads a press that ended between two frames in the frames after them, so such a drag waits until the pointer lies where it let go. The press of the areas tells both, since it also follows a finger that the UI holds from its pointer while a field edits.
void DragSession::advance(const Backend& backend, float delta, bool reducedMotion) noexcept {
    if (dragging != &backend) {
        return;
    }

    const ScrollArbiter::Press& press = backend.getScrollArbiter().getPress();
    refused = refused && (press.down || press.lifted) && !press.began;
    if (returning) {
        offset = offset * std::exp(-kReturnSpeed * delta);
        returning = !reducedMotion && offset.getLengthSquared() > kReturnedDistance * kReturnedDistance;
    }

    if (!isDragged()) {
        return;
    }

    if (releasing && backend.hasWaitingPointer()) {
        return;
    }

    const bool lifted = !released && press.lifted;
    if (lifted && !releasing) {
        position = backend.getPointer().getLastPosition();
    }

    if (releasing || lifted) {
        released = true;
    } else if (!held || !press.down) {
        finish();
        returning = returning && !reducedMotion;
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
