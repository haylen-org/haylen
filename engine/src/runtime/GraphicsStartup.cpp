#include "runtime/GraphicsStartup.hpp"

#include <cstddef>
#include <exception>
#include <filesystem>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Devices.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/native/LibraryLoader.hpp"

namespace haylen::platform {

GraphicsStartup::GraphicsStartup(std::vector<gpu::Api> order) : apis(std::move(order)) {}

// A device that replaces a lost one draws through a renewed context, since a lost context takes no more commands.
std::unique_ptr<gpu::Device> GraphicsStartup::open(const WindowClient& window, const gpu::DeviceOptions& options, std::chrono::steady_clock::time_point now) {
    for (; next < apis.size(); ++next) {
        const gpu::Api api = apis[next];
        const bool renewed = renewing && api == started;
        if (renewed && window.isContextLost()) {
            return nullptr;
        }

        try {
            const gpu::DeviceOptions& asked = gather(api, options);
            if (!gpu::Devices::prepare(api, asked)) {
                return nullptr;
            }

            if (window.getApi() != api) {
                window.openFor(api);
            }

            if (!window.hasArea()) {
                return nullptr;
            }

            if (renewed) {
                window.renewContext();
            }

            std::unique_ptr<gpu::Device> device = createDevice(api, window, asked);
            core::Log::info("The app draws through \"{}\".", core::EnumNames<gpu::Api>::name(api));
            answer(std::nullopt);
            started = api;
            renewing = false;
            opened = now;
            presented.reset();
            return device;
        } catch (const std::exception& error) {
            core::Log::warning("The graphics API \"{}\" could not start. {}", core::EnumNames<gpu::Api>::name(api), core::ExceptionText::describe(error));
            answer(core::ExceptionText::describe(error));
            window.closeSurface();
        }
    }

    throw std::runtime_error(kFailure);
}

// A requester that fails is left out of the start of the device, which goes on without it, and an optional request whose library does not load is declined before the device sees it.
const gpu::DeviceOptions& GraphicsStartup::gather(gpu::Api api, const gpu::DeviceOptions& options) {
    if (gathered && gathered->api == api) {
        // Another app may take the place of the one that waited for the graphics API to prepare, and its device starts with its own options.
        std::vector<std::shared_ptr<const gpu::DeviceRequest>> requests = std::move(gathered->options.requests);
        gathered->options = options;
        gathered->options.requests = std::move(requests);
        return gathered->options;
    }

    gathered = Gathered{.api = api, .options = options, .requesters = {}, .declines = std::make_shared<std::vector<std::string>>()};
    for (const std::shared_ptr<gpu::DeviceRequests::Requester>& requester : gpu::DeviceRequests::getRequesters()) {
        std::optional<gpu::DeviceRequest> request;
        try {
            request = requester->request(api);
        } catch (const std::exception& error) {
            core::Log::error("A requester of the GPU device failed, so the device starts without its request. {}", core::ExceptionText::describe(error));
            continue;
        }

        if (!request) {
            continue;
        }

        const std::size_t index = gathered->requesters.size();
        gathered->requesters.push_back(requester);
        gathered->declines->emplace_back();
        // clang-format off
        request->onDeclined = [declines = gathered->declines, index](const std::string& reason) {
            declines->at(index) = reason;
        };
        // clang-format on
        if (const std::optional<std::string> refusal = loadLibraries(*request)) {
            request->onDeclined(*refusal);
            continue;
        }

        gathered->options.requests.push_back(std::make_shared<const gpu::DeviceRequest>(std::move(*request)));
    }

    return gathered->options;
}

// Throws `std::runtime_error` for a required request, so the graphics API fails and the platform tries the next one.
std::optional<std::string> GraphicsStartup::loadLibraries(const gpu::DeviceRequest& request) {
    for (const std::string& library : request.libraries) {
        const std::optional<std::string> failure = loadLibrary(library);
        if (!failure) {
            continue;
        }

        std::string refusal = std::format("{} needs the library \"{}\", which did not load. {}", request.owner, library, *failure);
        if (request.required) {
            throw std::runtime_error(refusal);
        }

        return refusal;
    }

    return std::nullopt;
}

void GraphicsStartup::answer(const std::optional<std::string_view>& failure) {
    if (!gathered) {
        return;
    }

    const Gathered answered = std::move(*gathered);
    gathered.reset();
    for (std::size_t index = 0; index < answered.requesters.size(); ++index) {
        const std::string& declined = answered.declines->at(index);
        using Outcome = gpu::DeviceRequests::Requester::Outcome;
        const Outcome outcome = failure ? Outcome::Failed : declined.empty() ? Outcome::Met : Outcome::Declined;
        if (outcome == Outcome::Declined) {
            core::Log::info("The GPU device of \"{}\" started without an optional request. {}", core::EnumNames<gpu::Api>::name(answered.api), declined);
        }

        try {
            answered.requesters[index]->answer(answered.api, outcome, failure ? std::string(*failure) : declined);
        } catch (const std::exception& error) {
            core::Log::error("A requester of the GPU device failed to hear how the device started. {}", core::ExceptionText::describe(error));
        }
    }
}

std::optional<std::string> GraphicsStartup::loadLibrary(const std::string& name) {
    if (!LibraryLoader::isAvailable()) {
        return "This platform loads no library while an app runs.";
    }

    std::string failure = "The folders of the libraries of the app hold no file of it.";
    for (const std::filesystem::path& folder : LibraryLoader::getFolders()) {
        for (const std::string& file : LibraryLoader::getFileNames(name)) {
            const std::filesystem::path path = folder / file;
            std::error_code missing;
            if (!std::filesystem::exists(path, missing)) {
                continue;
            }

            if (LibraryLoader::load(path, failure) != nullptr) {
                return std::nullopt;
            }
        }
    }

    return failure;
}

// The surface borrows the selector of the canvas of the surface that the window described, which lives until the device started.
std::unique_ptr<gpu::Device> GraphicsStartup::createDevice(gpu::Api api, const WindowClient& window, const gpu::DeviceOptions& options) {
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

std::optional<std::string> GraphicsStartup::recordLoss(std::chrono::steady_clock::time_point now) {
    const std::string_view name = core::EnumNames<gpu::Api>::name(started);
    if (replaced && now - presented.value_or(opened) < kRepeatedLoss) {
        return std::format("The GPU device of \"{}\" stopped working again after it replaced a lost one, so the app cannot draw.", name);
    }

    replaced = true;
    renewing = true;
    presented.reset();
    core::Log::warning("The GPU device of \"{}\" stopped working, so the app goes on with a new one.", name);
    return std::nullopt;
}

void GraphicsStartup::recordFrame(std::chrono::steady_clock::time_point now) noexcept {
    if (!presented) {
        presented = now;
    }
}

} // namespace haylen::platform
