// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `aad6bfa16f7eb7c861dc46d7a6ab2ba08935205e09436d5dbd72c02d60c8c6d2`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LifetimesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LifetimesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] LifetimesClient getInner() const noexcept {
        return LifetimesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenOwner create(const LifetimesClient::Options& options) = 0;
    virtual void end(HaylenOwner target) noexcept = 0;
    virtual void retire(HaylenOwner target) noexcept = 0;
    virtual void cancelRetirement(HaylenOwner target) noexcept = 0;
    [[nodiscard]] virtual bool isEnded(HaylenOwner target) noexcept = 0;
    [[nodiscard]] virtual bool isRetiring(HaylenOwner target) noexcept = 0;
    virtual HaylenHandle addEndAction(HaylenOwner target, HaylenCallback callback) = 0;
    virtual void removeEndAction(HaylenHandle action) noexcept = 0;

  protected:
    LifetimesProvider() = default;

  private:
    HaylenObject inner{};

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

    static void retireEntry(void* self, HaylenOwner target) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, LifetimesClient::kName, "retire", {}}, [&]() noexcept { static_cast<LifetimesProvider*>(self)->retire(target); });
    }

    static void cancelRetirementEntry(void* self, HaylenOwner target) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, LifetimesClient::kName, "cancelRetirement", {}}, [&]() noexcept { static_cast<LifetimesProvider*>(self)->cancelRetirement(target); });
    }

    static bool isEndedEntry(void* self, HaylenOwner target) noexcept {
        return core::ContractGuard::call([&]() noexcept { return static_cast<LifetimesProvider*>(self)->isEnded(target); });
    }

    static bool isRetiringEntry(void* self, HaylenOwner target) noexcept {
        return core::ContractGuard::call([&]() noexcept { return static_cast<LifetimesProvider*>(self)->isRetiring(target); });
    }

    static HaylenResult addEndActionEntry(void* self, HaylenOwner target, HaylenCallback callback, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, LifetimesClient::kName, "addEndAction", {}}, [&]() noexcept {
            core::ContractArguments::release(callback);
        }, [&](auto& handed) {
            core::ContractArguments::requireOwner(target, LifetimesClient::kName, "addEndAction", "target");
            handed.pass();
            *result = static_cast<LifetimesProvider*>(self)->addEndAction(target, callback);
        });
        // clang-format on
    }

    static void removeEndActionEntry(void* self, HaylenHandle action) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, LifetimesClient::kName, "removeEndAction", {}}, [&]() noexcept { static_cast<LifetimesProvider*>(self)->removeEndAction(action); });
    }

    [[nodiscard]] static const HaylenCoreLifetimesTable& getTable() noexcept {
        static constexpr HaylenCoreLifetimesTable table{.create = &LifetimesProvider::createEntry, .end = &LifetimesProvider::endEntry, .retire = &LifetimesProvider::retireEntry, .cancelRetirement = &LifetimesProvider::cancelRetirementEntry, .isEnded = &LifetimesProvider::isEndedEntry, .isRetiring = &LifetimesProvider::isRetiringEntry, .addEndAction = &LifetimesProvider::addEndActionEntry, .removeEndAction = &LifetimesProvider::removeEndActionEntry};
        return table;
    }
};

} // namespace haylen::core
