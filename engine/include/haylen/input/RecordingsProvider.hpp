// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `fcd32c1065a7d54e018fc381621065a54c2da7a41cacda18fc2ec238e422b274`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/RecordingsClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Recordings`, whose object fills the table of the contract with the functions of the class.
class RecordingsProvider {
  public:
    virtual ~RecordingsProvider() = default;

    RecordingsProvider(const RecordingsProvider&) = delete;
    RecordingsProvider& operator=(const RecordingsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] RecordingsClient getClient() noexcept {
        return RecordingsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static RecordingsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<RecordingsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] RecordingsClient getInner() const noexcept {
        return RecordingsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const RecordingsClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenHandle decode(std::span<const std::byte> bytes, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle recording) = 0;
    [[nodiscard]] virtual RecordingsClient::Description describe(HaylenHandle recording) = 0;
    virtual void getButtons(HaylenHandle recording, HaylenSink buttons) = 0;
    virtual void write(HaylenHandle recording, std::uint32_t player, std::uint32_t buttons) = 0;
    virtual void advance(HaylenHandle recording, const RecordingsClient::Step& step) = 0;
    [[nodiscard]] virtual std::span<const std::byte> encode(HaylenHandle recording) = 0;

  protected:
    RecordingsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenInputRecordingsOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecordingsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_INPUT_RECORDINGS_OPTIONS_TYPE, "haylen.input.Recordings.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<RecordingsProvider*>(self)->getKnownChains(), RecordingsClient::kName, "create");
            *result = static_cast<RecordingsProvider*>(self)->create(owner, RecordingsClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult decodeEntry(void* self, HaylenBytes bytes, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecordingsClient::kName, "decode", {}}, [&] { *result = static_cast<RecordingsProvider*>(self)->decode(haylen::core::ContractValues::fromC(bytes), owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle recording, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecordingsClient::kName, "release", {}}, [&] { static_cast<RecordingsProvider*>(self)->release(recording); });
    }

    static HaylenResult describeEntry(void* self, HaylenHandle recording, HaylenInputRecordingsDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecordingsClient::kName, "describe", {}}, [&] { *result = RecordingsClient::Description::toC(static_cast<RecordingsProvider*>(self)->describe(recording)); });
    }

    static HaylenResult getButtonsEntry(void* self, HaylenHandle recording, HaylenSink buttons, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecordingsClient::kName, "getButtons", {}}, [&] { static_cast<RecordingsProvider*>(self)->getButtons(recording, buttons); });
    }

    static HaylenResult writeEntry(void* self, HaylenHandle recording, uint32_t player, uint32_t buttons, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecordingsClient::kName, "write", {}}, [&] { static_cast<RecordingsProvider*>(self)->write(recording, player, buttons); });
    }

    static HaylenResult advanceEntry(void* self, HaylenHandle recording, const HaylenInputRecordingsStep* step, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecordingsClient::kName, "advance", {{step == nullptr ? nullptr : &step->header, HAYLEN_INPUT_RECORDINGS_STEP_TYPE, "haylen.input.Recordings.Step"}}}, [&] {
            haylen::core::ContractChain::requireKnown(step->header.next, static_cast<RecordingsProvider*>(self)->getKnownChains(), RecordingsClient::kName, "advance");
            static_cast<RecordingsProvider*>(self)->advance(recording, RecordingsClient::Step::fromC(*step));
        });
        // clang-format on
    }

    static HaylenResult encodeEntry(void* self, HaylenHandle recording, HaylenBytes* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RecordingsClient::kName, "encode", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<RecordingsProvider*>(self)->encode(recording)); });
    }

    [[nodiscard]] static const HaylenInputRecordingsTable& getTable() noexcept {
        static constexpr HaylenInputRecordingsTable table{.create = &RecordingsProvider::createEntry, .decode = &RecordingsProvider::decodeEntry, .release = &RecordingsProvider::releaseEntry, .describe = &RecordingsProvider::describeEntry, .getButtons = &RecordingsProvider::getButtonsEntry, .write = &RecordingsProvider::writeEntry, .advance = &RecordingsProvider::advanceEntry, .encode = &RecordingsProvider::encodeEntry};
        return table;
    }
};

} // namespace haylen::input
