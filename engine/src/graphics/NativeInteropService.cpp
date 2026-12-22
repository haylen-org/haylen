#include "graphics/NativeInteropService.hpp"

#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics {

void NativeInteropService::start(Device& value) noexcept {
    device = &value;
}

void NativeInteropService::stop() noexcept {
    device = nullptr;
}

// The rules of the device name what a plugin broke, which the contract answers with its results, while every other failure of the device keeps its own sentence.
template <typename Call> decltype(auto) NativeInteropService::translate(Call&& call) {
    try {
        return std::forward<Call>(call)();
    } catch (const gpu::ContractError& error) {
        if (error.getRule() == gpu::ContractError::Rule::MissingObject) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::string(kStale));
        }

        if (error.getRule() == gpu::ContractError::Rule::NativeScope) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::string(kInvalid));
        }

        throw;
    }
}

gpu::Device& NativeInteropService::getGpu() const noexcept {
    return device->getGpu();
}

gpu::NativeHandles NativeInteropService::getHandles() noexcept {
    return getGpu().getNativeHandles();
}

gpu::NativeInteropClient::Image NativeInteropService::getImage(std::uint64_t image) {
    const gpu::Device::NativeImage native = translate([&]() { return getGpu().getNativeImage(gpu::Device::Image{image}); });
    return {.handle = native.handle, .format = native.format, .state = native.state};
}

gpu::NativeInteropClient::Buffer NativeInteropService::getBuffer(std::uint64_t buffer) {
    const gpu::Device::NativeBuffer native = translate([&]() { return getGpu().getNativeBuffer(gpu::Device::Buffer{buffer}); });
    return {.handle = native.handle, .offset = native.offset, .state = native.state};
}

gpu::NativeInteropClient::Scope NativeInteropService::beginScope(std::span<const HaylenGpuNativeInteropUse> uses) {
    const std::span<const gpu::Device::NativeUse> asked = convert(uses);
    const gpu::Device::NativeScope scope = translate([&]() { return getGpu().beginNativeScope(asked); });
    return {.commands = scope.commands, .encoder = scope.encoder, .target = scope.target, .colorFormat = scope.colorFormat, .depthFormat = scope.depthFormat, .samples = static_cast<std::uint32_t>(scope.samples)};
}

void NativeInteropService::endScope(std::span<const HaylenGpuNativeInteropUse> left) {
    const std::span<const gpu::Device::NativeUse> leaving = convert(left);
    translate([&]() { getGpu().endNativeScope(leaving); });
}

std::span<const gpu::Device::NativeUse> NativeInteropService::convert(std::span<const HaylenGpuNativeInteropUse> uses) {
    converted.clear();
    for (const HaylenGpuNativeInteropUse& use : uses) {
        converted.push_back({.image = gpu::Device::Image{use.image}, .buffer = gpu::Device::Buffer{use.buffer}, .state = use.state});
    }

    return converted;
}

} // namespace haylen::graphics
