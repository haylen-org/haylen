// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `cb727fe19293b7dcf881aacd093273dc2d884504cce62efd539febf71f91c292`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/InputClient.hpp"
#include "haylen/audio/RecordingClient.hpp"
#include "haylen/audio/SinkClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Input`, whose object fills the table of the contract with the functions of the class.
class InputProvider {
  public:
    virtual ~InputProvider() = default;

    InputProvider(const InputProvider&) = delete;
    InputProvider& operator=(const InputProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] InputClient getClient() noexcept {
        return InputClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static InputProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<InputProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] InputClient getInner() const noexcept {
        return InputClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual RecordingClient open(const InputClient::Request& request, SinkClient sink) = 0;

  protected:
    InputProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult openEntry(void* self, const HaylenAudioInputRequest* request, HaylenObject sink, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InputClient::kName, "open", {{request == nullptr ? nullptr : &request->header, HAYLEN_AUDIO_INPUT_REQUEST_TYPE, "haylen.audio.Input.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<InputProvider*>(self)->getKnownChains(), InputClient::kName, "open");
            haylen::core::ContractArguments::require(sink, InputClient::kName, "open", "sink");
            *result = static_cast<InputProvider*>(self)->open(InputClient::Request::fromC(*request), SinkClient(sink)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAudioInputTable& getTable() noexcept {
        static constexpr HaylenAudioInputTable table{.open = &InputProvider::openEntry};
        return table;
    }
};

} // namespace haylen::audio
