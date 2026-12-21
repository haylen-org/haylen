#pragma once

#include <windows.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

#include "gpu/FrameCapture.hpp"

namespace haylen::gpu::d3d12 {

// Captures the frames of the Direct3D 12 device through the programmatic capture of PIX, which writes `.wpix` files, when the GPU capturer of PIX is in the process, as when PIX launched the app for a GPU capture. The engine never loads the capturer itself, since it hooks Direct3D before the device exists.
class Capturer final : public FrameCapture::Tool {
  public:
    // The capturer that the process holds, or null when it holds none.
    [[nodiscard]] static std::unique_ptr<Capturer> find();

    [[nodiscard]] Device::CaptureTool getKind() const noexcept override {
        return Device::CaptureTool::Pix;
    }

    // PIX writes the file of the path with the extension `.wpix`.
    void start(const std::filesystem::path& path) override;
    [[nodiscard]] std::filesystem::path finish() override;

  private:
    // The parameters of a capture take the name of its file first, within the room of the largest kind of capture that PIX describes the same way.
    struct Parameters {
        const wchar_t* fileName = nullptr;
        std::array<std::uint32_t, 14> others{};
    };

    using BeginCapture = HRESULT(WINAPI*)(const Parameters* parameters);
    using EndCapture = HRESULT(WINAPI*)();

    Capturer(BeginCapture beginFunction, EndCapture endFunction) noexcept : beginCapture(beginFunction), endCapture(endFunction) {}

    BeginCapture beginCapture;
    EndCapture endCapture;
    std::filesystem::path document;
    std::wstring fileName;
};

} // namespace haylen::gpu::d3d12
