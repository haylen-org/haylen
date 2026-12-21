// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `37b4f199e76ecc72cbc2fdb4cf5cd432d6785d0afbb0d695248dec6bdd0dafce`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.VideoStream`, which calls the table of its provider. A video stream of a plugin, which the app draws through `videoStream` of the handle of the plugin and which keeps only the newest frame. It lives as long as the process, so the plugin keeps it for good.
class VideoStreamClient final {
  public:
    // A frame of the stream in the pixel format of the stream.
    struct Frame {
        std::span<const std::byte> pixels{};
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t stride{};
        double timestamp{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoStreamFrame toC(const Frame& value) noexcept {
            HaylenPlatformVideoStreamFrame result{};
            result.header.type = HAYLEN_PLATFORM_VIDEO_STREAM_FRAME_TYPE;
            result.header.next = value.next;
            result.pixels = haylen::core::ContractValues::toC(value.pixels);
            result.width = value.width;
            result.height = value.height;
            result.stride = value.stride;
            result.timestamp = value.timestamp;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenPlatformVideoStreamFrame& value) noexcept {
            Frame result;
            result.pixels = haylen::core::ContractValues::fromC(value.pixels);
            result.width = value.width;
            result.height = value.height;
            result.stride = value.stride;
            result.timestamp = value.timestamp;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.VideoStream";

    VideoStreamClient() = default;
    explicit VideoStreamClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformVideoStreamTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void push(const VideoStreamClient::Frame& frame) const {
        const HaylenPlatformVideoStreamFrame frameValue = VideoStreamClient::Frame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->push(self, &frameValue, failure.getError());
        failure.check(code, kName, "push");
    }

  private:
    const HaylenPlatformVideoStreamTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
