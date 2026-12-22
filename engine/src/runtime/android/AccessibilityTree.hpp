#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The elements that screen readers read of the activity and of the presentation of each output, which `dev.haylen.HaylenAccessibilityTree` hands to the accessibility services of Android. The Java side tells whether it wants the tree of the activity and the trees of the outputs, which the frame thread reads.
class AccessibilityTree final {
  public:
    explicit AccessibilityTree(std::shared_ptr<Jni> value);

    // Hands what an update changed in the tree, as the JSON of `AccessibilityElements::write`, and the announcements of the app to the screen readers.
    void update(std::span<const std::byte> records);
    void updateOutput(std::uint32_t output, std::span<const std::byte> records);
    void announce(std::string_view text, bool interrupt);

    void setWanted(bool value) noexcept {
        wanted.store(value, std::memory_order_relaxed);
    }
    [[nodiscard]] bool isWanted() const noexcept {
        return wanted.load(std::memory_order_relaxed);
    }
    void setOutputsWanted(bool value) noexcept {
        outputsWanted.store(value, std::memory_order_relaxed);
    }
    [[nodiscard]] bool isOutputsWanted() const noexcept {
        return outputsWanted.load(std::memory_order_relaxed);
    }

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method updateMethod;
    Jni::Method updateOutputMethod;
    Jni::Method announceMethod;
    std::atomic<bool> wanted = false;
    std::atomic<bool> outputsWanted = false;
};

} // namespace haylen::platform::android
