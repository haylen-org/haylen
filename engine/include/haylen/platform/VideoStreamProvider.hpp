// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `5414d3891d95cf6af59b485b2d445e166340b3c1d8440c1767a641abdda45b01`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void push(const VideoStreamClient::Frame& frame) = 0;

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

    [[nodiscard]] static const HaylenPlatformVideoStreamTable& getTable() noexcept {
        static constexpr HaylenPlatformVideoStreamTable table{.push = &VideoStreamProvider::pushEntry};
        return table;
    }
};

} // namespace haylen::platform
