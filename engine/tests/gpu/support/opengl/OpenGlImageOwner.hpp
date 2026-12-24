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
    OpenGlImageOwner(gpu::GlContext& context, gpu::Api flavour, const Layout& value);
    ~OpenGlImageOwner() override;

    [[nodiscard]] std::vector<std::uint8_t> read(int layer) override;
    [[nodiscard]] ::testing::AssertionResult release() override;

  protected:
    [[nodiscard]] std::uint64_t getHandle() const override;

  private:
    [[nodiscard]] gpu::opengl::Gl::Enum getTarget() const noexcept;
    [[nodiscard]] gpu::opengl::Gl::Uint getBinding(gpu::opengl::Gl::Enum name) const;
    void destroy() noexcept;

    gpu::opengl::Gl gl;
    gpu::opengl::Gl::Uint texture = 0;
};

} // namespace haylen::test
