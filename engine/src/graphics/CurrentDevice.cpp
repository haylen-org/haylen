#include "graphics/CurrentDevice.hpp"

#include <format>

#include "gpu/DescriptionWriter.hpp"
#include "gpu/LentCalls.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics {

gpu::Device& CurrentDevice::getDevice() const noexcept {
    return graphics.getGpu();
}

void CurrentDevice::removeSurfaces() {
    while (!surfaces.empty()) {
        LentDevice::removeSurface(surfaces.begin()->first);
    }
}

void CurrentDevice::forgetObjects() noexcept {
    surfaces.clear();
    images.clear();
}

gpu::DeviceCapabilities CurrentDevice::getCapabilities() noexcept {
    gpu::DeviceCapabilities written = LentDevice::getCapabilities();
    written.frameFormats = Device::getFrameFormats(getDevice().getCapabilities());
    return written;
}

gpu::NativeInteropClient::Scope CurrentDevice::beginNativeScope(std::span<const HaylenGpuNativeInteropUse> uses) {
    const std::span<const gpu::Device::NativeUse> asked = reader.read(uses);
    return gpu::DescriptionWriter::write(gpu::LentCalls::run([&]() { return graphics.beginNativeScope(asked); }));
}

void CurrentDevice::endNativeScope(std::span<const HaylenGpuNativeInteropUse> left) {
    const std::span<const gpu::Device::NativeUse> leaving = reader.read(left);
    gpu::LentCalls::run([&]() { graphics.endNativeScope(leaving); });
}

// The engine alone starts the handles of the device that replaces a lost one.
void CurrentDevice::continueHandles(std::uint32_t, std::uint64_t) noexcept {}

HaylenHandle CurrentDevice::makeImage(const gpu::GraphicsDeviceClient::ImageOptions& options) {
    const gpu::Device::ImageDesc desc = reader.read(options);
    // clang-format off
    return gpu::LentCalls::run([&]() {
        gpu::Device& device = getDevice();
        const HaylenHandle made = device.makeImage(desc).id;
        if (!device.isLost()) {
            images.insert_or_assign(made, gpu::ImageRules::check(desc, device.getCapabilities()));
        }

        return made;
    });
    // clang-format on
}

void CurrentDevice::destroyImage(HaylenHandle image) noexcept {
    frames.dropImageWrites({image});
    images.erase(image);
    LentDevice::destroyImage(image);
}

// Every write is checked before the first one waits, so a call with a wrong write queues none.
void CurrentDevice::writeImages(std::span<const HaylenGpuGraphicsDeviceImageWrite> writes) {
    if (getDevice().isLost()) {
        return;
    }

    const std::span<const gpu::Device::ImageWrite> asked = reader.read(writes);
    for (const gpu::Device::ImageWrite& write : asked) {
        const auto found = images.find(write.image.id);
        if (found == images.end()) {
            throw core::ContractError(HAYLEN_RESULT_STALE, "A write names an image that is gone or that no plugin made with \"makeImage\" of this device. Make a dynamic image to write into it, and write into a texture of the engine through the service \"haylen.graphics.Textures\".");
        }

        gpu::LentCalls::run([&]() { gpu::ImageRules::checkWrite(found->second, write); });
    }

    for (const gpu::Device::ImageWrite& write : asked) {
        frames.queueImageWrite(write);
    }
}

void CurrentDevice::generateMipmaps(HaylenHandle image) {
    requireRendering("generateMipmaps");
    LentDevice::generateMipmaps(image);
}

void CurrentDevice::beginPass(const gpu::GraphicsDeviceClient::PassOptions& options) {
    requireRendering("beginPass");
    const gpu::Device::PassDesc desc = reader.read(options);
    gpu::LentCalls::run([&]() { frames.beginPass(desc); });
}

void CurrentDevice::endPass() {
    gpu::LentCalls::run([&]() { frames.endPass(); });
}

void CurrentDevice::beginOcclusionQuery(std::int32_t index) {
    gpu::LentCalls::run([&]() { frames.beginOcclusionQuery(index); });
}

void CurrentDevice::endOcclusionQuery() {
    gpu::LentCalls::run([&]() { frames.endOcclusionQuery(); });
}

void CurrentDevice::beginBundle(const gpu::GraphicsDeviceClient::BundleOptions& options) {
    const gpu::Device::BundleDesc desc = reader.read(options);
    gpu::LentCalls::run([&]() { frames.beginBundle(desc); });
}

HaylenHandle CurrentDevice::endBundle() {
    return gpu::LentCalls::run([&]() { return frames.endBundle().id; });
}

void CurrentDevice::beginComputePass(std::string_view label) {
    requireRendering("beginComputePass");
    gpu::LentCalls::run([&]() { frames.beginComputePass(label); });
}

void CurrentDevice::endComputePass() {
    gpu::LentCalls::run([&]() { frames.endComputePass(); });
}

void CurrentDevice::pushDebugGroup(std::string_view name) {
    const std::size_t depth = frames.getDebugGroupDepth();
    while (groups.size() <= depth) {
        groups.emplace_back();
    }

    groups[depth].assign(name);
    gpu::LentCalls::run([&]() { frames.pushDebugGroup(groups[depth]); });
}

void CurrentDevice::popDebugGroup() {
    gpu::LentCalls::run([&]() { frames.popDebugGroup(); });
}

void CurrentDevice::commit() {
    refuse("commit");
}

void CurrentDevice::presentWithWindow() {
    refuse("presentWithWindow");
}

void CurrentDevice::waitForDisplay() {
    refuse("waitForDisplay");
}

bool CurrentDevice::paceWindow(std::int32_t, gpu::GraphicsPacerClient) {
    refuse("paceWindow");
}

void CurrentDevice::resizeSurface(std::int32_t surface, const gpu::GraphicsDeviceClient::Size& size) {
    requireAdded(surface);
    LentDevice::resizeSurface(surface, size);
}

void CurrentDevice::detachSurface() {
    refuse("detachSurface");
}

void CurrentDevice::attachSurface(const gpu::GraphicsDeviceClient::Surface&) {
    refuse("attachSurface");
}

void CurrentDevice::removeSurface(std::int32_t surface) {
    requireAdded(surface);
    LentDevice::removeSurface(surface);
}

// The device belongs to the engine, which ends it with the app.
void CurrentDevice::release() noexcept {}

void CurrentDevice::refuse(std::string_view function) {
    throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The function \"{}\" is not open to plugins on the device of the app, since the engine ends each frame and looks after the window.", function));
}

void CurrentDevice::requireRendering(std::string_view function) const {
    if (!frames.hasWrittenImages() && !getDevice().isLost()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The function \"{}\" runs before the frame wrote its images, such as in an update. Draw inside the frame, in an entry of a frame source, a step of the render graph, a pass or an effect.", function));
    }
}

void CurrentDevice::requireAdded(std::int32_t surface) const {
    if (!surfaces.contains(surface)) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The surface {} is not one that a plugin added to this device. Pass the number that \"addSurface\" returned, and add the surface again after another device replaced a lost one.", surface));
    }
}

} // namespace haylen::graphics
