// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `bfb4f71d3005084528605f1b11934703d40be344514d33da79830d34ee8a6592`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.VideoStream`, which calls the table of its provider. A video stream of a plugin, which the app draws through `videoStream` of the handle of the plugin and which keeps only the newest frame. It lives as long as the process, so the plugin keeps it for good.
class VideoStreamClient final {
  public:
    // The buffers of the platforms that hold frames on the GPU.
    enum class BufferKind : std::uint32_t {
        PixelBuffer,
        HardwareBuffer,
        VideoFrame,
        SharedHandle,
        DmaBuf,
    };

    // The pixel formats of the buffers of frames on the GPU, four bytes per pixel in one plane.
    enum class BufferFormat : std::uint32_t {
        Rgba8,
        Bgra8,
    };

    // A frame of the stream in a buffer of the platform, which the graphics device samples without a copy. The producer keeps the buffer as it is until the callback of `pushGpuFrame` hears that the engine let go of it.
    struct GpuFrame {
        VideoStreamClient::BufferKind kind{};
        std::uint64_t handle{};
        std::uint32_t width{};
        std::uint32_t height{};
        VideoStreamClient::BufferFormat format{};
        std::uint32_t stride{};
        std::uint32_t offset{};
        std::uint64_t modifier{};
        std::int64_t fence{};
        std::uint64_t fenceValue{};
        double timestamp{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoStreamGpuFrame toC(const GpuFrame& value) noexcept {
            HaylenPlatformVideoStreamGpuFrame result{};
            result.header.type = HAYLEN_PLATFORM_VIDEO_STREAM_GPU_FRAME_TYPE;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.handle = value.handle;
            result.width = value.width;
            result.height = value.height;
            result.format = static_cast<std::uint32_t>(value.format);
            result.stride = value.stride;
            result.offset = value.offset;
            result.modifier = value.modifier;
            result.fence = value.fence;
            result.fenceValue = value.fenceValue;
            result.timestamp = value.timestamp;
            return result;
        }
        [[nodiscard]] static GpuFrame fromC(const HaylenPlatformVideoStreamGpuFrame& value) noexcept {
            GpuFrame result;
            result.kind = static_cast<VideoStreamClient::BufferKind>(value.kind);
            result.handle = value.handle;
            result.width = value.width;
            result.height = value.height;
            result.format = static_cast<VideoStreamClient::BufferFormat>(value.format);
            result.stride = value.stride;
            result.offset = value.offset;
            result.modifier = value.modifier;
            result.fence = value.fence;
            result.fenceValue = value.fenceValue;
            result.timestamp = value.timestamp;
            result.next = value.header.next;
            return result;
        }
    };

    // A frame of a buffer that the engine let go of, which `pushGpuFrame` reports.
    struct Released {
        double timestamp{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformVideoStreamReleased toC(const Released& value) noexcept {
            HaylenPlatformVideoStreamReleased result{};
            result.header.type = HAYLEN_PLATFORM_VIDEO_STREAM_RELEASED_TYPE;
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

    void pushGpuFrame(const VideoStreamClient::GpuFrame& frame, HaylenCallback released) const {
        const HaylenPlatformVideoStreamGpuFrame frameValue = VideoStreamClient::GpuFrame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pushGpuFrame(self, &frameValue, released, failure.getError());
        failure.check(code, kName, "pushGpuFrame");
    }

  private:
    const HaylenPlatformVideoStreamTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::VideoStreamClient::BufferKind> : EnumTable<haylen::platform::VideoStreamClient::BufferKind> {
    static constexpr std::array<Entry, 5> kNames{{{"pixelBuffer", Value::PixelBuffer}, {"hardwareBuffer", Value::HardwareBuffer}, {"videoFrame", Value::VideoFrame}, {"sharedHandle", Value::SharedHandle}, {"dmaBuf", Value::DmaBuf}}};
};

template <> struct EnumNames<haylen::platform::VideoStreamClient::BufferFormat> : EnumTable<haylen::platform::VideoStreamClient::BufferFormat> {
    static constexpr std::array<Entry, 2> kNames{{{"rgba8", Value::Rgba8}, {"bgra8", Value::Bgra8}}};
};

} // namespace haylen::core
