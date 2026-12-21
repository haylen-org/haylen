// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `52b8d7857e705c83cf79aef13e93ac8bd9f7a0120288fadea00659a57058160d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/ai/PerceptionsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::ai {

// The base of an implementation of `haylen.ai.Perceptions`, whose object fills the table of the contract with the functions of the class.
class PerceptionsProvider {
  public:
    virtual ~PerceptionsProvider() = default;

    PerceptionsProvider(const PerceptionsProvider&) = delete;
    PerceptionsProvider& operator=(const PerceptionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PerceptionsClient getClient() noexcept {
        return PerceptionsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PerceptionsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PerceptionsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const PerceptionsClient::Options& options) = 0;
    virtual void release(HaylenHandle perception) = 0;
    virtual void report(HaylenHandle perception, const PerceptionsClient::Stimulus& stimulus) = 0;
    virtual void update(HaylenHandle perception, float seconds, HaylenSink events) = 0;
    virtual void getRecords(HaylenHandle perception, HaylenSink records) = 0;
    [[nodiscard]] virtual bool forget(HaylenHandle perception, std::uint64_t target) = 0;

  protected:
    PerceptionsProvider() = default;

  private:
    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAiPerceptionsOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PerceptionsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_AI_PERCEPTIONS_OPTIONS_TYPE, "haylen.ai.Perceptions.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<PerceptionsProvider*>(self)->getKnownChains(), PerceptionsClient::kName, "create");
            *result = static_cast<PerceptionsProvider*>(self)->create(owner, PerceptionsClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle perception, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PerceptionsClient::kName, "release", {}}, [&] { static_cast<PerceptionsProvider*>(self)->release(perception); });
    }

    static HaylenResult reportEntry(void* self, HaylenHandle perception, const HaylenAiPerceptionsStimulus* stimulus, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PerceptionsClient::kName, "report", {{stimulus == nullptr ? nullptr : &stimulus->header, HAYLEN_AI_PERCEPTIONS_STIMULUS_TYPE, "haylen.ai.Perceptions.Stimulus"}}}, [&] {
            haylen::core::ContractChain::requireKnown(stimulus->header.next, static_cast<PerceptionsProvider*>(self)->getKnownChains(), PerceptionsClient::kName, "report");
            static_cast<PerceptionsProvider*>(self)->report(perception, PerceptionsClient::Stimulus::fromC(*stimulus));
        });
        // clang-format on
    }

    static HaylenResult updateEntry(void* self, HaylenHandle perception, float seconds, HaylenSink events, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PerceptionsClient::kName, "update", {}}, [&] { static_cast<PerceptionsProvider*>(self)->update(perception, seconds, events); });
    }

    static HaylenResult getRecordsEntry(void* self, HaylenHandle perception, HaylenSink records, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PerceptionsClient::kName, "getRecords", {}}, [&] { static_cast<PerceptionsProvider*>(self)->getRecords(perception, records); });
    }

    static HaylenResult forgetEntry(void* self, HaylenHandle perception, uint64_t target, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PerceptionsClient::kName, "forget", {}}, [&] { *result = static_cast<PerceptionsProvider*>(self)->forget(perception, target); });
    }

    [[nodiscard]] static const HaylenAiPerceptionsTable& getTable() noexcept {
        static constexpr HaylenAiPerceptionsTable table{.create = &PerceptionsProvider::createEntry, .release = &PerceptionsProvider::releaseEntry, .report = &PerceptionsProvider::reportEntry, .update = &PerceptionsProvider::updateEntry, .getRecords = &PerceptionsProvider::getRecordsEntry, .forget = &PerceptionsProvider::forgetEntry};
        return table;
    }
};

} // namespace haylen::ai
