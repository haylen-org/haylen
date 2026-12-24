#pragma once

#include <string>

#include "haylen/gpu/GlContext.hpp"
#include "haylen/gpu/GlContextClient.hpp"

namespace haylen::gpu {

// The OpenGL context that a plugin of any language gives a device of the engine through `haylen.gpu.GlContext`, which lasts as long as the surface that holds it.
class ContractGlContext final : public GlContext {
  public:
    explicit ContractGlContext(GlContextClient context) noexcept : client(context) {}

    // Whether it reaches the same object of the plugin.
    [[nodiscard]] bool wraps(GlContextClient context) const noexcept {
        return client.getObject().self == context.getObject().self;
    }

    void makeCurrent() override;
    void swapBuffers() override;
    void setSwapInterval(int value) override;
    [[nodiscard]] void* getProcAddress(const char* name) override;
    [[nodiscard]] int getLossCount() const noexcept override;
    [[nodiscard]] std::string showDisplayP3() override;
    [[nodiscard]] NativeHandles getNativeHandles() const override;

  private:
    GlContextClient client;
};

} // namespace haylen::gpu
