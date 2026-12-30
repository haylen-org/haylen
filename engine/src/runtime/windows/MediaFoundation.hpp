#pragma once

#include <windows.h>

#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <mutex>
#include <optional>
#include <string_view>

namespace haylen::platform::windows {

// Media Foundation, the media framework of Windows, whose libraries the N editions of Windows leave out, so the engine loads them at run time and apps also run on systems without it. They stay loaded for the process. The video decoders open it on the I/O pool.
class MediaFoundation final {
  public:
    // The functions that the decoders call.
    struct Library {
        decltype(&::MFStartup) start = nullptr;
        decltype(&::MFShutdown) shutdown = nullptr;
        decltype(&::MFCreateAttributes) createAttributes = nullptr;
        decltype(&::MFCreateMediaType) createMediaType = nullptr;
        decltype(&::MFCreateMFByteStreamOnStream) createByteStream = nullptr;
        decltype(&::MFCreateSourceReaderFromByteStream) createSourceReader = nullptr;
    };

    // What a person does to play videos on a Windows without Media Foundation.
    static constexpr std::string_view kInstall = "Add the \"Media Feature Pack\" in the optional features of the settings of Windows and restart the PC.";

    // Takes the name of the library with the core of Media Foundation.
    explicit MediaFoundation(const wchar_t* platformLibrary = L"mfplat.dll") noexcept : platformName(platformLibrary) {}

    // Loads Media Foundation the first time and returns its functions. Throws `core::ContractError` with the result `unsupported` on a Windows without it.
    [[nodiscard]] const Library& open();

  private:
    [[nodiscard]] std::optional<Library> load() const;
    template <typename Function> [[nodiscard]] static bool find(HMODULE module, Function& function, const char* name) noexcept {
        function = reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(module, name)));
        return function != nullptr;
    }

    const wchar_t* platformName;
    std::mutex lock;
    std::optional<Library> library;
    bool loaded = false;
};

} // namespace haylen::platform::windows
