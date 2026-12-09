#include "3d/physics/jolt/StateWriter3D.hpp"

#include <span>

namespace haylen::physics3d::jolt {

void StateWriter3D::WriteBytes(const void* data, std::size_t size) {
    const std::span<const std::byte> written(static_cast<const std::byte*>(data), size);
    bytes.insert(bytes.end(), written.begin(), written.end());
}

void StateWriter3D::ReadBytes(void*, std::size_t) noexcept {
    failed = true;
}

} // namespace haylen::physics3d::jolt
