// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `7bfe0db1df7d34e8ff7b0150aac3b1be361351cbc36c4178ee37d248f469f391`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/RecognizerClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Recognizer`, whose object fills the table of the contract with the functions of the class.
class RecognizerProvider {
  public:
    virtual ~RecognizerProvider() = default;

    RecognizerProvider(const RecognizerProvider&) = delete;
    RecognizerProvider& operator=(const RecognizerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] RecognizerClient getClient() noexcept {
        return RecognizerClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void update(const RecognizerClient::Frame& frame) = 0;
    virtual void cancel() = 0;

  protected:
    RecognizerProvider() = default;

  private:
    static HaylenResult updateEntry(void* self, const HaylenInputRecognizerFrame* frame, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, RecognizerClient::kName, "update", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_INPUT_RECOGNIZER_FRAME_TYPE, "haylen.input.Recognizer.Frame"}}}, [&] {
            core::ContractChain::requireKnown(frame->header.next, static_cast<RecognizerProvider*>(self)->getKnownChains(), RecognizerClient::kName, "update");
            static_cast<RecognizerProvider*>(self)->update(RecognizerClient::Frame::fromC(*frame));
        });
        // clang-format on
    }

    static HaylenResult cancelEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, RecognizerClient::kName, "cancel", {}}, [&] { static_cast<RecognizerProvider*>(self)->cancel(); });
    }

    [[nodiscard]] static const HaylenInputRecognizerTable& getTable() noexcept {
        static constexpr HaylenInputRecognizerTable table{.update = &RecognizerProvider::updateEntry, .cancel = &RecognizerProvider::cancelEntry};
        return table;
    }
};

} // namespace haylen::input
