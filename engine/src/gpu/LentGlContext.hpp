#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/gpu/GlContext.hpp"
#include "haylen/gpu/GlContextClient.hpp"
#include "haylen/gpu/GlContextProvider.hpp"

namespace haylen::gpu {

// The OpenGL context of the platform lent through `haylen.gpu.GlContext` to a device of a plugin, which lasts as long as the surface that holds it.
class LentGlContext final : public GlContextProvider {
  public:
    explicit LentGlContext(GlContext& lent) noexcept : context(lent) {}

    // The context of the platform behind a lent one, or null for a context of another implementation.
    [[nodiscard]] static GlContext* find(GlContextClient context) noexcept;

    void makeCurrent() override;
    void swapBuffers() override;
    void setSwapInterval(std::int32_t value) override;
    [[nodiscard]] std::uint64_t getProcAddress(std::string_view name) override;
    [[nodiscard]] std::int32_t getLossCount() noexcept override;
    [[nodiscard]] std::string_view showDisplayP3() override;
    [[nodiscard]] NativeHandles getNativeHandles() override;

  private:
    GlContext& context;
    std::string refusal;
};

} // namespace haylen::gpu
