// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `61659b855a519d4c839707c59393e4d6f9b635e6a3351028d54b5b9f2efc6175`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ApplicationClient.hpp"
#include "haylen/core/ApplicationsClient.hpp"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Applications`, whose object fills the table of the contract with the functions of the class.
class ApplicationsProvider {
  public:
    virtual ~ApplicationsProvider() = default;

    ApplicationsProvider(const ApplicationsProvider&) = delete;
    ApplicationsProvider& operator=(const ApplicationsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ApplicationsClient getClient() noexcept {
        return ApplicationsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ApplicationsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ApplicationsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ApplicationsClient getInner() const noexcept {
        return ApplicationsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(const ApplicationsClient::Description& description, ApplicationClient application, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle application) = 0;

  protected:
    ApplicationsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, const HaylenCoreApplicationsDescription* description, HaylenObject application, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ApplicationsClient::kName, "add", {{description == nullptr ? nullptr : &description->header, HAYLEN_CORE_APPLICATIONS_DESCRIPTION_TYPE, "haylen.core.Applications.Description"}}}, [&] {
            core::ContractChain::requireKnown(description->header.next, static_cast<ApplicationsProvider*>(self)->getKnownChains(), ApplicationsClient::kName, "add");
            core::ContractArguments::requireWhole<ApplicationClient>(application, ApplicationsClient::kName, "add", "application");
            core::ContractArguments::requireOwner(owner, ApplicationsClient::kName, "add", "owner");
            *result = static_cast<ApplicationsProvider*>(self)->add(ApplicationsClient::Description::fromC(*description), ApplicationClient(application), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle application, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ApplicationsClient::kName, "remove", {}}, [&] { static_cast<ApplicationsProvider*>(self)->remove(application); });
    }

    [[nodiscard]] static const HaylenCoreApplicationsTable& getTable() noexcept {
        static constexpr HaylenCoreApplicationsTable table{.add = &ApplicationsProvider::addEntry, .remove = &ApplicationsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::core
