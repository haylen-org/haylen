// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `8577b54b8ae7e27ba6d58f6a5c6cf8021044a3683b76160ce70d6d6527c64ffc`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/localization/PluralRuleClient.hpp"

namespace haylen::localization {

// The base of an implementation of `haylen.localization.PluralRule`, whose object fills the table of the contract with the functions of the class.
class PluralRuleProvider {
  public:
    virtual ~PluralRuleProvider() = default;

    PluralRuleProvider(const PluralRuleProvider&) = delete;
    PluralRuleProvider& operator=(const PluralRuleProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PluralRuleClient getClient() noexcept {
        return PluralRuleClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PluralRuleProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PluralRuleProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual PluralRuleClient::Category select(double count) = 0;
    [[nodiscard]] virtual PluralRuleClient::Category selectOrdinal(double count) = 0;

  protected:
    PluralRuleProvider() = default;

  private:
    static HaylenResult selectEntry(void* self, double count, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PluralRuleClient::kName, "select", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<PluralRuleProvider*>(self)->select(count)); });
    }

    static HaylenResult selectOrdinalEntry(void* self, double count, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PluralRuleClient::kName, "selectOrdinal", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<PluralRuleProvider*>(self)->selectOrdinal(count)); });
    }

    [[nodiscard]] static const HaylenLocalizationPluralRuleTable& getTable() noexcept {
        static constexpr HaylenLocalizationPluralRuleTable table{.select = &PluralRuleProvider::selectEntry, .selectOrdinal = &PluralRuleProvider::selectOrdinalEntry};
        return table;
    }
};

} // namespace haylen::localization
