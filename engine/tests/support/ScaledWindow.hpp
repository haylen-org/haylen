#pragma once

#include "haylen/math/Vec2.hpp"
#include "runtime/NativeWindow.hpp"

namespace haylen::test {

// The native window of a platform that shows nothing, whose framebuffer holds a number of pixels in each unit of the window that the test changes.
class ScaledWindow final : public platform::NativeWindow {
  public:
    void setScale(float value) noexcept {
        scale = value;
    }

  protected:
    [[nodiscard]] bool queryOpen() const noexcept override {
        return true;
    }
    [[nodiscard]] void* queryHandle() const noexcept override {
        return nullptr;
    }
    [[nodiscard]] void* queryDisplay() const noexcept override {
        return nullptr;
    }
    [[nodiscard]] math::Vec2 queryFramebufferSize() const noexcept override {
        return {64.0F, 64.0F};
    }
    [[nodiscard]] float queryScale() const noexcept override {
        return scale;
    }

  private:
    float scale = 1.0F;
};

} // namespace haylen::test
