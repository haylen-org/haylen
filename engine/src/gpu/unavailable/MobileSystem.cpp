#include "gpu/MobileSystem.hpp"

namespace haylen::gpu {

// The other systems that these devices serve run on computers, and the device of Metal knows its system by itself.
bool MobileSystem::isRunning() noexcept {
    return false;
}

} // namespace haylen::gpu
