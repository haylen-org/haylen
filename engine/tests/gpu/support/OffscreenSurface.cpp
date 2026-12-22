#include "gpu/support/OffscreenSurface.hpp"

#include <stdexcept>

#include "haylen/gpu/Devices.hpp"

#if defined(HAYLEN_GPU_OPENGL) || defined(HAYLEN_GPU_OPENGLES) || defined(HAYLEN_GPU_WEBGL2)
#include "support/OffscreenGlContext.hpp"
#endif

namespace haylen::test {

OffscreenSurface::OffscreenSurface(gpu::Api api) {
    if (!gpu::Devices::usesGlContext(api)) {
        return;
    }
#if defined(HAYLEN_GPU_OPENGL) || defined(HAYLEN_GPU_OPENGLES) || defined(HAYLEN_GPU_WEBGL2)
    auto made = std::make_unique<OffscreenGlContext>(api, kWidth, kHeight);
    surface = made->getSurface();
    context = std::move(made);
#else
    throw std::runtime_error("The GPU tests make contexts of OpenGL only in builds with the OpenGL device, which brings them.");
#endif
}

OffscreenSurface::~OffscreenSurface() = default;

#if defined(HAYLEN_GPU_OPENGL) || defined(HAYLEN_GPU_OPENGLES) || defined(HAYLEN_GPU_WEBGL2)
std::unique_ptr<gpu::GlContext> OffscreenSurface::makeDrawable(int width, int height) {
    if (context == nullptr) {
        throw std::runtime_error(kNoGlContext);
    }

    return static_cast<OffscreenGlContext&>(*context).makeDrawable(width, height);
}

std::unique_ptr<gpu::GlContext> OffscreenSurface::makeWindowDrawable(void* window) {
    if (context == nullptr) {
        throw std::runtime_error(kNoGlContext);
    }

    return static_cast<OffscreenGlContext&>(*context).makeWindowDrawable(window);
}
#else
std::unique_ptr<gpu::GlContext> OffscreenSurface::makeDrawable(int, int) {
    throw std::runtime_error(kNoGlContext);
}

std::unique_ptr<gpu::GlContext> OffscreenSurface::makeWindowDrawable(void*) {
    throw std::runtime_error(kNoGlContext);
}
#endif

} // namespace haylen::test
