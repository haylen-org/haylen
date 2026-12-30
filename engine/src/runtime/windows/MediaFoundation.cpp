#include "runtime/windows/MediaFoundation.hpp"

#include <string>

#include "haylen/core/ContractError.hpp"

namespace haylen::platform::windows {

const MediaFoundation::Library& MediaFoundation::open() {
    const std::scoped_lock guard(lock);
    if (!loaded) {
        library = load();
        loaded = true;
    }

    if (!library) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "Videos play on Windows through Media Foundation, which this edition of Windows lacks. " + std::string(kInstall));
    }

    return *library;
}

std::optional<MediaFoundation::Library> MediaFoundation::load() const {
    const HMODULE platform = LoadLibraryExW(platformName, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (platform == nullptr) {
        return std::nullopt;
    }

    const HMODULE reading = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (reading == nullptr) {
        FreeLibrary(platform);
        return std::nullopt;
    }

    Library loading;
    bool complete = true;
    complete = find(platform, loading.start, "MFStartup") && complete;
    complete = find(platform, loading.shutdown, "MFShutdown") && complete;
    complete = find(platform, loading.createAttributes, "MFCreateAttributes") && complete;
    complete = find(platform, loading.createMediaType, "MFCreateMediaType") && complete;
    complete = find(platform, loading.createByteStream, "MFCreateMFByteStreamOnStream") && complete;
    complete = find(reading, loading.createSourceReader, "MFCreateSourceReaderFromByteStream") && complete;
    if (!complete) {
        FreeLibrary(reading);
        FreeLibrary(platform);
        return std::nullopt;
    }

    return loading;
}

} // namespace haylen::platform::windows
