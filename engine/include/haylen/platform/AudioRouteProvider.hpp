// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `725913f9579cbdc237997ae3e123f33dc780d59a85556893ce12cf41a7713b09`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/AudioRouteClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.AudioRoute`, whose object fills the table of the contract with the functions of the class.
class AudioRouteProvider {
  public:
    virtual ~AudioRouteProvider() = default;

    AudioRouteProvider(const AudioRouteProvider&) = delete;
    AudioRouteProvider& operator=(const AudioRouteProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AudioRouteClient getClient() noexcept {
        return AudioRouteClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AudioRouteProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AudioRouteProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] AudioRouteClient getInner() const noexcept {
        return AudioRouteClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t getChannels() noexcept = 0;
    virtual void request(std::uint32_t channels) = 0;
    [[nodiscard]] virtual std::uint32_t getChanges() noexcept = 0;
    [[nodiscard]] virtual AudioRouteClient::Headphones getHeadphones() noexcept = 0;

  protected:
    AudioRouteProvider() = default;

  private:
    HaylenObject inner{};

    static uint32_t getChannelsEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<AudioRouteProvider*>(self)->getChannels(); });
    }

    static HaylenResult requestEntry(void* self, uint32_t channels, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<AudioRouteProvider*>(self)->request(channels); });
    }

    static uint32_t getChangesEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<AudioRouteProvider*>(self)->getChanges(); });
    }

    static uint32_t getHeadphonesEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, AudioRouteClient::kName, "getHeadphones", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<AudioRouteProvider*>(self)->getHeadphones()); });
    }

    [[nodiscard]] static const HaylenPlatformAudioRouteTable& getTable() noexcept {
        static constexpr HaylenPlatformAudioRouteTable table{.getChannels = &AudioRouteProvider::getChannelsEntry, .request = &AudioRouteProvider::requestEntry, .getChanges = &AudioRouteProvider::getChangesEntry, .getHeadphones = &AudioRouteProvider::getHeadphonesEntry};
        return table;
    }
};

} // namespace haylen::platform
