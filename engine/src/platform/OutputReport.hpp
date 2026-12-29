#pragma once

#include <optional>
#include <string>

#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/Output.hpp"

namespace haylen::platform {

// What a platform reports of an output that it opened: whether it ended and why, with a sentence for an output that the platform cannot show, and while it shows, the surface that the GPU device draws into, with the size of its drawable in pixels, the pixels in a point of its display, and whether its window reached its place on its display. A window that has not reached its place yet still takes frames, since a window system such as Wayland places a window only once it showed one.
struct OutputReport {
    std::optional<Output::Ending> ending{};
    std::string reason{};
    std::optional<gpu::Surface> surface{};
    float pixelDensity = 1.0F;
    bool placed = true;
};

} // namespace haylen::platform
