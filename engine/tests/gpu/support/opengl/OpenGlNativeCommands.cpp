#include "gpu/support/opengl/OpenGlNativeCommands.hpp"

#include <array>
#include <stdexcept>

namespace haylen::test {

OpenGlNativeCommands::OpenGlNativeCommands(gpu::GlContext& context, gpu::Api flavour) {
    gl.load(context, flavour);
}

// OpenGL has no states of images, so a scope asks for none.
std::uint32_t OpenGlNativeCommands::getClearState() const {
    return 0;
}

// The clear opens every channel and turns the scissor test off, since the device leaves the context as its last pass left it, and the device sends every state again once the scope ends.
void OpenGlNativeCommands::clear(const gpu::Device::NativeScope&, const gpu::Device::NativeImage& image, math::Color color) {
    using gpu::opengl::Gl;
    Gl::Uint framebuffer = 0;
    gl.genFramebuffers(1, &framebuffer);
    gl.bindFramebuffer(Gl::kDrawFramebuffer, framebuffer);
    gl.framebufferTexture2D(Gl::kDrawFramebuffer, Gl::kColorAttachment0, Gl::kTexture2d, static_cast<Gl::Uint>(image.handle), 0);
    const bool complete = gl.checkFramebufferStatus(Gl::kDrawFramebuffer) == Gl::kFramebufferComplete;
    if (complete) {
        const std::array<Gl::Float, 4> value{color.r, color.g, color.b, color.a};
        gl.disable(Gl::kScissorTest);
        gl.colorMask(1, 1, 1, 1);
        gl.clearBufferfv(Gl::kColor, 0, value.data());
    }

    gl.bindFramebuffer(Gl::kDrawFramebuffer, 0);
    gl.deleteFramebuffers(1, &framebuffer);
    if (!complete || gl.getError() != Gl::kNoError) {
        throw std::runtime_error("OpenGL cleared no image of the test.");
    }
}

} // namespace haylen::test
