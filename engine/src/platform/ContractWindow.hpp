#pragma once

#include <optional>

#include "haylen/gpu/Device.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/FullscreenTarget.hpp"
#include "haylen/platform/GpuApi.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowClient.hpp"

namespace haylen::platform {

// Converts what the window of a platform takes between the types of the engine and those of `haylen.platform.Window`, whose graphics APIs, cursors and mouse modes keep the order of those of the engine.
class ContractWindow final {
  public:
    [[nodiscard]] static GpuApi write(gpu::Device::Api value) noexcept;
    [[nodiscard]] static gpu::Device::Api read(GpuApi value) noexcept;

    [[nodiscard]] static WindowClient::Cursor write(Window::Cursor value) noexcept;
    [[nodiscard]] static Window::Cursor read(WindowClient::Cursor value) noexcept;

    [[nodiscard]] static WindowClient::MouseMode write(Window::MouseMode value) noexcept;
    [[nodiscard]] static Window::MouseMode read(WindowClient::MouseMode value) noexcept;

    // The target borrows the id of the display of the fullscreen.
    [[nodiscard]] static WindowClient::FullscreenTarget write(const FullscreenTarget& value) noexcept;

    // The exact mode of a target, or none for the mode that the system picks.
    [[nodiscard]] static std::optional<Display::Mode> readMode(const WindowClient::FullscreenTarget& value) noexcept;
};

} // namespace haylen::platform
