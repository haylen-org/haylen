#include "gpu/support/opengl/OpenGlImageOwner.hpp"

#include <cstddef>
#include <stdexcept>

namespace haylen::test {

OpenGlImageOwner::OpenGlImageOwner(gpu::GlContext& context, gpu::Api flavour, int width, int height) : imageWidth(width), imageHeight(height) {
    using gpu::opengl::Gl;
    gl.load(context, flavour);
    const Gl::Uint bound = getBinding(Gl::kTextureBinding2d);
    gl.genTextures(1, &texture);
    gl.bindTexture(Gl::kTexture2d, texture);
    gl.texStorage2D(Gl::kTexture2d, 1, Gl::kRgba8, width, height);
    gl.bindTexture(Gl::kTexture2d, bound);
    if (gl.getError() != Gl::kNoError) {
        destroy();
        throw std::runtime_error("OpenGL made no texture for the test.");
    }
}

OpenGlImageOwner::~OpenGlImageOwner() {
    destroy();
}

gpu::Device::ExternalImage OpenGlImageOwner::describe() const {
    return {.handle = texture, .width = imageWidth, .height = imageHeight, .label = "haylen-test-owned"};
}

// Reading the pixels of a framebuffer waits for every command of the context before it, so the test reads what the frames of the device drew.
std::vector<std::uint8_t> OpenGlImageOwner::read() {
    using gpu::opengl::Gl;
    const Gl::Uint bound = getBinding(Gl::kReadFramebufferBinding);
    Gl::Int alignment = 0;
    gl.getIntegerv(Gl::kPackAlignment, &alignment);

    Gl::Uint framebuffer = 0;
    gl.genFramebuffers(1, &framebuffer);
    gl.bindFramebuffer(Gl::kReadFramebuffer, framebuffer);
    gl.framebufferTexture2D(Gl::kReadFramebuffer, Gl::kColorAttachment0, Gl::kTexture2d, texture, 0);
    const bool complete = gl.checkFramebufferStatus(Gl::kReadFramebuffer) == Gl::kFramebufferComplete;

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(imageWidth) * static_cast<std::size_t>(imageHeight) * 4U);
    if (complete) {
        gl.pixelStorei(Gl::kPackAlignment, 1);
        gl.readPixels(0, 0, imageWidth, imageHeight, Gl::kRgba, Gl::kUnsignedByte, pixels.data());
        gl.pixelStorei(Gl::kPackAlignment, alignment);
    }

    gl.bindFramebuffer(Gl::kReadFramebuffer, bound);
    gl.deleteFramebuffers(1, &framebuffer);
    if (!complete || gl.getError() != Gl::kNoError) {
        throw std::runtime_error("OpenGL read no pixels of the texture of the test.");
    }

    return pixels;
}

// OpenGL tells nobody how many references a texture has, so the test checks only that deleting it raises no error.
::testing::AssertionResult OpenGlImageOwner::release() {
    destroy();
    if (gl.getError() != gpu::opengl::Gl::kNoError) {
        return ::testing::AssertionFailure() << "OpenGL reported an error as the test deleted its texture.";
    }

    return ::testing::AssertionSuccess();
}

gpu::opengl::Gl::Uint OpenGlImageOwner::getBinding(gpu::opengl::Gl::Enum name) const {
    gpu::opengl::Gl::Int binding = 0;
    gl.getIntegerv(name, &binding);
    return static_cast<gpu::opengl::Gl::Uint>(binding);
}

void OpenGlImageOwner::destroy() noexcept {
    if (texture != 0) {
        gl.deleteTextures(1, &texture);
        texture = 0;
    }
}

} // namespace haylen::test
