#include "gpu/openxr/Results.hpp"

#include <format>
#include <stdexcept>

namespace haylen::gpu::openxr {

void Results::check(XrResult result, std::string_view action) {
    if (XR_SUCCEEDED(result)) {
        return;
    }

    throw std::runtime_error(std::format("The OpenXR runtime could not {}, with the error {} of OpenXR.", action, static_cast<int>(result)));
}

} // namespace haylen::gpu::openxr
