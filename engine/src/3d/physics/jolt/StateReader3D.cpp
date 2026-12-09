#include "3d/physics/jolt/StateReader3D.hpp"

#include <algorithm>

namespace haylen::physics3d::jolt {

void StateReader3D::ReadBytes(void* data, std::size_t size) noexcept {
    const std::span<std::byte> target(static_cast<std::byte*>(data), size);
    if (failed || bytes.size() - offset < size) {
        failed = true;
        return;
    }

    std::ranges::copy(bytes.subspan(offset, size), target.begin());
    offset += size;
}

void StateReader3D::WriteBytes(const void*, std::size_t) noexcept {
    failed = true;
}

} // namespace haylen::physics3d::jolt
