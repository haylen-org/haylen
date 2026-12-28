// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `44f45b4529e8dbe81b5df335b5ea721b3f5862b2d26f84f4e088ae790f25c3da`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/FrameFormat.hpp"
#include "haylen/gpu/FrameKind.hpp"
#include "haylen/gpu/PlatformFrame.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.VideoStream`, which calls the table of its provider. A video stream of a plugin, which the app draws through `videoStream` of the handle of the plugin and which keeps only the newest frame. It lives as long as the process, so the plugin keeps it for good.
class VideoStreamClient final {
  public:
    // A frame of a buffer that the engine let go of, which `pushGpuFrame` reports.
    struct Released {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_VIDEO_STREAM_RELEASED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.VideoStream.Released";

        double timestamp{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoStreamReleased toC(const Released& value) noexcept {
            HaylenPlatformVideoStreamReleased result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.timestamp = value.timestamp;
            return result;
        }
        [[nodiscard]] static Released fromC(const HaylenPlatformVideoStreamReleased& value) noexcept {
            Released result;
            result.timestamp = value.timestamp;
            result.next = value.header.next;
            return result;
        }
    };

    // A frame of the stream in the pixel format of the stream.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_VIDEO_STREAM_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.VideoStream.Frame";

        std::span<const std::byte> pixels{};
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t stride{};
        double timestamp{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoStreamFrame toC(const Frame& value) noexcept {
            HaylenPlatformVideoStreamFrame result{};
            result.header.type = kType;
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->push == nullptr) {
            return "the function \"push\"";
        }
        if (table->pushGpuFrame == nullptr) {
            return "the function \"pushGpuFrame\"";
        }
        if (table->importsGpuFrames == nullptr) {
            return "the function \"importsGpuFrames\"";
        }
        return {};
    }

    void push(const VideoStreamClient::Frame& frame) const {
        const HaylenPlatformVideoStreamFrame frameValue = VideoStreamClient::Frame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->push(self, &frameValue, failure.getError());
        failure.check(code, kName, "push");
    }

    void pushGpuFrame(const haylen::gpu::PlatformFrame& frame, double timestamp, HaylenCallback released) const {
        const HaylenGpuPlatformFrame frameValue = haylen::gpu::PlatformFrame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pushGpuFrame(self, &frameValue, timestamp, released, failure.getError());
        failure.check(code, kName, "pushGpuFrame");
    }

    [[nodiscard]] bool importsGpuFrames(haylen::gpu::FrameKind kind, haylen::gpu::FrameFormat format) const noexcept {
        return table->importsGpuFrames(self, static_cast<std::uint32_t>(kind), static_cast<std::uint32_t>(format));
    }

  private:
    const HaylenPlatformVideoStreamTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
