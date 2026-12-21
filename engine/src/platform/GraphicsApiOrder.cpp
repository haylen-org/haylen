#include "platform/GraphicsApiOrder.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/core/Log.hpp"
#include "haylen/gpu/Devices.hpp"

namespace haylen::platform {

// The APIs of `haylen.json` may belong to other platforms, which the order leaves out quietly, while an API the command line asks for and the build lacks deserves a word.
std::vector<gpu::Device::Api> GraphicsApiOrder::resolve(std::string_view requested, std::span<const gpu::Device::Api> configured) {
    if (requested.empty()) {
        return gpu::Devices::order(configured);
    }

    const std::optional<gpu::Device::Api> api = core::EnumNames<gpu::Device::Api>::fromName(requested);
    if (!api || *api == gpu::Device::Api::None) {
        throw std::invalid_argument(std::format("The graphics API \"{}\" of \"--graphics-api\" is unknown. It is \"metal\", \"direct3D12\", \"direct3D11\", \"vulkan\", \"openGl\", \"openGlEs\", \"webGpu\", \"webGl2\" or \"port\".", requested));
    }

    const std::vector<gpu::Device::Api> compiled = gpu::Devices::getApis();
    if (std::ranges::find(compiled, *api) == compiled.end()) {
        core::Log::warning("This build has no device of the graphics API \"{}\" that \"--graphics-api\" asks for, so the app draws through another one.", requested);
    }

    return gpu::Devices::order(std::span(&*api, 1));
}

} // namespace haylen::platform
