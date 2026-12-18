#include "platform/headless/HeadlessHost.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/platform/FullscreenTarget.hpp"

namespace haylen::platform {

HeadlessHost::HeadlessHost(std::filesystem::path directory, math::Vec2 size) : userData(std::move(directory)), windowSize(size), frame{0.0F, 0.0F, size.x, size.y} {}

// The window moves to the display it covers, as a desktop window does.
void HeadlessHost::applyFullscreenTarget(const Fullscreen& value, std::function<void(SystemAnswer answer)> callback) {
    const FullscreenTarget target = FullscreenTarget::resolve(displays, Display::findHolding(displays, frame).id, value);
    if (windowAnswer.state == SystemAnswer::State::Granted) {
        frame = target.display.bounds;
        fullscreen = true;
        fullscreenTarget = {.display = target.display.id, .mode = target.mode};
    }

    callback(windowAnswer);
}

std::unique_ptr<gpu::Device> HeadlessHost::createGpuDevice() {
    if (gpuDeviceMaker) {
        gpu = nullptr;
        return gpuDeviceMaker();
    }

    // The null device starts with a window of one sample, and takes the window of the samples that the app opens.
    auto device = std::make_unique<gpu::NullDevice>();
    device->detachSurface();
    device->attachSurface({.size = getSurfaceSize(), .sampleCount = windowSamples});
    gpu = device.get();
    return device;
}

// The null device of the host takes the drawable as the GPU device of a real host does, also keeping the last surface while the window has no area, while a device that a test made draws offscreen.
void HeadlessHost::followDrawable() {
    const gpu::Surface::Size size = getSurfaceSize();
    if (gpu != nullptr && size.hasArea()) {
        gpu->resizeSurface(size);
    }
}

void HeadlessHost::setTransparent(bool value) {
    if (value && !transparencySupported) {
        throw std::logic_error("The window opened opaque, so it cannot turn transparent. Set \"window.transparent\" in \"haylen.json\" to open a window that can.");
    }

    transparent = value;
}

bool HeadlessHost::isFrameTransparent() const noexcept {
    return transparent;
}

void HeadlessHost::pollGamepads(std::span<input::GamepadState> states) {
    std::copy_n(gamepads.begin(), std::min(states.size(), gamepads.size()), states.begin());
}

void HeadlessHost::recordCall(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) {
    platformCalls.push_back({.id = id, .method = std::string(method), .paramsJson = std::string(paramsJson), .buffers = {buffers.begin(), buffers.end()}, .views = {views.begin(), views.end()}});
}

} // namespace haylen::platform
