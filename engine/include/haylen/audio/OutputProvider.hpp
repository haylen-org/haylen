// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `6cb0e8b49b8146e729b5fc6aee73ae18f887fdffeb999620bb52e735e9a1a0bc`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputClient.hpp"
#include "haylen/audio/PlaybackClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Output`, whose object fills the table of the contract with the functions of the class.
class OutputProvider {
  public:
    virtual ~OutputProvider() = default;

    OutputProvider(const OutputProvider&) = delete;
    OutputProvider& operator=(const OutputProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] OutputClient getClient() noexcept {
        return OutputClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static OutputProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<OutputProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual PlaybackClient open(const OutputClient::Request& request, MixClient mix) = 0;
    [[nodiscard]] virtual std::uint32_t getRouteChannels() noexcept = 0;
    [[nodiscard]] virtual std::uint32_t getRouteChanges() noexcept = 0;

  protected:
    OutputProvider() = default;

  private:
    static HaylenResult openEntry(void* self, const HaylenAudioOutputRequest* request, HaylenObject mix, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, OutputClient::kName, "open", {{request == nullptr ? nullptr : &request->header, HAYLEN_AUDIO_OUTPUT_REQUEST_TYPE, "haylen.audio.Output.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<OutputProvider*>(self)->getKnownChains(), OutputClient::kName, "open");
            *result = static_cast<OutputProvider*>(self)->open(OutputClient::Request::fromC(*request), MixClient(mix)).getObject();
        });
        // clang-format on
    }

    static uint32_t getRouteChannelsEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<OutputProvider*>(self)->getRouteChannels(); });
    }

    static uint32_t getRouteChangesEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<OutputProvider*>(self)->getRouteChanges(); });
    }

    [[nodiscard]] static const HaylenAudioOutputTable& getTable() noexcept {
        static constexpr HaylenAudioOutputTable table{.open = &OutputProvider::openEntry, .getRouteChannels = &OutputProvider::getRouteChannelsEntry, .getRouteChanges = &OutputProvider::getRouteChangesEntry};
        return table;
    }
};

} // namespace haylen::audio
