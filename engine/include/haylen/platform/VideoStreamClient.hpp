// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `e1bc42adc1b35ff35ab25865f88f6f9b5f866f1f296e51d8f052e4e757de6b60`.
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

    // The pixel formats of the buffers of frames on the GPU: colors of four bytes per pixel in one plane, or video in a luma plane and a chroma plane of half the width and height.
    enum class BufferFormat : std::uint32_t {
        Rgba8,
        Bgra8,
        Nv12,
        P010,
    };

    // The colors of the primaries that the luma and chroma of a video frame encode.
    enum class ColorMatrix : std::uint32_t {
        Bt601,
        Bt709,
        Bt2020,
    };

    // The span of the values of the luma and chroma of a video frame.
    enum class ColorRange : std::uint32_t {
        Video,
        Full,
    };

    // A frame of the stream in a buffer of the platform, which the GPU converts into the image of the stream without a copy of its pixels on the CPU. The producer keeps the buffer as it is until the callback of `pushGpuFrame` hears that the engine let go of it.
    struct GpuFrame {
        VideoStreamClient::BufferKind kind{};
        std::uint64_t handle{};
        std::uint32_t width{};
        std::uint32_t height{};
        VideoStreamClient::BufferFormat format{};
        VideoStreamClient::ColorMatrix matrix{};
        VideoStreamClient::ColorRange range{};
        std::uint32_t stride{};
        std::uint32_t offset{};
        std::int64_t chromaHandle{};
        std::uint32_t chromaStride{};
        std::uint32_t chromaOffset{};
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
            result.matrix = static_cast<std::uint32_t>(value.matrix);
            result.range = static_cast<std::uint32_t>(value.range);
            result.stride = value.stride;
            result.offset = value.offset;
            result.chromaHandle = value.chromaHandle;
            result.chromaStride = value.chromaStride;
            result.chromaOffset = value.chromaOffset;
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
            result.matrix = static_cast<VideoStreamClient::ColorMatrix>(value.matrix);
            result.range = static_cast<VideoStreamClient::ColorRange>(value.range);
            result.stride = value.stride;
            result.offset = value.offset;
            result.chromaHandle = value.chromaHandle;
            result.chromaStride = value.chromaStride;
            result.chromaOffset = value.chromaOffset;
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

    [[nodiscard]] bool importsGpuFrames(VideoStreamClient::BufferKind kind, VideoStreamClient::BufferFormat format) const noexcept {
        return table->importsGpuFrames(self, static_cast<std::uint32_t>(kind), static_cast<std::uint32_t>(format));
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
    static constexpr std::array<Entry, 4> kNames{{{"rgba8", Value::Rgba8}, {"bgra8", Value::Bgra8}, {"nv12", Value::Nv12}, {"p010", Value::P010}}};
};

template <> struct EnumNames<haylen::platform::VideoStreamClient::ColorMatrix> : EnumTable<haylen::platform::VideoStreamClient::ColorMatrix> {
    static constexpr std::array<Entry, 3> kNames{{{"bt601", Value::Bt601}, {"bt709", Value::Bt709}, {"bt2020", Value::Bt2020}}};
};

template <> struct EnumNames<haylen::platform::VideoStreamClient::ColorRange> : EnumTable<haylen::platform::VideoStreamClient::ColorRange> {
    static constexpr std::array<Entry, 2> kNames{{{"video", Value::Video}, {"full", Value::Full}}};
};

} // namespace haylen::core
