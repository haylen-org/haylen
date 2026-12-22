#pragma once

#include "haylen/gpu/GlContext.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::gpu::opengl {

// Completes the handles of a GLX context of X11 with the framebuffer configuration and the visual that the context was made with, which only the calls of GLX tell, so a runtime that composes what the context draws, such as the OpenXR runtime of Linux, binds to it. The handles of another window system stay as they were, and those of a display that does not tell them keep both at 0.
class GlxConfig final {
  public:
    static void complete(NativeHandles& handles, GlContext& context) noexcept;
};

} // namespace haylen::gpu::opengl
