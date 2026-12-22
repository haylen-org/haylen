// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `5a18e6f84845e963d917af9a485bdad5be7ebc5b1af48a3fedd929a2be497f87`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/InputClient.hpp"
#include "haylen/audio/RecordingClient.hpp"
#include "haylen/audio/SinkClient.hpp"
#include "haylen/contract/HaylenContract.h"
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual RecordingClient open(const InputClient::Request& request, SinkClient sink) = 0;

  protected:
    InputProvider() = default;

  private:
    static HaylenResult openEntry(void* self, const HaylenAudioInputRequest* request, HaylenObject sink, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InputClient::kName, "open", {{request == nullptr ? nullptr : &request->header, HAYLEN_AUDIO_INPUT_REQUEST_TYPE, "haylen.audio.Input.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<InputProvider*>(self)->getKnownChains(), InputClient::kName, "open");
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
