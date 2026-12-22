#pragma once

#include "gpu/opengl/Gl.hpp"
#include "gpu/support/NativeCommands.hpp"
#include "haylen/gpu/GlContext.hpp"

namespace haylen::test {

// Clears an image of the device of the test through a framebuffer of its own in the context of the device, which records every command of a scope.
class OpenGlNativeCommands final : public NativeCommands {
  public:
    OpenGlNativeCommands(gpu::GlContext& context, gpu::Api flavour);

    [[nodiscard]] std::uint32_t getClearState() const override;
    void clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) override;

  private:
    gpu::opengl::Gl gl;
};

} // namespace haylen::test
