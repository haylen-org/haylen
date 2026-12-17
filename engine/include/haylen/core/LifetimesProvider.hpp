// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `934d79279f77b05d17165773202fa43d0f060b5e0194f5ae18e36b2958913490`.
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
    virtual void onEnd(HaylenOwner target, HaylenCallback callback) = 0;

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

    static HaylenResult onEndEntry(void* self, HaylenOwner target, HaylenCallback callback, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, LifetimesClient::kName, "onEnd", {}}, [&] { static_cast<LifetimesProvider*>(self)->onEnd(target, callback); });
    }

    [[nodiscard]] static const HaylenCoreLifetimesTable& getTable() noexcept {
        static constexpr HaylenCoreLifetimesTable table{.create = &LifetimesProvider::createEntry, .end = &LifetimesProvider::endEntry, .isEnded = &LifetimesProvider::isEndedEntry, .onEnd = &LifetimesProvider::onEndEntry};
        return table;
    }
};

} // namespace haylen::core
