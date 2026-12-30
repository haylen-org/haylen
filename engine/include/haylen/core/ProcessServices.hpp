// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0673c1c8f1d3367f7b53a482da28eb16a925b6a207b43fcfe437d3e1fcb537b2`.
#pragma once

#include <algorithm>
#include <array>
#include <string_view>

namespace haylen::core {

// The services that the engine takes from the process before the plugins of an engine start, whose providers and wrappers are plugins of the process alone.
class ProcessServices final {
  public:
    ProcessServices() = delete;

    [[nodiscard]] static constexpr bool contains(std::string_view service) noexcept {
        return std::ranges::find(kNames, service) != kNames.end();
    }

  private:
    static constexpr std::array<std::string_view, 20> kNames{"haylen.core.Executor", "haylen.platform.Accessibility", "haylen.platform.AudioRoute", "haylen.platform.BackgroundAudio", "haylen.platform.Clipboard", "haylen.platform.Desktop", "haylen.platform.DeviceScreen", "haylen.platform.FrameDriver", "haylen.platform.Links", "haylen.platform.NativeCalls", "haylen.platform.Notices", "haylen.platform.Outputs", "haylen.platform.Screens", "haylen.platform.System", "haylen.platform.SystemDisplays", "haylen.platform.SystemState", "haylen.platform.TextInput", "haylen.platform.UserData", "haylen.platform.Window", "haylen.platform.WindowSize"};
};

} // namespace haylen::core
