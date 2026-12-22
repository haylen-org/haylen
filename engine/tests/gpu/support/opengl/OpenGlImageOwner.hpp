#pragma once

#include <cstdint>
#include <vector>

#include "gpu/opengl/Gl.hpp"
#include "gpu/support/ImageOwner.hpp"
#include "haylen/gpu/GlContext.hpp"

namespace haylen::test {

// A texture of the context of the device of the test, as the images of the swapchains of OpenXR on OpenGL and OpenGL ES are, which the test reads through a framebuffer of its own. The test puts back every binding it changes, so the state that the device keeps of the context stays true.
class OpenGlImageOwner final : public ImageOwner {
  public:
    OpenGlImageOwner(gpu::GlContext& context, gpu::Api flavour, int width, int height);
    ~OpenGlImageOwner() override;

    [[nodiscard]] gpu::Device::ExternalImage describe() const override;
    [[nodiscard]] std::vector<std::uint8_t> read() override;
    [[nodiscard]] ::testing::AssertionResult release() override;

  private:
    [[nodiscard]] gpu::opengl::Gl::Uint getBinding(gpu::opengl::Gl::Enum name) const;
    void destroy() noexcept;

    gpu::opengl::Gl gl;
    gpu::opengl::Gl::Uint texture = 0;
    int imageWidth = 0;
    int imageHeight = 0;
};

} // namespace haylen::test
