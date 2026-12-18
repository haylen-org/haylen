#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/AccessibilitySettings.hpp"
#include "haylen/platform/Battery.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/ReturnOverlayStyle.hpp"
#include "haylen/platform/ScreenRequest.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemFont.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/Theme.hpp"
#include "haylen/platform/ThermalState.hpp"
#include "haylen/platform/Window.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::core {
class Kernel;
}

namespace haylen::platform {

class DevelopmentSession;

// Boundary between the portable engine and a platform. The hosts of the platform layers implement it for real devices, the one of SDL and the one of Android, and the headless platform implements it for tests.
class Host : public Window {
  public:
    // The reason of an engine that started for the window of the app.
    static constexpr std::string_view kWindowLaunchReason = "window";

    // Creates the GPU device, which draws into the window of the host. One exists while an app runs.
    [[nodiscard]] virtual std::unique_ptr<gpu::Device> createGpuDevice() = 0;
    [[nodiscard]] virtual audio::Mixer::Setup getAudioSetup() const = 0;

    // Whether the window composes the alpha of every frame with the desktop.
    [[nodiscard]] virtual bool isFrameTransparent() const noexcept = 0;

    // What the window system of the session keeps to itself, such as the place of every window in a Wayland session.
    [[nodiscard]] virtual DesktopClient::Limits getWindowLimits() const noexcept = 0;

    // Whether the window system takes a new frame of the window now. A Wayland compositor that still holds the frame callback of the last frame, or that suspends the window, takes none, and a frame then draws nothing while the app runs on.
    [[nodiscard]] virtual bool isTakingFrames() const noexcept = 0;
    [[nodiscard]] virtual math::Insets getSafeAreaInsets() const = 0;

    // The height in framebuffer pixels of the status bar that shows over the top of the app, or 0 while none shows.
    [[nodiscard]] virtual float getStatusBarHeight() const = 0;

    // The screen edges that native views of plugins reserve, the largest reservation on each edge in framebuffer pixels, which the engine adds to the safe area.
    [[nodiscard]] virtual math::Insets getReservedInsets() const = 0;

    // Whether native UI of plugins covers the app, such as a full screen ad or a sign-in form.
    [[nodiscard]] virtual bool isAppCovered() const = 0;

    // The development session of a process that plays an app while it is being made, or null for every app that ships. It outlives the apps that restart on the host.
    [[nodiscard]] virtual DevelopmentSession* getDevelopmentSession() const noexcept = 0;

    // The kernel of the process, which outlives every engine that the host plays.
    [[nodiscard]] virtual core::Kernel& getKernel() noexcept = 0;

    // Whether the Lua debugger may halt the frame thread while the platform keeps running, which a web page cannot, since it runs the app on the thread that delivers every message.
    [[nodiscard]] virtual bool canHaltFrames() const noexcept = 0;

    // Keeps the platform responsive while the Lua debugger halts the frame thread: it processes the pending window and system events, which reach the app only once it goes on, and returns whether the platform asks the frame to finish, such as a quit or a window that goes away.
    [[nodiscard]] virtual bool pumpHaltedEvents() = 0;

    // Whether the app that plays was launched by another app of the process, which starts again when it quits.
    [[nodiscard]] virtual bool isLaunched() const noexcept = 0;

    // The colors of the panel of the hold that leaves the app that plays, which the app that launched it named.
    [[nodiscard]] virtual const ReturnOverlayStyle& getReturnOverlayStyle() const noexcept = 0;

    // The arguments that the launch of the process gave the app, every argument after `--` of its command line, which an app that another app launched never has.
    [[nodiscard]] virtual std::span<const std::string> getLaunchArguments() const noexcept = 0;

    // Why the engine of the app started: `kWindowLaunchReason` for the window of the app, or the reason of the oldest hold of the engine that lasted when it started without a window, such as `car`.
    [[nodiscard]] virtual std::string_view getLaunchReason() const noexcept = 0;

    // Whether the app that plays may reach native code and other programs through the `ffi`, `process` and `haylen.native` modules and the functions `io.popen` and `os.execute`, which an app launched without native access, and every app it launches, may not.
    [[nodiscard]] virtual bool hasNativeAccess() const noexcept = 0;
};

} // namespace haylen::platform
