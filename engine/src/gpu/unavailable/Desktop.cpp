#include "gpu/Desktop.hpp"

namespace haylen::gpu {

// Only Windows keeps a process apart from the desktop of its session, and the other systems give a window to every process that their window system lets in.
bool Desktop::isMissing() noexcept {
    return false;
}

} // namespace haylen::gpu
