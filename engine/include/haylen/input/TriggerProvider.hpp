// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `15cf9c544fe4d3b6ceeeda1f76deddd5a0f25c99af763ff73322fa393a58b524`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/TriggerClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Trigger`, whose object fills the table of the contract with the functions of the class.
class TriggerProvider {
  public:
    virtual ~TriggerProvider() = default;

    TriggerProvider(const TriggerProvider&) = delete;
    TriggerProvider& operator=(const TriggerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TriggerClient getClient() noexcept {
        return TriggerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TriggerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TriggerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual TriggerClient::Press press(const TriggerClient::Frame& frame) = 0;

  protected:
    TriggerProvider() = default;

  private:
    static HaylenResult pressEntry(void* self, const HaylenInputTriggerFrame* frame, HaylenInputTriggerPress* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TriggerClient::kName, "press", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_INPUT_TRIGGER_FRAME_TYPE, "haylen.input.Trigger.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<TriggerProvider*>(self)->getKnownChains(), TriggerClient::kName, "press");
            *result = TriggerClient::Press::toC(static_cast<TriggerProvider*>(self)->press(TriggerClient::Frame::fromC(*frame)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenInputTriggerTable& getTable() noexcept {
        static constexpr HaylenInputTriggerTable table{.press = &TriggerProvider::pressEntry};
        return table;
    }
};

} // namespace haylen::input
