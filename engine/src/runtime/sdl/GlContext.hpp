#pragma once

#include <SDL3/SDL_video.h>

#include <cstdint>
#include <string>

#include "haylen/gpu/GlContext.hpp"

namespace haylen::platform::sdl {

// The context of OpenGL, OpenGL ES or WebGL2 that SDL creates for a window opened for one of those APIs, through which their devices draw into the window, or that context drawing into another window of the same pixel format, such as the window of an output on another display.
class GlContext final : public gpu::GlContext {
  public:
    // Creates the context of the window and makes it current. Throws `std::runtime_error` when the driver refuses the version or the pixel format the window asked for.
    explicit GlContext(SDL_Window* value);

    // Draws the context of another window into this one, which SDL opened with the same attributes, so the objects of the context serve both windows. The context stays with the window that created it.
    GlContext(SDL_Window* value, const GlContext& shared) noexcept;
    ~GlContext() override;

    void makeCurrent() override;
    void swapBuffers() override;
    void setSwapInterval(int value) override;
    [[nodiscard]] void* getProcAddress(const char* name) override;
    [[nodiscard]] gpu::NativeHandles getNativeHandles() const override;

#if defined(__EMSCRIPTEN__)
    // Whether the browser holds the WebGL2 context of the canvas lost, how many times the browser lost it, also the losses that it already restored, and readies the restored context for a new device with its extensions enabled again, as `platform::web::GlContextLoss` describes.
    [[nodiscard]] bool isLost() const;
    [[nodiscard]] int getLossCount() const noexcept override;
    void restore();
    [[nodiscard]] std::string showDisplayP3() override;
#endif

  private:
    [[nodiscard]] static std::uint64_t toHandle(const void* pointer) noexcept;

    SDL_Window* window;
    SDL_GLContext context;
    bool owned = true;
    bool intervalRefused = false;
};

} // namespace haylen::platform::sdl
