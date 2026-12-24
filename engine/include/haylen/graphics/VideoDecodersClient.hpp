// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `242f9685fd5aa4e5878cd4ebaf4d424dfa189378882fa18cb517f7bca1f63836`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/VideoDecoderClient.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "haylen/platform/VideoReaderClient.hpp"

namespace haylen::graphics {

// The client of the service `haylen.graphics.VideoDecoders`, which calls the table of its provider. The decoders of video files, which every video of the engine opens its file through. A file whose first bytes a decoder of a plugin recognizes opens through it, the decoder added last first, and every other file opens through the decoders of the platform of `haylen.platform.SystemVideoDecoders`.
class VideoDecodersClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics.VideoDecoders";

    VideoDecodersClient() = default;
    explicit VideoDecodersClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsVideoDecodersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(VideoDecoderClient decoder, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, decoder.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle decoder) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, decoder, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] haylen::platform::VideoReaderClient open(haylen::io::PackageReaderClient file, std::string_view path) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, file.getObject(), haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<haylen::platform::VideoReaderClient>(result, kName, "open");
        return haylen::platform::VideoReaderClient(result);
    }

  private:
    const HaylenGraphicsVideoDecodersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics
