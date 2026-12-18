#include "platform/ContractWindow.hpp"

namespace haylen::platform {

GpuApi ContractWindow::write(gpu::Device::Api value) noexcept {
    static_assert(static_cast<GpuApi>(gpu::Device::Api::None) == GpuApi::None && static_cast<GpuApi>(gpu::Device::Api::Metal) == GpuApi::Metal && static_cast<GpuApi>(gpu::Device::Api::Direct3D11) == GpuApi::Direct3D11);
    static_assert(static_cast<GpuApi>(gpu::Device::Api::OpenGlEs) == GpuApi::OpenGlEs && static_cast<GpuApi>(gpu::Device::Api::WebGpu) == GpuApi::WebGpu && static_cast<GpuApi>(gpu::Device::Api::Port) == GpuApi::Port);
    return static_cast<GpuApi>(value);
}

gpu::Device::Api ContractWindow::read(GpuApi value) noexcept {
    return static_cast<gpu::Device::Api>(value);
}

WindowClient::Cursor ContractWindow::write(Window::Cursor value) noexcept {
    static_assert(static_cast<WindowClient::Cursor>(Window::Cursor::Default) == WindowClient::Cursor::Default && static_cast<WindowClient::Cursor>(Window::Cursor::IBeam) == WindowClient::Cursor::IBeam);
    static_assert(static_cast<WindowClient::Cursor>(Window::Cursor::ResizeAll) == WindowClient::Cursor::ResizeAll && static_cast<WindowClient::Cursor>(Window::Cursor::NotAllowed) == WindowClient::Cursor::NotAllowed);
    return static_cast<WindowClient::Cursor>(value);
}

Window::Cursor ContractWindow::read(WindowClient::Cursor value) noexcept {
    return static_cast<Window::Cursor>(value);
}

WindowClient::MouseMode ContractWindow::write(Window::MouseMode value) noexcept {
    static_assert(static_cast<WindowClient::MouseMode>(Window::MouseMode::Normal) == WindowClient::MouseMode::Normal && static_cast<WindowClient::MouseMode>(Window::MouseMode::Locked) == WindowClient::MouseMode::Locked);
    static_assert(static_cast<WindowClient::MouseMode>(Window::MouseMode::ConfinedHidden) == WindowClient::MouseMode::ConfinedHidden);
    return static_cast<WindowClient::MouseMode>(value);
}

Window::MouseMode ContractWindow::read(WindowClient::MouseMode value) noexcept {
    return static_cast<Window::MouseMode>(value);
}

WindowClient::FullscreenTarget ContractWindow::write(const FullscreenTarget& value) noexcept {
    if (!value.mode) {
        return {.display = value.display.id};
    }

    const Display::Mode& mode = *value.mode;
    return {.display = value.display.id, .exclusive = true, .width = mode.width, .height = mode.height, .refreshRate = mode.refreshRate, .scale = mode.scale};
}

std::optional<Display::Mode> ContractWindow::readMode(const WindowClient::FullscreenTarget& value) noexcept {
    if (!value.exclusive) {
        return std::nullopt;
    }

    return Display::Mode{.width = value.width, .height = value.height, .refreshRate = value.refreshRate, .scale = value.scale};
}

} // namespace haylen::platform
