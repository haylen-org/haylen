#include "graphics/VideoDecodersService.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::graphics {

void VideoDecodersService::start(core::LifetimesService& owners, platform::SystemVideoDecodersClient platformDecoders) noexcept {
    lifetimes = &owners;
    system = platformDecoders;
}

void VideoDecodersService::stop() noexcept {
    const std::scoped_lock lock(mutex);
    entries.clear();
    lifetimes = nullptr;
}

HaylenHandle VideoDecodersService::add(VideoDecoderClient decoder, HaylenOwner owner) {
    if (!decoder.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The service \"haylen.graphics.VideoDecoders\" adds no decoder without the object that implements it.");
    }

    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    checkExtensions(decoder);

    const std::scoped_lock lock(mutex);
    std::erase_if(entries, [](const Entry& entry) { return entry.owner.isEnded(); });
    const HaylenHandle handle = next++;
    entries.push_back({.handle = handle, .decoder = decoder, .owner = lifetime});
    return handle;
}

void VideoDecodersService::remove(HaylenHandle decoder) {
    const std::scoped_lock lock(mutex);
    const auto found = std::ranges::find_if(entries, [decoder](const Entry& entry) { return entry.handle == decoder && !entry.owner.isEnded(); });
    if (found == entries.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The decoder {} was removed or never added.", decoder));
    }

    entries.erase(found);
}

// Each decoder reads the first bytes of the lent file during its call alone, and the decoder that opens it takes it, so only a call that fails before a decoder took the file releases it here.
platform::VideoReaderClient VideoDecodersService::open(io::PackageReaderClient file, std::string_view path) {
    VideoDecoderClient decoder;
    try {
        decoder = find(file);
    } catch (...) {
        file.release();
        throw;
    }

    if (decoder.isPresent()) {
        return decoder.open(file, path);
    }

    if (!system.isPresent()) {
        file.release();
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(platform::SystemVideoDecodersClient::kAbsent));
    }

    return system.open(file, path);
}

VideoDecoderClient VideoDecodersService::find(io::PackageReaderClient file) const {
    std::vector<VideoDecoderClient> answering;
    {
        const std::scoped_lock lock(mutex);
        for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
            if (!entry->owner.isEnded()) {
                answering.push_back(entry->decoder);
            }
        }
    }

    for (const VideoDecoderClient& decoder : answering) {
        if (decoder.recognizes(file)) {
            return decoder;
        }
    }

    return {};
}

void VideoDecodersService::checkExtensions(VideoDecoderClient decoder) {
    std::vector<std::string> extensions;
    decoder.listExtensions(HaylenSink{.write = &VideoDecodersService::collect, .user = &extensions});
    if (extensions.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A decoder of videos of a plugin lists no extension of the files of its format.");
    }

    for (const std::string& extension : extensions) {
        if (!extension.starts_with('.') || extension.size() < 2) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "The decoder of videos of a plugin names the extension \"" + extension + "\". Name each extension with its dot, such as \".mkv\".");
        }
    }
}

void VideoDecodersService::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const VideoDecoderClient::Extension extension = VideoDecoderClient::Extension::fromC(*static_cast<const HaylenGraphicsVideoDecoderExtension*>(item));
        static_cast<std::vector<std::string>*>(user)->emplace_back(extension.text);
    });
    // clang-format on
}

} // namespace haylen::graphics
