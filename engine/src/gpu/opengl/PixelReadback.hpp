#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "gpu/opengl/Context.hpp"
#include "gpu/opengl/ReadbackBuffer.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::opengl {

// A copy of a render target into a pixel buffer object behind a fence, which `glReadPixels` queues without waiting. Float targets come back as four floats a pixel and the others as four bytes, the two forms that every version of OpenGL reads, and leave in the layout of the read.
class PixelReadback final : public Device::Readback {
  public:
    PixelReadback(const std::shared_ptr<Context>& owner, Gl::Uint framebuffer, int width, int height, bool floats, Device::ReadbackLayout pixelLayout);

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> poll() override;

  private:
    static constexpr std::string_view kSubject = "the pixels of a render target";

    [[nodiscard]] static Device::PixelFormat getReadFormat(bool floats) noexcept;

    ReadbackBuffer copy;
    std::size_t pixels = 0;
    Device::PixelFormat readFormat = Device::PixelFormat::Rgba8;
    Device::ReadbackLayout layout = Device::ReadbackLayout::Rgba8;
};

} // namespace haylen::gpu::opengl
