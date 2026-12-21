// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c3ed93cfe4890d5d32d09c22ec811f87db8ca772642136db3c80a85b3ca94280`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "haylen/platform/VideoDecoderClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.VideoDecoders`, which calls the table of its provider. The decoder of video files of the platform, such as AVFoundation on Apple platforms, the media codecs of Android and Media Foundation on Windows, which the video of the engine opens the files of the package with.
class VideoDecodersClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.VideoDecoders";
    static constexpr std::string_view kAbsent = "This platform has no decoder of video files.";

    VideoDecodersClient() = default;
    explicit VideoDecodersClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformVideoDecodersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] VideoDecoderClient open(haylen::io::PackageReaderClient file, std::string_view path) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, file.getObject(), haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "open");
        return VideoDecoderClient(result);
    }

  private:
    const HaylenPlatformVideoDecodersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
