#pragma once

#include <concepts>
#include <condition_variable>
#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenPlatform.h>
#include <haylen/core/ContractCallback.hpp>

#include "NativeDemoIslandWindow.hpp"
#include "NativeDemoServices.hpp"

namespace native_demo_plugin {

// The view `video` of the demo on a desktop, the moving island. In the `layered` mode it is the child window of `NativeDemoIslandWindow`, and in the `stream` mode a thread of the part pushes its frames into the video stream `view-<id>` while the view shows, as on the other platforms. A click on either sends the event `tapped` with the mode. The platform calls it on the frame thread from the call that made it until it releases it.
class NativeDemoIslandView final {
  public:
    // Makes the view that the request asks for, which owns the callback of its events from then on, and throws `std::runtime_error` with the reason when the system or the engine refuses one.
    static HaylenObject make(const NativeDemoServices& services, const HaylenPlatformNativeViewMakerRequest& request, haylen::core::ContractCallback events);

    NativeDemoIslandView(const NativeDemoIslandView&) = delete;
    NativeDemoIslandView& operator=(const NativeDemoIslandView&) = delete;
    ~NativeDemoIslandView() = default;

  private:
    NativeDemoIslandView(const NativeDemoServices& contract, haylen::core::ContractCallback events, std::string_view modeName);

    static std::uint64_t getWindow(void* self);
    static HaylenString getAccessible(void* self);
    static void setParams(void* self, HaylenString params);
    static void setVisible(void* self, bool visible);
    static HaylenResult pointer(void* self, const HaylenPlatformNativeViewPointer* pointer, HaylenError* error);
    static HaylenResult key(void* self, const HaylenPlatformNativeViewKey* key, HaylenError* error);
    static void text(void* self, HaylenString text);
    static void focus(void* self, std::uint32_t entry);
    static void release(void* self);

    static const HaylenPlatformNativeViewContentTable kTable;

    void report(std::uint32_t kind, std::string_view name = {}, std::string_view data = {}) const;
    void tap() const;

    // Runs what the person did in the window of the view or the thread of its frames, whose failure no caller hears, so it goes to the log of the engine.
    template <std::invocable Body> void answer(Body&& body) const {
        try {
            body();
        } catch (const std::exception& failure) {
            services.logError(failure.what());
        }
    }

    // Draws the frames at the rate of the video while the view shows, until the view goes.
    void play(const std::stop_token& stop, HaylenObject stream);

    const NativeDemoServices& services;
    haylen::core::ContractCallback listener;
    std::string mode;
    std::unique_ptr<NativeDemoIslandWindow> window;
    std::mutex mutex;
    std::condition_variable_any wake;
    bool shown = true;
    std::jthread player;
};

} // namespace native_demo_plugin
