#pragma once

#include <span>

#include "gpu/DescriptionReader.hpp"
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
    Device* device = nullptr;
    gpu::DescriptionReader reader;

    [[nodiscard]] gpu::Device& getGpu() const noexcept;
};

} // namespace haylen::graphics
