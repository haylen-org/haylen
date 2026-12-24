#include "xr/TrackedMemory.hpp"

#include <cstring>
#include <format>

#include "haylen/core/ContractError.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::xr {

TrackedMemory::TrackedMemory(varn_dataview* target, std::size_t count, std::string_view what) {
    const std::size_t size = count * sizeof(float);
    if (size == 0) {
        return;
    }

    const varn::dataview::DataView view = target != nullptr ? varn::dataview::DataView::share(target) : varn::dataview::DataView{};
    if (view.size() < size) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} take {} bytes, and the memory for them holds {}.", what, size, view.size()));
    }

    room = {reinterpret_cast<std::byte*>(view.data()), size};
}

void TrackedMemory::write(float value) noexcept {
    std::memcpy(room.data(), &value, sizeof value);
    room = room.subspan(sizeof value);
}

void TrackedMemory::write(std::uint32_t value) noexcept {
    std::memcpy(room.data(), &value, sizeof value);
    room = room.subspan(sizeof value);
}

void TrackedMemory::write(math::Vec2 value) noexcept {
    write(value.x);
    write(value.y);
}

void TrackedMemory::write(math::Vec3 value) noexcept {
    write(value.x);
    write(value.y);
    write(value.z);
}

void TrackedMemory::write(const SessionClient::Location& joint, float last) noexcept {
    write(joint.tracked ? 1.0F : 0.0F);
    write(joint.pose.position);
    write(joint.pose.orientation.x);
    write(joint.pose.orientation.y);
    write(joint.pose.orientation.z);
    write(joint.pose.orientation.w);
    write(last);
}

} // namespace haylen::xr
