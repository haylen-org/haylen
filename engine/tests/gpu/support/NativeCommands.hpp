#pragma once

#include <cstdint>
#include <memory>

#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::test {

// Commands of the graphics API of a device that a test records into the native scopes of the device, as a plugin does: a clear of a whole color image of the device in RGBA8. Each device brings the commands of its API to the GPU tests.
class NativeCommands {
  public:
    // Makes the commands for the device, which draws into the surface. Throws `std::runtime_error` when the tests record no commands of the API of the device.
    [[nodiscard]] static std::unique_ptr<NativeCommands> make(const gpu::Device& device, OffscreenSurface& surface);

    NativeCommands() = default;
    NativeCommands(const NativeCommands&) = delete;
    NativeCommands& operator=(const NativeCommands&) = delete;
    virtual ~NativeCommands() = default;

    // The state of the graphics API that a clear asks for the image and leaves it in.
    [[nodiscard]] virtual std::uint32_t getClearState() const = 0;

    // Records the clear of the whole image into the scope that the device handed over.
    virtual void clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) = 0;

    // Takes the GPU away from the device through its graphics API, as the system does after a reset, and returns whether the API lets a program do that.
    [[nodiscard]] virtual bool takeGpu() {
        return false;
    }

  private:
    // The commands of the context of the surface, or none when the surface draws through no `gpu::GlContext`.
    [[nodiscard]] static std::unique_ptr<NativeCommands> makeOpenGl(OffscreenSurface& surface, gpu::Api api);
};

} // namespace haylen::test
