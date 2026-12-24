// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `c38fb38932b97470bc1078dc6b1488483717ba8eae6b7f6ac5297934b2e6eab1`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/text/EffectParametersClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.EffectParameters`, whose object fills the table of the contract with the functions of the class.
class EffectParametersProvider {
  public:
    virtual ~EffectParametersProvider() = default;

    EffectParametersProvider(const EffectParametersProvider&) = delete;
    EffectParametersProvider& operator=(const EffectParametersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EffectParametersClient getClient() noexcept {
        return EffectParametersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EffectParametersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EffectParametersProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool has(std::string_view key) noexcept = 0;
    [[nodiscard]] virtual std::string_view getText(std::string_view key) noexcept = 0;
    [[nodiscard]] virtual float getNumber(std::string_view key, float byDefault) = 0;
    [[nodiscard]] virtual haylen::math::Color getColor(std::string_view key, haylen::math::Color byDefault) = 0;

  protected:
    EffectParametersProvider() = default;

  private:
    static bool hasEntry(void* self, HaylenString key) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, EffectParametersClient::kName, "has", {}}, [&]() noexcept { return static_cast<EffectParametersProvider*>(self)->has(haylen::core::ContractValues::fromC(key)); });
    }

    static HaylenString getTextEntry(void* self, HaylenString key) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, EffectParametersClient::kName, "getText", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<EffectParametersProvider*>(self)->getText(haylen::core::ContractValues::fromC(key))); });
    }

    static HaylenResult getNumberEntry(void* self, HaylenString key, float byDefault, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectParametersClient::kName, "getNumber", {}}, [&] { *result = static_cast<EffectParametersProvider*>(self)->getNumber(haylen::core::ContractValues::fromC(key), byDefault); });
    }

    static HaylenResult getColorEntry(void* self, HaylenString key, HaylenColor byDefault, HaylenColor* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectParametersClient::kName, "getColor", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<EffectParametersProvider*>(self)->getColor(haylen::core::ContractValues::fromC(key), haylen::core::ContractValues::fromC(byDefault))); });
    }

    [[nodiscard]] static const HaylenTextEffectParametersTable& getTable() noexcept {
        static constexpr HaylenTextEffectParametersTable table{.has = &EffectParametersProvider::hasEntry, .getText = &EffectParametersProvider::getTextEntry, .getNumber = &EffectParametersProvider::getNumberEntry, .getColor = &EffectParametersProvider::getColorEntry};
        return table;
    }
};

} // namespace haylen::text
