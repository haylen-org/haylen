// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `aef8b203ee427b0c0781ccfd4435f53fdc5e6f76225b8d95782ce98aceb6a78d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/FrameFormat.hpp"
#include "haylen/gpu/FrameKind.hpp"
#include "haylen/gpu/PlatformFrame.hpp"
#include "haylen/platform/VideoStreamClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.VideoStream`, whose object fills the table of the contract with the functions of the class.
class VideoStreamProvider {
  public:
    virtual ~VideoStreamProvider() = default;

    VideoStreamProvider(const VideoStreamProvider&) = delete;
    VideoStreamProvider& operator=(const VideoStreamProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] VideoStreamClient getClient() noexcept {
        return VideoStreamClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static VideoStreamProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<VideoStreamProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void push(const VideoStreamClient::Frame& frame) = 0;
    virtual void pushGpuFrame(const haylen::gpu::PlatformFrame& frame, double timestamp, HaylenCallback released) = 0;
    [[nodiscard]] virtual bool importsGpuFrames(haylen::gpu::FrameKind kind, haylen::gpu::FrameFormat format) noexcept = 0;

  protected:
    VideoStreamProvider() = default;

  private:
    static HaylenResult pushEntry(void* self, const HaylenPlatformVideoStreamFrame* frame, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, VideoStreamClient::kName, "push", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_PLATFORM_VIDEO_STREAM_FRAME_TYPE, "haylen.platform.VideoStream.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<VideoStreamProvider*>(self)->getKnownChains(), VideoStreamClient::kName, "push");
            static_cast<VideoStreamProvider*>(self)->push(VideoStreamClient::Frame::fromC(*frame));
        });
        // clang-format on
    }

    static HaylenResult pushGpuFrameEntry(void* self, const HaylenGpuPlatformFrame* frame, double timestamp, HaylenCallback released, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, VideoStreamClient::kName, "pushGpuFrame", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_GPU_PLATFORM_FRAME_TYPE, "haylen.gpu.PlatformFrame"}}}, [&]() noexcept {
            if (frame != nullptr && frame->header.type == HAYLEN_GPU_PLATFORM_FRAME_TYPE) {
                static_cast<VideoStreamProvider*>(self)->releaseChain(frame->header.next);
            }
            haylen::core::ContractArguments::release(released);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<VideoStreamProvider*>(self)->getKnownChains(), VideoStreamClient::kName, "pushGpuFrame");
            const auto frameValue = haylen::gpu::PlatformFrame::fromC(*frame);
            handed.pass();
            static_cast<VideoStreamProvider*>(self)->pushGpuFrame(frameValue, timestamp, released);
        });
        // clang-format on
    }

    static bool importsGpuFramesEntry(void* self, uint32_t kind, uint32_t format) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<VideoStreamProvider*>(self)->importsGpuFrames(static_cast<haylen::gpu::FrameKind>(kind), static_cast<haylen::gpu::FrameFormat>(format)); });
    }

    [[nodiscard]] static const HaylenPlatformVideoStreamTable& getTable() noexcept {
        static constexpr HaylenPlatformVideoStreamTable table{.push = &VideoStreamProvider::pushEntry, .pushGpuFrame = &VideoStreamProvider::pushGpuFrameEntry, .importsGpuFrames = &VideoStreamProvider::importsGpuFramesEntry};
        return table;
    }
};

} // namespace haylen::platform
