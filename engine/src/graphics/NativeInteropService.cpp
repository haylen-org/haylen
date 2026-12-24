#include "graphics/NativeInteropService.hpp"

#include "gpu/DescriptionWriter.hpp"
#include "gpu/NativeCalls.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics {

void NativeInteropService::start(Device& value) noexcept {
    device = &value;
}

void NativeInteropService::stop() noexcept {
    device = nullptr;
}

gpu::Device& NativeInteropService::getGpu() const noexcept {
    return device->getGpu();
}

gpu::NativeHandles NativeInteropService::getHandles() noexcept {
    return getGpu().getNativeHandles();
}

gpu::NativeInteropClient::Image NativeInteropService::getImage(std::uint64_t image) {
    return gpu::DescriptionWriter::write(gpu::NativeCalls::run([&]() { return getGpu().getNativeImage(gpu::Device::Image{image}); }));
}

gpu::NativeInteropClient::Buffer NativeInteropService::getBuffer(std::uint64_t buffer) {
    return gpu::DescriptionWriter::write(gpu::NativeCalls::run([&]() { return getGpu().getNativeBuffer(gpu::Device::Buffer{buffer}); }));
}

gpu::NativeInteropClient::Scope NativeInteropService::beginScope(std::span<const HaylenGpuNativeInteropUse> uses) {
    const std::span<const gpu::Device::NativeUse> asked = reader.read(uses);
    return gpu::DescriptionWriter::write(gpu::NativeCalls::run([&]() { return device->beginNativeScope(asked); }));
}

void NativeInteropService::endScope(std::span<const HaylenGpuNativeInteropUse> left) {
    const std::span<const gpu::Device::NativeUse> leaving = reader.read(left);
    gpu::NativeCalls::run([&]() { device->endNativeScope(leaving); });
}

} // namespace haylen::graphics
