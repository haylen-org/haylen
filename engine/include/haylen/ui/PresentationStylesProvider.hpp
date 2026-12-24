// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `434915844956382002c34809fd98e839831db059201ff6a721c5f8d5ce562233`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/PresentationStyleClient.hpp"
#include "haylen/ui/PresentationStylesClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.PresentationStyles`, whose object fills the table of the contract with the functions of the class.
class PresentationStylesProvider {
  public:
    virtual ~PresentationStylesProvider() = default;

    PresentationStylesProvider(const PresentationStylesProvider&) = delete;
    PresentationStylesProvider& operator=(const PresentationStylesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PresentationStylesClient getClient() noexcept {
        return PresentationStylesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PresentationStylesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PresentationStylesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, PresentationStyleClient style, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle style) = 0;

  protected:
    PresentationStylesProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject style, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PresentationStylesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<PresentationStyleClient>(style, PresentationStylesClient::kName, "add", "style");
            haylen::core::ContractArguments::requireOwner(owner, PresentationStylesClient::kName, "add", "owner");
            *result = static_cast<PresentationStylesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), PresentationStyleClient(style), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle style, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PresentationStylesClient::kName, "remove", {}}, [&] { static_cast<PresentationStylesProvider*>(self)->remove(style); });
    }

    [[nodiscard]] static const HaylenUiPresentationStylesTable& getTable() noexcept {
        static constexpr HaylenUiPresentationStylesTable table{.add = &PresentationStylesProvider::addEntry, .remove = &PresentationStylesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::ui
