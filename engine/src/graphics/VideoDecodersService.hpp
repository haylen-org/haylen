#pragma once

#include <memory>
#include <string_view>

#include "core/PluginEntries.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/OwnedList.hpp"
#include "haylen/core/PluginCalls.hpp"
#include "haylen/graphics/VideoDecoderClient.hpp"
#include "haylen/graphics/VideoDecodersProvider.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "haylen/platform/SystemVideoDecodersClient.hpp"
#include "haylen/platform/VideoReaderClient.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::graphics {

// The provider of `haylen.graphics.VideoDecoders`, which opens each video file through the decoder of a plugin that recognizes its first bytes, the decoder added last first, and every other file through the decoders of the platform. The decoders are added and removed on the frame thread, while files open on the workers of the I/O pool.
class VideoDecodersService final : public VideoDecodersProvider {
  public:
    // Takes the owners of the kernel, which turn the owners of the decoders into their lifetimes, and the decoders of the platform, which are absent on a platform without them, once the engine starts the video plugin.
    void start(core::LifetimesService& owners, platform::SystemVideoDecodersClient platformDecoders) noexcept;

    // Removes the decoders that plugins added once the plugin stops, while the decoders of the platform stay for the files that still open.
    void stop() noexcept;

    [[nodiscard]] HaylenHandle add(VideoDecoderClient decoder, HaylenOwner owner) override;
    void remove(HaylenHandle decoder) override;
    [[nodiscard]] platform::VideoReaderClient open(io::PackageReaderClient file, std::string_view path) override;

  private:
    // A decoder of a plugin with the calls of the workers inside it.
    struct Added {
        VideoDecoderClient client;
        std::shared_ptr<core::PluginCalls> calls;
    };

    // Returns the decoder of a plugin that recognizes the file, or nothing when none does.
    [[nodiscard]] std::shared_ptr<const Added> find(io::PackageReaderClient file) const;

    // Fails with `invalid` for a decoder that lists no extension or an extension without its dot.
    static void checkExtensions(VideoDecoderClient decoder);
    static void collect(void* user, const void* item);

    core::LifetimesService* lifetimes = nullptr;
    platform::SystemVideoDecodersClient system;
    core::OwnedList<const Added> decoders;
    core::PluginEntries entries;
};

} // namespace haylen::graphics
