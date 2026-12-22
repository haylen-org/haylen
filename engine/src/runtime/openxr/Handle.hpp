#pragma once

#include <openxr/openxr.h>

#include <utility>

namespace haylen::platform::openxr {

// Owns a handle of OpenXR, such as a space or a swapchain, which it destroys with the function of its type once it goes.
template <typename T, auto Destroy> class Handle final {
  public:
    Handle() = default;

    explicit Handle(T value) noexcept : handle(value) {}

    ~Handle() {
        reset();
    }

    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    Handle(Handle&& other) noexcept : handle(std::exchange(other.handle, XR_NULL_HANDLE)) {}

    Handle& operator=(Handle&& other) noexcept {
        if (this != &other) {
            reset();
            handle = std::exchange(other.handle, XR_NULL_HANDLE);
        }

        return *this;
    }

    [[nodiscard]] T get() const noexcept {
        return handle;
    }

    [[nodiscard]] bool isPresent() const noexcept {
        return handle != XR_NULL_HANDLE;
    }

    void reset() noexcept {
        if (handle != XR_NULL_HANDLE) {
            Destroy(std::exchange(handle, XR_NULL_HANDLE));
        }
    }

  private:
    T handle = XR_NULL_HANDLE;
};

} // namespace haylen::platform::openxr
