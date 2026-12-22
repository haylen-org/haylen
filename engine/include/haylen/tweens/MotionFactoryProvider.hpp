// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `988e0d9965db4b5a870f4f9f69bef02e698f95ba7db49c65b9ce66e901d3c987`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/tweens/MotionClient.hpp"
#include "haylen/tweens/MotionFactoryClient.hpp"

namespace haylen::tweens {

// The base of an implementation of `haylen.tweens.MotionFactory`, whose object fills the table of the contract with the functions of the class.
class MotionFactoryProvider {
  public:
    virtual ~MotionFactoryProvider() = default;

    MotionFactoryProvider(const MotionFactoryProvider&) = delete;
    MotionFactoryProvider& operator=(const MotionFactoryProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MotionFactoryClient getClient() noexcept {
        return MotionFactoryClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MotionFactoryProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MotionFactoryProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual MotionClient make(const haylen::core::Variant& parameters) = 0;

  protected:
    MotionFactoryProvider() = default;

  private:
    static HaylenResult makeEntry(void* self, HaylenVariant parameters, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MotionFactoryClient::kName, "make", {}}, [&] { *result = static_cast<MotionFactoryProvider*>(self)->make(haylen::core::ContractValues::fromC(parameters)).getObject(); });
    }

    [[nodiscard]] static const HaylenTweensMotionFactoryTable& getTable() noexcept {
        static constexpr HaylenTweensMotionFactoryTable table{.make = &MotionFactoryProvider::makeEntry};
        return table;
    }
};

} // namespace haylen::tweens
