// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `ddffa4c7e01c4fa8282c3eeacfdef76671002e4a3282910984d232d775bc5ae3`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/ai/UtilitySelectorsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ai {

// The base of an implementation of `haylen.ai.UtilitySelectors`, whose object fills the table of the contract with the functions of the class.
class UtilitySelectorsProvider {
  public:
    virtual ~UtilitySelectorsProvider() = default;

    UtilitySelectorsProvider(const UtilitySelectorsProvider&) = delete;
    UtilitySelectorsProvider& operator=(const UtilitySelectorsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] UtilitySelectorsClient getClient() noexcept {
        return UtilitySelectorsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static UtilitySelectorsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<UtilitySelectorsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] UtilitySelectorsClient getInner() const noexcept {
        return UtilitySelectorsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const UtilitySelectorsClient::Options& options) = 0;
    virtual void release(HaylenHandle selector) = 0;
    [[nodiscard]] virtual std::uint32_t addOption(HaylenHandle selector, std::string_view name, float weight) = 0;
    [[nodiscard]] virtual std::uint32_t addConsideration(HaylenHandle selector, std::uint32_t option, const UtilitySelectorsClient::Consideration& consideration) = 0;
    virtual void setInput(HaylenHandle selector, std::uint32_t option, std::uint32_t consideration, float value) = 0;
    [[nodiscard]] virtual float score(HaylenHandle selector, std::uint32_t option) = 0;
    [[nodiscard]] virtual UtilitySelectorsClient::Choice choose(HaylenHandle selector) = 0;

  protected:
    UtilitySelectorsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAiUtilitySelectorsOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UtilitySelectorsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_AI_UTILITY_SELECTORS_OPTIONS_TYPE, "haylen.ai.UtilitySelectors.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<UtilitySelectorsProvider*>(self)->getKnownChains(), UtilitySelectorsClient::kName, "create");
            *result = static_cast<UtilitySelectorsProvider*>(self)->create(owner, UtilitySelectorsClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle selector, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UtilitySelectorsClient::kName, "release", {}}, [&] { static_cast<UtilitySelectorsProvider*>(self)->release(selector); });
    }

    static HaylenResult addOptionEntry(void* self, HaylenHandle selector, HaylenString name, float weight, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UtilitySelectorsClient::kName, "addOption", {}}, [&] { *result = static_cast<UtilitySelectorsProvider*>(self)->addOption(selector, haylen::core::ContractValues::fromC(name), weight); });
    }

    static HaylenResult addConsiderationEntry(void* self, HaylenHandle selector, uint32_t option, const HaylenAiUtilitySelectorsConsideration* consideration, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UtilitySelectorsClient::kName, "addConsideration", {{consideration == nullptr ? nullptr : &consideration->header, HAYLEN_AI_UTILITY_SELECTORS_CONSIDERATION_TYPE, "haylen.ai.UtilitySelectors.Consideration"}}}, [&] {
            haylen::core::ContractChain::requireKnown(consideration->header.next, static_cast<UtilitySelectorsProvider*>(self)->getKnownChains(), UtilitySelectorsClient::kName, "addConsideration");
            *result = static_cast<UtilitySelectorsProvider*>(self)->addConsideration(selector, option, UtilitySelectorsClient::Consideration::fromC(*consideration));
        });
        // clang-format on
    }

    static HaylenResult setInputEntry(void* self, HaylenHandle selector, uint32_t option, uint32_t consideration, float value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UtilitySelectorsClient::kName, "setInput", {}}, [&] { static_cast<UtilitySelectorsProvider*>(self)->setInput(selector, option, consideration, value); });
    }

    static HaylenResult scoreEntry(void* self, HaylenHandle selector, uint32_t option, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UtilitySelectorsClient::kName, "score", {}}, [&] { *result = static_cast<UtilitySelectorsProvider*>(self)->score(selector, option); });
    }

    static HaylenResult chooseEntry(void* self, HaylenHandle selector, HaylenAiUtilitySelectorsChoice* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UtilitySelectorsClient::kName, "choose", {}}, [&] { *result = UtilitySelectorsClient::Choice::toC(static_cast<UtilitySelectorsProvider*>(self)->choose(selector)); });
    }

    [[nodiscard]] static const HaylenAiUtilitySelectorsTable& getTable() noexcept {
        static constexpr HaylenAiUtilitySelectorsTable table{.create = &UtilitySelectorsProvider::createEntry, .release = &UtilitySelectorsProvider::releaseEntry, .addOption = &UtilitySelectorsProvider::addOptionEntry, .addConsideration = &UtilitySelectorsProvider::addConsiderationEntry, .setInput = &UtilitySelectorsProvider::setInputEntry, .score = &UtilitySelectorsProvider::scoreEntry, .choose = &UtilitySelectorsProvider::chooseEntry};
        return table;
    }
};

} // namespace haylen::ai
