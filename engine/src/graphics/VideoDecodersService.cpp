#include "graphics/VideoDecodersService.hpp"

#include <format>
#include <string>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::graphics {

void VideoDecodersService::start(core::LifetimesService& owners, platform::SystemVideoDecodersClient platformDecoders) noexcept {
    lifetimes = &owners;
    system = platformDecoders;
}

void VideoDecodersService::stop() noexcept {
    entries.clear();
    lifetimes = nullptr;
}

HaylenHandle VideoDecodersService::add(VideoDecoderClient decoder, HaylenOwner owner) {
    if (!decoder.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The service \"haylen.graphics.VideoDecoders\" adds no decoder without the object that implements it.");
    }

    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    checkExtensions(decoder);

    const auto added = std::make_shared<const Added>(Added{.client = decoder, .calls = std::make_shared<core::PluginCalls>("The video decoder of a plugin")});
    return entries.add(decoders.add(added, lifetime), added->calls, lifetime);
}

void VideoDecodersService::remove(HaylenHandle decoder) {
    entries.remove(decoder, std::format("The decoder {}", decoder));
}

// Each decoder reads the first bytes of the lent file during its call alone, and the decoder that opens it takes it, so only a call that fails before a decoder took the file, such as for a decoder that left meanwhile, releases it here.
platform::VideoReaderClient VideoDecodersService::open(io::PackageReaderClient file, std::string_view path) {
    bool taken = false;
    try {
        if (const std::shared_ptr<const Added> decoder = find(file)) {
            // clang-format off
            return decoder->calls->run([&] {
                taken = true;
                return decoder->client.open(file, path);
            });
            // clang-format on
        }
    } catch (...) {
        if (!taken) {
            file.release();
        }

        throw;
    }

    if (!system.isPresent()) {
        file.release();
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(platform::SystemVideoDecodersClient::kAbsent));
    }

    return system.open(file, path);
}

std::shared_ptr<const VideoDecodersService::Added> VideoDecodersService::find(io::PackageReaderClient file) const {
    // clang-format off
    return decoders.findLast([file](const Added& decoder) {
        return decoder.calls->ask([&] { return decoder.client.recognizes(file); });
    });
    // clang-format on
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
