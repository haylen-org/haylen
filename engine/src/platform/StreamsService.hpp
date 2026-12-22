#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/platform/AudioStream.hpp"
#include "haylen/platform/AudioStreamProvider.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/StreamsProvider.hpp"
#include "haylen/platform/VideoStream.hpp"
#include "haylen/platform/VideoStreamProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.Streams` over the streams of plugins that the process keeps, with one object of the contract for each stream, which lives as long as the stream. Every method is thread-safe.
class StreamsService final : public StreamsProvider {
  public:
    explicit StreamsService(PluginStreams& registry) noexcept : streams(registry) {}

    [[nodiscard]] VideoStreamClient openVideo(const StreamsClient::VideoOptions& options) override;
    [[nodiscard]] AudioStreamClient openAudio(const StreamsClient::AudioOptions& options) override;

  private:
    class Video final : public VideoStreamProvider {
      public:
        explicit Video(std::shared_ptr<VideoStream> value) noexcept : stream(std::move(value)) {}

        void push(const VideoStreamClient::Frame& frame) override;
        void pushGpuFrame(const VideoStreamClient::GpuFrame& frame, HaylenCallback released) override;
        [[nodiscard]] bool importsGpuFrames(VideoStreamClient::BufferKind kind, VideoStreamClient::BufferFormat format) noexcept override;

      private:
        // Tells the plugin that the engine let go of the buffer of a frame.
        static void release(const core::ContractCallback& callback, double timestamp) noexcept;

        // The kinds of the buffers of the graphics device, in the order of `VideoStreamClient::BufferKind`.
        static constexpr std::array<gpu::Device::ExternalFrame::Kind, 5> kBufferKinds{gpu::Device::ExternalFrame::Kind::PixelBuffer, gpu::Device::ExternalFrame::Kind::HardwareBuffer, gpu::Device::ExternalFrame::Kind::VideoFrame, gpu::Device::ExternalFrame::Kind::SharedHandle, gpu::Device::ExternalFrame::Kind::DmaBuf};

        std::shared_ptr<VideoStream> stream;
    };

    class Audio final : public AudioStreamProvider {
      public:
        explicit Audio(std::shared_ptr<AudioStream> value) noexcept : stream(std::move(value)) {}

        [[nodiscard]] std::uint64_t push(std::span<const std::byte> samples) override;

      private:
        template <typename T> [[nodiscard]] static std::span<const T> view(std::span<const std::byte> samples, std::uint32_t channels);

        std::shared_ptr<AudioStream> stream;
    };

    PluginStreams& streams;
    std::mutex mutex;
    std::map<const VideoStream*, std::unique_ptr<Video>> videos;
    std::map<const AudioStream*, std::unique_ptr<Audio>> audios;
};

} // namespace haylen::platform
