#include "gpu/webgpu/Connection.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include <emscripten/emscripten.h>

#include "gpu/webgpu/Conversions.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

// A page offers the XR device to WebGPU only through the binding of WebXR and WebGPU, and a worker has no WebXR.
// clang-format off
EM_JS(int, haylen_js_offers_xr_binding, (), {
    return typeof XRGPUBinding !== "undefined" && typeof navigator.xr !== "undefined" ? 1 : 0;
});
// clang-format on

namespace haylen::gpu::webgpu {

std::unique_ptr<Connection> Connection::pending;
Connection::Status Connection::status = Connection::Status::Idle;
std::string Connection::failure;

Connection::~Connection() {
    events->released = true;

    if (queue != nullptr) {
        wgpuQueueRelease(queue);
    }

    if (device != nullptr) {
        wgpuDeviceDestroy(device);
        wgpuDeviceRelease(device);
    }

    if (adapter != nullptr) {
        wgpuAdapterRelease(adapter);
    }

    if (instance != nullptr) {
        wgpuInstanceRelease(instance);
    }
}

// The callbacks run spontaneously, when the browser settles its promises between frames, and the adapter of a browser without WebGPU fails before the request returns. An adapter compatible with XR, which the device asks for where the page offers the binding of WebXR and WebGPU, is the one of the XR device of the system.
Connection::Status Connection::request(const DeviceOptions& options) {
    if (status != Status::Idle) {
        return status;
    }

    pending.reset(new Connection());
    pending->requests = DeviceRequestList(options.requests);
    pending->instance = wgpuCreateInstance(nullptr);
    if (pending->instance == nullptr) {
        fail("The browser could not create a WebGPU instance.");
        return status;
    }

    status = Status::Pending;

    WGPURequestAdapterOptions adapterOptions = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
    adapterOptions.powerPreference = options.adapter == DeviceOptions::Adapter::LowPower ? WGPUPowerPreference_LowPower : WGPUPowerPreference_HighPerformance;
    adapterOptions.forceFallbackAdapter = options.adapter == DeviceOptions::Adapter::Software ? 1U : 0U;
    WGPURequestAdapterWebXROptions xr = WGPU_REQUEST_ADAPTER_WEBXR_OPTIONS_INIT;
    xr.xrCompatible = options.xrCompatible && haylen_js_offers_xr_binding() != 0 ? 1U : 0U;
    adapterOptions.nextInChain = &xr.chain;
    WGPURequestAdapterCallbackInfo callback = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
    callback.mode = WGPUCallbackMode_AllowSpontaneous;
    callback.callback = &Connection::receiveAdapter;
    wgpuInstanceRequestAdapter(pending->instance, &adapterOptions, callback);
    return status;
}

std::unique_ptr<Connection> Connection::take() {
    switch (status) {
    case Status::Ready:
        status = Status::Idle;
        return std::move(pending);
    case Status::Failed:
        status = Status::Idle;
        throw std::runtime_error(std::exchange(failure, {}));
    case Status::Pending:
        throw std::runtime_error("WebGPU is still starting. The platform keeps running its frames until the request of the device is ready.");
    case Status::Idle:
        break;
    }

    throw std::runtime_error("WebGPU was not requested. The platform requests the device before it creates it.");
}

void Connection::fail(std::string reason) {
    pending.reset();
    failure = std::move(reason);
    status = Status::Failed;
}

void Connection::receiveAdapter(WGPURequestAdapterStatus result, WGPUAdapter found, WGPUStringView message, void*, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        if (status != Status::Pending) {
            return;
        }

        if (result != WGPURequestAdapterStatus_Success || found == nullptr) {
            fail(std::format("The browser offers no WebGPU adapter: {}", Conversions::fromText(message)));
            return;
        }

        pending->adapter = found;
        pending->requestDevice();
    });
    // clang-format on
}

// The device asks for every limit the adapter reaches, since the shaders of the engine bind more textures than the defaults allow.
void Connection::requestDevice() {
    adapterName = describeAdapter(adapter);
    wgpuAdapterGetLimits(adapter, &limits);

    for (const WGPUFeatureName feature : kOptionalFeatures) {
        if (wgpuAdapterHasFeature(adapter, feature)) {
            features.push_back(feature);
        }
    }

    try {
        addRequestedFeatures();
    } catch (const std::runtime_error& error) {
        fail(error.what());
        return;
    }

    WGPUDeviceDescriptor descriptor = WGPU_DEVICE_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText("haylen-device");
    descriptor.requiredFeatureCount = features.size();
    descriptor.requiredFeatures = features.data();
    descriptor.requiredLimits = &limits;
    descriptor.deviceLostCallbackInfo.mode = WGPUCallbackMode_AllowSpontaneous;
    descriptor.deviceLostCallbackInfo.callback = &Connection::reportLoss;
    descriptor.deviceLostCallbackInfo.userdata1 = new std::shared_ptr<Events>(events);
    descriptor.uncapturedErrorCallbackInfo.callback = &Connection::reportError;
    descriptor.uncapturedErrorCallbackInfo.userdata1 = events.get();

    WGPURequestDeviceCallbackInfo callback = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
    callback.mode = WGPUCallbackMode_AllowSpontaneous;
    callback.callback = &Connection::receiveDevice;
    wgpuAdapterRequestDevice(adapter, &descriptor, callback);
}

// A request whose features the adapter lacks is refused as a whole, so an optional one turns on none of them.
void Connection::addRequestedFeatures() {
    for (std::size_t index = 0; index < requests.size(); ++index) {
        const DeviceRequest& request = requests.get(index);
        const bool offered = std::ranges::all_of(request.webGpuFeatures, [this](std::uint32_t feature) { return wgpuAdapterHasFeature(adapter, static_cast<WGPUFeatureName>(feature)) != 0U; });
        if (!offered) {
            requests.refuse(index, std::format("{} needs a feature of WebGPU that the adapter of the browser does not offer.", request.owner));
            continue;
        }

        for (const std::uint32_t asked : request.webGpuFeatures) {
            const auto feature = static_cast<WGPUFeatureName>(asked);
            if (std::ranges::find(features, feature) == features.end()) {
                features.push_back(feature);
            }
        }
    }
}

void Connection::receiveDevice(WGPURequestDeviceStatus result, WGPUDevice created, WGPUStringView message, void*, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        if (status != Status::Pending) {
            return;
        }

        if (result != WGPURequestDeviceStatus_Success || created == nullptr) {
            fail(std::format("The WebGPU adapter refused to create a device: {}", Conversions::fromText(message)));
            return;
        }

        pending->device = created;
        pending->queue = wgpuDeviceGetQueue(created);
        status = Status::Ready;
    });
    // clang-format on
}

// A device that the engine released reports its loss too, which then only releases what the callbacks share. Any other loss is a failure whose message the browser gives, also a device that the browser destroyed on its own when it took the GPU away from the page.
void Connection::reportLoss(WGPUDevice const*, WGPUDeviceLostReason reason, WGPUStringView message, void* first, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const std::unique_ptr<std::shared_ptr<Events>> events(static_cast<std::shared_ptr<Events>*>(first));
        (*events)->lost = true;

        if ((*events)->released) {
            return;
        }

        if (reason == WGPUDeviceLostReason_FailedCreation) {
            core::Log::error("The WebGPU device could not be created: {}", Conversions::fromText(message));
            return;
        }

        core::Log::error("The WebGPU device was lost: {}", Conversions::fromText(message));
    });
    // clang-format on
}

void Connection::reportError(WGPUDevice const*, WGPUErrorType, WGPUStringView message, void* first, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        ++static_cast<Events*>(first)->errors;
        core::Log::error("WebGPU reported an error: {}", Conversions::fromText(message));
    });
    // clang-format on
}

// Browsers keep the name of the GPU to themselves unless the page asks for it, so the name falls back on the vendor and the architecture they report.
std::string Connection::describeAdapter(WGPUAdapter source) {
    WGPUAdapterInfo info = WGPU_ADAPTER_INFO_INIT;
    if (wgpuAdapterGetInfo(source, &info) != WGPUStatus_Success) {
        return {};
    }

    std::string name(Conversions::fromText(info.description));
    if (name.empty()) {
        name = Conversions::fromText(info.device);
    }

    if (name.empty()) {
        const std::string_view vendor = Conversions::fromText(info.vendor);
        const std::string_view architecture = Conversions::fromText(info.architecture);
        name = architecture.empty() ? std::string(vendor) : std::format("{} {}", vendor, architecture);
    }

    wgpuAdapterInfoFreeMembers(info);
    return name;
}

WGPUInstance Connection::getInstance() const noexcept {
    return instance;
}

WGPUAdapter Connection::getAdapter() const noexcept {
    return adapter;
}

WGPUDevice Connection::getDevice() const noexcept {
    return device;
}

WGPUQueue Connection::getQueue() const noexcept {
    return queue;
}

const WGPULimits& Connection::getLimits() const noexcept {
    return limits;
}

bool Connection::hasFeature(WGPUFeatureName feature) const noexcept {
    return std::ranges::find(features, feature) != features.end();
}

const std::string& Connection::getAdapterName() const noexcept {
    return adapterName;
}

bool Connection::isLost() const noexcept {
    return events->lost;
}

int Connection::getErrorCount() const noexcept {
    return events->errors;
}

} // namespace haylen::gpu::webgpu
