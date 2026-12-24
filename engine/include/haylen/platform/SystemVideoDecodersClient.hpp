// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `421f1bd26d25e5688c125e62792c8fce2633f9cfd777bcd562d52b63c70118d7`.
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
#include "haylen/platform/VideoReaderClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.SystemVideoDecoders`, which calls the table of its provider. The decoders of video files of the platform, such as AVFoundation on Apple platforms, the media codecs of Android and Media Foundation on Windows, which open every video file that no decoder of `haylen.graphics.VideoDecoders` recognizes.
class SystemVideoDecodersClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.SystemVideoDecoders";
    static constexpr std::string_view kAbsent = "This platform has no decoder of video files.";

    SystemVideoDecodersClient() = default;
    explicit SystemVideoDecodersClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformSystemVideoDecodersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] VideoReaderClient open(haylen::io::PackageReaderClient file, std::string_view path) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, file.getObject(), haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "open");
        failure.require(result, kName, "open");
        return VideoReaderClient(result);
    }

  private:
    const HaylenPlatformSystemVideoDecodersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
