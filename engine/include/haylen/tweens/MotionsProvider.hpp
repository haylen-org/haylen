// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `c2cc470693f3f724da8caedf2621dd46b1e0dccb21909ef45aaf54c41559f92a`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/tweens/MotionFactoryClient.hpp"
#include "haylen/tweens/MotionsClient.hpp"

namespace haylen::tweens {

// The base of an implementation of `haylen.tweens.Motions`, whose object fills the table of the contract with the functions of the class.
class MotionsProvider {
  public:
    virtual ~MotionsProvider() = default;

    MotionsProvider(const MotionsProvider&) = delete;
    MotionsProvider& operator=(const MotionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MotionsClient getClient() noexcept {
        return MotionsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MotionsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MotionsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, MotionFactoryClient factory, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle factory) = 0;

  protected:
    MotionsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject factory, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MotionsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<MotionFactoryClient>(factory, MotionsClient::kName, "add", "factory");
            haylen::core::ContractArguments::requireOwner(owner, MotionsClient::kName, "add", "owner");
            *result = static_cast<MotionsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), MotionFactoryClient(factory), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle factory, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MotionsClient::kName, "remove", {}}, [&] { static_cast<MotionsProvider*>(self)->remove(factory); });
    }

    [[nodiscard]] static const HaylenTweensMotionsTable& getTable() noexcept {
        static constexpr HaylenTweensMotionsTable table{.add = &MotionsProvider::addEntry, .remove = &MotionsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::tweens
