// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9eeb80c32f7d6034e5d51bef363805fd469c71fadbcdd8e08c065fd7e9acb0a6`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/VideoDecoderClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.VideoDecoder`, whose object fills the table of the contract with the functions of the class.
class VideoDecoderProvider {
  public:
    virtual ~VideoDecoderProvider() = default;

    VideoDecoderProvider(const VideoDecoderProvider&) = delete;
    VideoDecoderProvider& operator=(const VideoDecoderProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] VideoDecoderClient getClient() noexcept {
        return VideoDecoderClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual VideoDecoderClient::Info getInfo() noexcept = 0;
    [[nodiscard]] virtual VideoDecoderClient::Frame readFrame() = 0;
    [[nodiscard]] virtual VideoDecoderClient::Audio readAudio(double until) = 0;
    virtual void seek(double seconds) = 0;
    virtual void play(double rate) noexcept = 0;
    virtual void pause() noexcept = 0;
    [[nodiscard]] virtual double getTime() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    VideoDecoderProvider() = default;

  private:
    static void getInfoEntry(void* self, HaylenPlatformVideoDecoderInfo* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = VideoDecoderClient::Info::toC(static_cast<VideoDecoderProvider*>(self)->getInfo()); });
    }

    static HaylenResult readFrameEntry(void* self, HaylenPlatformVideoDecoderFrame* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = VideoDecoderClient::Frame::toC(static_cast<VideoDecoderProvider*>(self)->readFrame()); });
    }

    static HaylenResult readAudioEntry(void* self, double until, HaylenPlatformVideoDecoderAudio* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = VideoDecoderClient::Audio::toC(static_cast<VideoDecoderProvider*>(self)->readAudio(until)); });
    }

    static HaylenResult seekEntry(void* self, double seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<VideoDecoderProvider*>(self)->seek(seconds); });
    }

    static void playEntry(void* self, double rate) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, VideoDecoderClient::kName, "play", {}}, [&]() noexcept { static_cast<VideoDecoderProvider*>(self)->play(rate); });
    }

    static void pauseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, VideoDecoderClient::kName, "pause", {}}, [&]() noexcept { static_cast<VideoDecoderProvider*>(self)->pause(); });
    }

    static double getTimeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, VideoDecoderClient::kName, "getTime", {}}, [&]() noexcept { return static_cast<VideoDecoderProvider*>(self)->getTime(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<VideoDecoderProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformVideoDecoderTable& getTable() noexcept {
        static constexpr HaylenPlatformVideoDecoderTable table{.getInfo = &VideoDecoderProvider::getInfoEntry, .readFrame = &VideoDecoderProvider::readFrameEntry, .readAudio = &VideoDecoderProvider::readAudioEntry, .seek = &VideoDecoderProvider::seekEntry, .play = &VideoDecoderProvider::playEntry, .pause = &VideoDecoderProvider::pauseEntry, .getTime = &VideoDecoderProvider::getTimeEntry, .release = &VideoDecoderProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
