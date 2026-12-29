#include "gpu/MobilePage.hpp"

namespace haylen::gpu {

// Only a page asks a browser what device it runs on, and the devices of the other systems know the kind of their GPU.
bool MobilePage::isShowing() noexcept {
    return false;
}

} // namespace haylen::gpu
