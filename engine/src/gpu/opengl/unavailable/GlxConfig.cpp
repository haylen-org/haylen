#include "gpu/opengl/GlxConfig.hpp"

namespace haylen::gpu::opengl {

// Only the contexts of X11 on Linux run on GLX, so the handles of every other context stay as they were.
void GlxConfig::complete(NativeHandles&, GlContext&) noexcept {}

} // namespace haylen::gpu::opengl
