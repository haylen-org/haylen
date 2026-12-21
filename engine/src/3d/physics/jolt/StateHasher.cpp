#include "3d/physics/jolt/StateHasher.hpp"

#include <string_view>

namespace haylen::physics3d::jolt {

void StateHasher::WriteBytes(const void* data, std::size_t size) noexcept {
    const std::string_view bytes(static_cast<const char*>(data), size);
    hash.mix(bytes);
}

void StateHasher::ReadBytes(void*, std::size_t) noexcept {
    failed = true;
}

} // namespace haylen::physics3d::jolt
