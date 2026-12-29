// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `a48b88b971e0f75ecdc4de67599cd065cdd0325a5b9eaf2fb251bf40fd9ca8c4`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/VideosClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.Videos`, whose object fills the table of the contract with the functions of the class.
class VideosProvider {
  public:
    virtual ~VideosProvider() = default;

    VideosProvider(const VideosProvider&) = delete;
    VideosProvider& operator=(const VideosProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] VideosClient getClient() noexcept {
        return VideosClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static VideosProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<VideosProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] VideosClient getInner() const noexcept {
        return VideosClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual HaylenHandle open(std::string_view path, const VideosClient::Options& options, HaylenCallback listener, HaylenOwner owner) = 0;
    virtual void play(HaylenHandle video) = 0;
    virtual void pause(HaylenHandle video) = 0;
    virtual void setTime(HaylenHandle video, double seconds) = 0;
    virtual void follow(HaylenHandle video, double seconds) = 0;
    virtual void setPlayback(HaylenHandle video, const VideosClient::Playback& playback) = 0;
    [[nodiscard]] virtual VideosClient::State getState(HaylenHandle video) = 0;
    [[nodiscard]] virtual HaylenHandle getTexture(HaylenHandle video, HaylenOwner owner) = 0;
    virtual void close(HaylenHandle video) = 0;

  protected:
    VideosProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult openEntry(void* self, HaylenString path, const HaylenGraphicsVideosOptions* options, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideosClient::kName, "open", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS_VIDEOS_OPTIONS_TYPE, "haylen.graphics.Videos.Options"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_GRAPHICS_VIDEOS_OPTIONS_TYPE) {
                static_cast<VideosProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(listener);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<VideosProvider*>(self)->getKnownChains(), VideosClient::kName, "open");
            const auto optionsValue = VideosClient::Options::fromC(*options);
            handed.pass();
            *result = static_cast<VideosProvider*>(self)->open(haylen::core::ContractValues::fromC(path), optionsValue, listener, owner);
        });
        // clang-format on
    }

    static HaylenResult playEntry(void* self, HaylenHandle video, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideosClient::kName, "play", {}}, [&] { static_cast<VideosProvider*>(self)->play(video); });
    }

    static HaylenResult pauseEntry(void* self, HaylenHandle video, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideosClient::kName, "pause", {}}, [&] { static_cast<VideosProvider*>(self)->pause(video); });
    }

    static HaylenResult setTimeEntry(void* self, HaylenHandle video, double seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideosClient::kName, "setTime", {}}, [&] { static_cast<VideosProvider*>(self)->setTime(video, seconds); });
    }

    static HaylenResult followEntry(void* self, HaylenHandle video, double seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideosClient::kName, "follow", {}}, [&] { static_cast<VideosProvider*>(self)->follow(video, seconds); });
    }

    static HaylenResult setPlaybackEntry(void* self, HaylenHandle video, const HaylenGraphicsVideosPlayback* playback, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideosClient::kName, "setPlayback", {{playback == nullptr ? nullptr : &playback->header, HAYLEN_GRAPHICS_VIDEOS_PLAYBACK_TYPE, "haylen.graphics.Videos.Playback"}}}, [&] {
            haylen::core::ContractChain::requireKnown(playback->header.next, static_cast<VideosProvider*>(self)->getKnownChains(), VideosClient::kName, "setPlayback");
            static_cast<VideosProvider*>(self)->setPlayback(video, VideosClient::Playback::fromC(*playback));
        });
        // clang-format on
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle video, HaylenGraphicsVideosState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideosClient::kName, "getState", {}}, [&] { *result = VideosClient::State::toC(static_cast<VideosProvider*>(self)->getState(video)); });
    }

    static HaylenResult getTextureEntry(void* self, HaylenHandle video, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideosClient::kName, "getTexture", {}}, [&] { *result = static_cast<VideosProvider*>(self)->getTexture(video, owner); });
    }

    static HaylenResult closeEntry(void* self, HaylenHandle video, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideosClient::kName, "close", {}}, [&] { static_cast<VideosProvider*>(self)->close(video); });
    }

    [[nodiscard]] static const HaylenGraphicsVideosTable& getTable() noexcept {
        static constexpr HaylenGraphicsVideosTable table{.open = &VideosProvider::openEntry, .play = &VideosProvider::playEntry, .pause = &VideosProvider::pauseEntry, .setTime = &VideosProvider::setTimeEntry, .follow = &VideosProvider::followEntry, .setPlayback = &VideosProvider::setPlaybackEntry, .getState = &VideosProvider::getStateEntry, .getTexture = &VideosProvider::getTextureEntry, .close = &VideosProvider::closeEntry};
        return table;
    }
};

} // namespace haylen::graphics
