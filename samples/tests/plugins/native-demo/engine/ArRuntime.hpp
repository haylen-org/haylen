#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenXr.h>

#include "ArSession.hpp"

namespace native_demo_plugin {

// The runtime of XR "nativeDemo", which runs sessions of augmented reality in a room that it makes up, so the test project shows the camera of a phone, its hit tests, its light and its depth on every platform without a camera, as a plugin over the augmented reality of a phone brings them. It runs no other mode, so the runtimes of the engine and of the platform keep theirs.
class ArRuntime final {
  public:
    static constexpr std::string_view kName = "nativeDemo";

    // The window of the app, which the views of the sessions take their shape from.
    explicit ArRuntime(const HaylenObject& appWindow) noexcept : window(appWindow) {}
    ArRuntime(const ArRuntime&) = delete;
    ArRuntime& operator=(const ArRuntime&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&kTable, this};
    }

    // Moves every session through its states, on the frame thread before the engine reads the sessions.
    void update(double delta);

    // The size of the framebuffer of the window in pixels.
    [[nodiscard]] HaylenVec2 getWindowSize() const;

    void forget(const ArSession& session) noexcept;

  private:
    static HaylenString getName(void* self) noexcept;
    static HaylenResult getSupport(void* self, std::uint32_t mode, HaylenCallback done, HaylenError* error) noexcept;
    static HaylenResult open(void* self, const HaylenXrRuntimeRequest* request, HaylenCallback events, HaylenObject tracking, HaylenObject* result, HaylenError* error) noexcept;

    static bool enable(std::vector<std::string_view>& enabled, HaylenString name);

    HaylenResult openSession(const HaylenXrRuntimeRequest& request, HaylenCallback events, HaylenObject tracking, HaylenObject* result, HaylenError* error);

    static const HaylenXrRuntimeTable kTable;

    const HaylenObject& window;
    std::vector<std::unique_ptr<ArSession>> sessions;
};

} // namespace native_demo_plugin
