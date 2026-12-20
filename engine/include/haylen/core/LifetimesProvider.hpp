// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `15fc3ee557f51f87f204522bc4e5003398c83332fe0e19da76763d433edb9574`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Lifetimes`, whose object fills the table of the contract with the functions of the class.
class LifetimesProvider {
  public:
    virtual ~LifetimesProvider() = default;

    LifetimesProvider(const LifetimesProvider&) = delete;
    LifetimesProvider& operator=(const LifetimesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LifetimesClient getClient() noexcept {
        return LifetimesClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenOwner create(const LifetimesClient::Options& options) = 0;
    virtual void end(HaylenOwner target) noexcept = 0;
    [[nodiscard]] virtual bool isEnded(HaylenOwner target) noexcept = 0;
    [[nodiscard]] virtual HaylenHandle addEndAction(HaylenOwner target, HaylenCallback callback) = 0;
    virtual void removeEndAction(HaylenHandle action) noexcept = 0;

  protected:
    LifetimesProvider() = default;

  private:
    static HaylenResult createEntry(void* self, const HaylenCoreLifetimesOptions* options, HaylenOwner* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, LifetimesClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE, "haylen.core.Lifetimes.Options"}}}, [&] {
            core::ContractChain::requireKnown(options->header.next, static_cast<LifetimesProvider*>(self)->getKnownChains(), LifetimesClient::kName, "create");
            *result = static_cast<LifetimesProvider*>(self)->create(LifetimesClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static void endEntry(void* self, HaylenOwner target) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, LifetimesClient::kName, "end", {}}, [&]() noexcept { static_cast<LifetimesProvider*>(self)->end(target); });
    }

    static bool isEndedEntry(void* self, HaylenOwner target) noexcept {
        return core::ContractGuard::call([&]() noexcept { return static_cast<LifetimesProvider*>(self)->isEnded(target); });
    }

    static HaylenResult addEndActionEntry(void* self, HaylenOwner target, HaylenCallback callback, HaylenHandle* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, LifetimesClient::kName, "addEndAction", {}}, [&] { *result = static_cast<LifetimesProvider*>(self)->addEndAction(target, callback); });
    }

    static void removeEndActionEntry(void* self, HaylenHandle action) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, LifetimesClient::kName, "removeEndAction", {}}, [&]() noexcept { static_cast<LifetimesProvider*>(self)->removeEndAction(action); });
    }

    [[nodiscard]] static const HaylenCoreLifetimesTable& getTable() noexcept {
        static constexpr HaylenCoreLifetimesTable table{.create = &LifetimesProvider::createEntry, .end = &LifetimesProvider::endEntry, .isEnded = &LifetimesProvider::isEndedEntry, .addEndAction = &LifetimesProvider::addEndActionEntry, .removeEndAction = &LifetimesProvider::removeEndActionEntry};
        return table;
    }
};

} // namespace haylen::core
