#include "gpu/support/opengl/OpenGlImageOwner.hpp"

#include <cstddef>
#include <stdexcept>

namespace haylen::test {

OpenGlImageOwner::OpenGlImageOwner(gpu::GlContext& context, gpu::Api flavour, const Layout& value) : ImageOwner(value) {
    using gpu::opengl::Gl;
    gl.load(context, flavour);
    const Gl::Enum target = getTarget();
    const Gl::Enum format = layout.depth ? Gl::kDepthComponent32f : Gl::kRgba8;
    const bool arrayed = target == Gl::kTexture2dArray;
    const Gl::Enum flatBinding = layout.cube ? Gl::kTextureBindingCubeMap : Gl::kTextureBinding2d;
    const Gl::Uint bound = getBinding(arrayed ? Gl::kTextureBinding2dArray : flatBinding);
    gl.genTextures(1, &texture);
    gl.bindTexture(target, texture);
    if (arrayed) {
        gl.texStorage3D(target, 1, format, layout.width, layout.height, layout.layers);
    } else {
        gl.texStorage2D(target, 1, format, layout.width, layout.height);
    }

    gl.bindTexture(target, bound);
    if (gl.getError() != Gl::kNoError) {
        destroy();
        throw std::runtime_error("OpenGL made no texture for the test.");
    }
}

OpenGlImageOwner::~OpenGlImageOwner() {
    destroy();
}

std::uint64_t OpenGlImageOwner::getHandle() const {
    return texture;
}

// Reading the pixels of a framebuffer waits for every command of the context before it, so the test reads what the frames of the device drew.
std::vector<std::uint8_t> OpenGlImageOwner::read(int layer) {
    using gpu::opengl::Gl;
    const Gl::Uint bound = getBinding(Gl::kReadFramebufferBinding);
    Gl::Int alignment = 0;
    gl.getIntegerv(Gl::kPackAlignment, &alignment);

    Gl::Uint framebuffer = 0;
    gl.genFramebuffers(1, &framebuffer);
    gl.bindFramebuffer(Gl::kReadFramebuffer, framebuffer);
    if (getTarget() == Gl::kTexture2dArray) {
        gl.framebufferTextureLayer(Gl::kReadFramebuffer, Gl::kColorAttachment0, texture, 0, layer);
    } else {
        const Gl::Enum image = layout.cube ? Gl::kTextureCubeMapPositiveX + static_cast<Gl::Enum>(layer) : Gl::kTexture2d;
        gl.framebufferTexture2D(Gl::kReadFramebuffer, Gl::kColorAttachment0, image, texture, 0);
    }

    const bool complete = gl.checkFramebufferStatus(Gl::kReadFramebuffer) == Gl::kFramebufferComplete;

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(layout.width) * static_cast<std::size_t>(layout.height) * 4U);
    if (complete) {
        gl.pixelStorei(Gl::kPackAlignment, 1);
        gl.readPixels(0, 0, layout.width, layout.height, Gl::kRgba, Gl::kUnsignedByte, pixels.data());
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

gpu::opengl::Gl::Enum OpenGlImageOwner::getTarget() const noexcept {
    using gpu::opengl::Gl;
    if (layout.cube) {
        return Gl::kTextureCubeMap;
    }

    return layout.layers > 1 ? Gl::kTexture2dArray : Gl::kTexture2d;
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
