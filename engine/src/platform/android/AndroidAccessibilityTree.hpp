#pragma once

#include <atomic>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>

#include "platform/android/AndroidJni.hpp"

namespace haylen::platform {

// The elements that screen readers read of the activity, which `dev.haylen.HaylenAccessibilityTree` hands to the accessibility services of Android. The Java side tells whether it wants the tree, which the frame thread reads.
class AndroidAccessibilityTree final {
  public:
    explicit AndroidAccessibilityTree(std::shared_ptr<AndroidJni> value);

    // Hands what an update changed in the tree, as the JSON of `AccessibilityElements::write`, and the announcements of the app to the screen readers.
    void update(std::span<const std::byte> records);
    void announce(std::string_view text, bool interrupt);

    void setWanted(bool value) noexcept {
        wanted.store(value, std::memory_order_relaxed);
    }
    [[nodiscard]] bool isWanted() const noexcept {
        return wanted.load(std::memory_order_relaxed);
    }

  private:
    std::shared_ptr<AndroidJni> jni;
    AndroidJni::Method updateMethod;
    AndroidJni::Method announceMethod;
    std::atomic<bool> wanted = false;
};

} // namespace haylen::platform
