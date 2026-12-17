#include "platform/GraphicsStartup.hpp"

#include <exception>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "gpu/DeviceFactory.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::platform {

GraphicsStartup::GraphicsStartup(std::vector<gpu::Device::Api> order) : apis(std::move(order)) {}

std::unique_ptr<gpu::Device> GraphicsStartup::open(Window& window) {
    for (; next < apis.size(); ++next) {
        const gpu::Device::Api api = apis[next];
        const bool renewed = renewing && api == started;
        if (!window.prepare(api, renewed)) {
            return nullptr;
        }

        try {
            if (window.getApi() != api) {
                window.open(api);
            }

            if (!window.hasArea()) {
                return nullptr;
            }

            std::unique_ptr<gpu::Device> device = window.createDevice(api, renewed);
            core::Log::info("The app draws through \"{}\".", gpu::DeviceFactory::getApiName(api));
            started = api;
            renewing = false;
            return device;
        } catch (const std::exception& error) {
            core::Log::warning("The graphics API \"{}\" could not start. {}", gpu::DeviceFactory::getApiName(api), error.what());
            window.close();
        }
    }

    throw std::runtime_error(kFailure);
}

std::optional<std::string> GraphicsStartup::recordLoss() {
    const std::string_view name = gpu::DeviceFactory::getApiName(started);
    if (replaced) {
        return std::format("The GPU device of \"{}\" stopped working again after it replaced a lost one, so the app cannot draw.", name);
    }

    replaced = true;
    renewing = true;
    core::Log::warning("The GPU device of \"{}\" stopped working, so the app starts again on a new one.", name);
    return std::nullopt;
}

} // namespace haylen::platform
