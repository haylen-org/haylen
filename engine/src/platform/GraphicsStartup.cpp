#include "platform/GraphicsStartup.hpp"

#include <exception>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/core/Log.hpp"
#include "haylen/gpu/Devices.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/ContractWindow.hpp"

namespace haylen::platform {

GraphicsStartup::GraphicsStartup(std::vector<gpu::Device::Api> order) : apis(std::move(order)) {}

// A device that replaces a lost one draws through a renewed context, since a lost context takes no more commands.
std::unique_ptr<gpu::Device> GraphicsStartup::open(const WindowClient& window, const gpu::DeviceOptions& options) {
    for (; next < apis.size(); ++next) {
        const gpu::Device::Api api = apis[next];
        const bool renewed = renewing && api == started;
        if (renewed && window.isContextLost()) {
            return nullptr;
        }

        if (!gpu::Devices::prepare(api, options)) {
            return nullptr;
        }

        try {
            if (ContractWindow::read(window.getApi()) != api) {
                window.openFor(ContractWindow::write(api));
            }

            if (!window.hasArea()) {
                return nullptr;
            }

            if (renewed) {
                window.renewContext();
            }

            std::unique_ptr<gpu::Device> device = createDevice(api, window, options);
            core::Log::info("The app draws through \"{}\".", core::EnumNames<gpu::Device::Api>::name(api));
            started = api;
            renewing = false;
            return device;
        } catch (const std::exception& error) {
            core::Log::warning("The graphics API \"{}\" could not start. {}", core::EnumNames<gpu::Device::Api>::name(api), error.what());
            window.closeSurface();
        }
    }

    throw std::runtime_error(kFailure);
}

// The surface borrows the selector of the canvas of the surface that the window described, which lives until the device started.
std::unique_ptr<gpu::Device> GraphicsStartup::createDevice(gpu::Device::Api api, const WindowClient& window, const gpu::DeviceOptions& options) {
    const GpuSurface described = window.getSurface();
    const bool throughContext = gpu::Devices::usesGlContext(api);
    if (described.detached && !throughContext) {
        return gpu::Devices::create(api, std::nullopt, options);
    }

    std::unique_ptr<gpu::Device> device = gpu::Devices::create(api, ContractOutputs::read(described), options);
    if (described.detached) {
        device->detachSurface();
    }

    return device;
}

std::optional<std::string> GraphicsStartup::recordLoss() {
    const std::string_view name = core::EnumNames<gpu::Device::Api>::name(started);
    if (replaced) {
        return std::format("The GPU device of \"{}\" stopped working again after it replaced a lost one, so the app cannot draw.", name);
    }

    replaced = true;
    renewing = true;
    core::Log::warning("The GPU device of \"{}\" stopped working, so the app starts again on a new one.", name);
    return std::nullopt;
}

} // namespace haylen::platform
