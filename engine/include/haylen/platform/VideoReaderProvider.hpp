// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `eed172fee8e42749bd984fd4f0b6baa7ed00e7e5973e04b3877dfb4ec2db442f`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/VideoReaderClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.VideoReader`, whose object fills the table of the contract with the functions of the class.
class VideoReaderProvider {
  public:
    virtual ~VideoReaderProvider() = default;

    VideoReaderProvider(const VideoReaderProvider&) = delete;
    VideoReaderProvider& operator=(const VideoReaderProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] VideoReaderClient getClient() noexcept {
        return VideoReaderClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static VideoReaderProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<VideoReaderProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual VideoReaderClient::Info getInfo() noexcept = 0;
    [[nodiscard]] virtual VideoReaderClient::Frame readFrame() = 0;
    [[nodiscard]] virtual VideoReaderClient::Audio readAudio(double until) = 0;
    virtual void seek(double seconds) = 0;
    virtual void play(double /*rate*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The reader has a clock of its own and no \"play\", so it never plays.");
    }
    virtual void pause() {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The reader has a clock of its own and no \"pause\", so it never pauses.");
    }
    [[nodiscard]] virtual double getTime() {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The reader has a clock of its own and no \"getTime\", so nothing tells its time.");
    }
    virtual void release() noexcept = 0;

  protected:
    VideoReaderProvider() = default;

  private:
    static void getInfoEntry(void* self, HaylenPlatformVideoReaderInfo* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = VideoReaderClient::Info::toC(static_cast<VideoReaderProvider*>(self)->getInfo()); });
    }

    static HaylenResult readFrameEntry(void* self, HaylenPlatformVideoReaderFrame* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = VideoReaderClient::Frame::toC(static_cast<VideoReaderProvider*>(self)->readFrame()); });
    }

    static HaylenResult readAudioEntry(void* self, double until, HaylenPlatformVideoReaderAudio* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = VideoReaderClient::Audio::toC(static_cast<VideoReaderProvider*>(self)->readAudio(until)); });
    }

    static HaylenResult seekEntry(void* self, double seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<VideoReaderProvider*>(self)->seek(seconds); });
    }

    static HaylenResult playEntry(void* self, double rate, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideoReaderClient::kName, "play", {}}, [&] { static_cast<VideoReaderProvider*>(self)->play(rate); });
    }

    static HaylenResult pauseEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideoReaderClient::kName, "pause", {}}, [&] { static_cast<VideoReaderProvider*>(self)->pause(); });
    }

    static HaylenResult getTimeEntry(void* self, double* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideoReaderClient::kName, "getTime", {}}, [&] { *result = static_cast<VideoReaderProvider*>(self)->getTime(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<VideoReaderProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformVideoReaderTable& getTable() noexcept {
        static constexpr HaylenPlatformVideoReaderTable table{.getInfo = &VideoReaderProvider::getInfoEntry, .readFrame = &VideoReaderProvider::readFrameEntry, .readAudio = &VideoReaderProvider::readAudioEntry, .seek = &VideoReaderProvider::seekEntry, .play = &VideoReaderProvider::playEntry, .pause = &VideoReaderProvider::pauseEntry, .getTime = &VideoReaderProvider::getTimeEntry, .release = &VideoReaderProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
