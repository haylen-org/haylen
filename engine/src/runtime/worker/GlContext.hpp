#pragma once

#include <emscripten/html5_webgl.h>

#include <string>

#include "haylen/core/AppConfig.hpp"
#include "haylen/gpu/GlContext.hpp"

namespace haylen::platform::worker {

// The WebGL2 context of the `OffscreenCanvas` that the page handed the worker, through which the WebGL2 device draws.
class GlContext final : public gpu::GlContext {
  public:
    // Creates the context with the pixel format that the options of the window ask for and makes it current. Throws `std::runtime_error` when the canvas gives no WebGL2 context.
    explicit GlContext(const core::AppConfig::Window& options);
    GlContext(const GlContext&) = delete;
    GlContext& operator=(const GlContext&) = delete;
    ~GlContext() override;

    void makeCurrent() override;
    void swapBuffers() override;
    void setSwapInterval(int value) override;
    [[nodiscard]] void* getProcAddress(const char* name) override;

    // Whether the browser holds the context lost, how many times the browser lost it, also the losses that it already restored, and readies the restored context for a new device with its extensions enabled again, as `platform::web::GlContextLoss` describes.
    [[nodiscard]] bool isLost() const;
    [[nodiscard]] int getLossCount() const noexcept override;
    void restore();
    [[nodiscard]] std::string showDisplayP3() override;

  private:
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context = 0;
};

} // namespace haylen::platform::worker
