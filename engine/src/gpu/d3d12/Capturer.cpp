#include "gpu/d3d12/Capturer.hpp"

#include <format>
#include <stdexcept>

#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu::d3d12 {

std::unique_ptr<Capturer> Capturer::find() {
    const HMODULE library = GetModuleHandleW(L"WinPixGpuCapturer.dll");
    if (library == nullptr) {
        return nullptr;
    }

    const auto beginFunction = reinterpret_cast<BeginCapture>(reinterpret_cast<void*>(GetProcAddress(library, "BeginProgrammaticGpuCapture")));
    const auto endFunction = reinterpret_cast<EndCapture>(reinterpret_cast<void*>(GetProcAddress(library, "EndProgrammaticGpuCapture")));
    if (beginFunction == nullptr || endFunction == nullptr) {
        return nullptr;
    }

    return std::unique_ptr<Capturer>(new Capturer(beginFunction, endFunction));
}

void Capturer::begin(const std::filesystem::path& path) {
    if (capturing) {
        throw ContractError(ContractError::Rule::Capture);
    }

    document = path;
    document += ".wpix";
    fileName = document.wstring();
    const Parameters parameters{.fileName = fileName.c_str()};
    const HRESULT result = beginCapture(&parameters);
    if (FAILED(result)) {
        throw std::runtime_error(std::format("PIX did not start the capture, with the error 0x{:08X}.", static_cast<std::uint32_t>(result)));
    }

    capturing = true;
}

std::filesystem::path Capturer::end() {
    if (!capturing) {
        throw ContractError(ContractError::Rule::Capture);
    }

    capturing = false;
    const HRESULT result = endCapture();
    if (FAILED(result)) {
        throw std::runtime_error(std::format("PIX failed to write the capture, with the error 0x{:08X}.", static_cast<std::uint32_t>(result)));
    }

    return document;
}

} // namespace haylen::gpu::d3d12
