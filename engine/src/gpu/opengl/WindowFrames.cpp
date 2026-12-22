#include "gpu/opengl/WindowFrames.hpp"

#include <array>
#include <stdexcept>
#include <utility>

namespace haylen::gpu::opengl {

WindowFrames::WindowFrames(Context& owner, WindowTransactions& transactions) : context(owner), gl(owner.gl), state(owner.state), hardware(owner), buffers(transactions, &HardwareBuffers::closeFence) {}

WindowFrames::~WindowFrames() {
    destroyBuffers();
}

void WindowFrames::configure(const Settings& settings) {
    destroyBuffers();
    current = settings;
}

// A window of one sample draws straight into each buffer, with the depth and stencil that the buffers share, and a multisampled one draws into one multisampled framebuffer, which the frames share as the GPU runs them in order.
bool WindowFrames::makeBuffers() {
    if (!targets.empty()) {
        return true;
    }

    if (current.width <= 0 || current.height <= 0) {
        return false;
    }

    try {
        depthStencil = makeRenderbuffer(Gl::kDepth24Stencil8);
        if (current.samples > 1) {
            multisampledColor = makeRenderbuffer(Gl::kRgba8);
            multisampled = makeFramebuffer(multisampledColor, true);
        }

        for (std::uint32_t index = 0; index < WindowBuffers::kCount; ++index) {
            Target& target = targets.emplace_back();
            target.made = hardware.make(current.width, current.height);
            target.framebuffer = makeFramebuffer(target.made.renderbuffer, multisampled == 0);
        }
    } catch (...) {
        destroyBuffers();
        throw;
    }

    buffers.start();
    return true;
}

void WindowFrames::destroyBuffers() noexcept {
    buffers.end();
    for (Target& target : targets) {
        deleteFramebuffer(target.framebuffer);
        if (target.made.buffer != nullptr) {
            hardware.destroy(target.made);
        }
    }

    targets.clear();
    deleteFramebuffer(multisampled);
    deleteRenderbuffer(multisampledColor);
    deleteRenderbuffer(depthStencil);
}

bool WindowFrames::acquire(std::uint64_t timeout, std::uint32_t& index) {
    if (!buffers.acquire(timeout, index)) {
        return false;
    }

    const int fence = buffers.takeFence(index);
    if (fence >= 0) {
        hardware.waitFence(fence);
    }

    return true;
}

// The depth and stencil are never kept past the frame, and a multisampled frame resolves into its buffer, whose first row both keep at the top.
void WindowFrames::present(std::uint32_t index) {
    const Target& target = targets[index];
    const Gl::Uint drawn = getFramebuffer(index);
    state.bindDrawFramebuffer(drawn);
    const std::array<Gl::Enum, 1> depth{Gl::kDepthStencilAttachment};
    gl.invalidateFramebuffer(Gl::kDrawFramebuffer, static_cast<Gl::Sizei>(depth.size()), depth.data());

    if (multisampled != 0) {
        state.prepareClear();
        state.bindReadFramebuffer(multisampled);
        state.bindDrawFramebuffer(target.framebuffer);
        gl.blitFramebuffer(0, 0, current.width, current.height, 0, 0, current.width, current.height, Gl::kColorBufferBit, Gl::kNearest);
        state.bindDrawFramebuffer(multisampled);
        const std::array<Gl::Enum, 1> color{Gl::kColorAttachment0};
        gl.invalidateFramebuffer(Gl::kDrawFramebuffer, static_cast<Gl::Sizei>(color.size()), color.data());
    }

    const int fence = hardware.makeFence();
    const WindowTransactions::Frame frame{.id = buffers.getId(index), .buffer = target.made.buffer, .fence = fence, .turns = 0, .width = current.width, .height = current.height, .colorSpace = current.colorSpace, .opaque = !current.transparent};
    buffers.getWindow().present(frame);
}

Gl::Uint WindowFrames::makeRenderbuffer(Gl::Enum format) const {
    Gl::Uint name = 0;
    gl.genRenderbuffers(1, &name);
    gl.bindRenderbuffer(Gl::kRenderbuffer, name);
    gl.renderbufferStorageMultisample(Gl::kRenderbuffer, current.samples > 1 ? current.samples : 0, format, current.width, current.height);
    gl.bindRenderbuffer(Gl::kRenderbuffer, 0);
    return name;
}

Gl::Uint WindowFrames::makeFramebuffer(Gl::Uint color, bool withDepth) const {
    Gl::Uint framebuffer = 0;
    gl.genFramebuffers(1, &framebuffer);
    state.bindDrawFramebuffer(framebuffer);
    gl.framebufferRenderbuffer(Gl::kDrawFramebuffer, Gl::kColorAttachment0, Gl::kRenderbuffer, color);
    if (withDepth) {
        gl.framebufferRenderbuffer(Gl::kDrawFramebuffer, Gl::kDepthStencilAttachment, Gl::kRenderbuffer, depthStencil);
    }

    const Gl::Enum status = gl.checkFramebufferStatus(Gl::kDrawFramebuffer);
    if (status != Gl::kFramebufferComplete) {
        deleteFramebuffer(framebuffer);
        throw std::runtime_error("The driver of OpenGL ES cannot draw into a buffer of the window, so it cannot show the frames that move native views with the window.");
    }

    return framebuffer;
}

void WindowFrames::deleteFramebuffer(Gl::Uint& framebuffer) const noexcept {
    if (framebuffer == 0) {
        return;
    }

    if (!context.isLost()) {
        gl.deleteFramebuffers(1, &framebuffer);
        state.forgetFramebuffer(framebuffer);
    }

    framebuffer = 0;
}

void WindowFrames::deleteRenderbuffer(Gl::Uint& renderbuffer) const noexcept {
    if (renderbuffer != 0 && !context.isLost()) {
        gl.deleteRenderbuffers(1, &renderbuffer);
    }

    renderbuffer = 0;
}

} // namespace haylen::gpu::opengl
