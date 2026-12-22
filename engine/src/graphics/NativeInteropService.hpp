#pragma once

#include <span>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/NativeInteropProvider.hpp"

namespace haylen::graphics {

class Device;

// The service `haylen.gpu.NativeInterop` of the plugin `haylen.graphics`, which hands plugins the objects of the graphics API of the GPU device and the native scopes of its frames while the plugin runs. A call that breaks the rules of the device fails with `invalid`, and one that names an image or a buffer that is gone fails with `stale`.
class NativeInteropService final : public gpu::NativeInteropProvider {
  public:
    NativeInteropService() = default;

    void start(Device& value) noexcept;
    void stop() noexcept;

    [[nodiscard]] gpu::NativeHandles getHandles() noexcept override;
    [[nodiscard]] gpu::NativeInteropClient::Image getImage(std::uint64_t image) override;
    [[nodiscard]] gpu::NativeInteropClient::Buffer getBuffer(std::uint64_t buffer) override;
    [[nodiscard]] gpu::NativeInteropClient::Scope beginScope(std::span<const HaylenGpuNativeInteropUse> uses) override;
    void endScope(std::span<const HaylenGpuNativeInteropUse> left) override;

  private:
    static constexpr std::string_view kStale = "The image or the buffer that the native call names is gone. Name an image or a buffer that the engine handed the plugin and that still exists.";
    static constexpr std::string_view kInvalid = "The native scope breaks the rules of the GPU device. A scope begins between passes or inside a pass, outside a bundle, a compute pass and another scope, names each image or buffer once and none inside a pass, and ends once with each of its uses.";

    Device* device = nullptr;
    // The uses of the call that converts them, kept so a call allocates nothing once the uses of a frame fit.
    std::vector<gpu::Device::NativeUse> converted;

    [[nodiscard]] gpu::Device& getGpu() const noexcept;
    [[nodiscard]] std::span<const gpu::Device::NativeUse> convert(std::span<const HaylenGpuNativeInteropUse> uses);
    template <typename Call> static decltype(auto) translate(Call&& call);
};

} // namespace haylen::graphics
