// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `bf7a040a025233ee2ad5a6bc379160ee73b55edcab94a23ddb6985001f2e1f06`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/InspectorRootClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.InspectorRoot`, whose object fills the table of the contract with the functions of the class.
class InspectorRootProvider {
  public:
    virtual ~InspectorRootProvider() = default;

    InspectorRootProvider(const InspectorRootProvider&) = delete;
    InspectorRootProvider& operator=(const InspectorRootProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] InspectorRootClient getClient() noexcept {
        return InspectorRootClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static InspectorRootProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<InspectorRootProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view summarize() = 0;
    [[nodiscard]] virtual std::string_view list(std::string_view path) = 0;
    virtual void set(std::string_view /*path*/, std::string_view /*value*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The value is read only.");
    }
    virtual void highlight(std::string_view /*path*/) noexcept {}

  protected:
    InspectorRootProvider() = default;

  private:
    static HaylenResult summarizeEntry(void* self, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InspectorRootClient::kName, "summarize", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<InspectorRootProvider*>(self)->summarize()); });
    }

    static HaylenResult listEntry(void* self, HaylenString path, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InspectorRootClient::kName, "list", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<InspectorRootProvider*>(self)->list(haylen::core::ContractValues::fromC(path))); });
    }

    static HaylenResult setEntry(void* self, HaylenString path, HaylenString value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InspectorRootClient::kName, "set", {}}, [&] { static_cast<InspectorRootProvider*>(self)->set(haylen::core::ContractValues::fromC(path), haylen::core::ContractValues::fromC(value)); });
    }

    static void highlightEntry(void* self, HaylenString path) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, InspectorRootClient::kName, "highlight", {}}, [&]() noexcept { static_cast<InspectorRootProvider*>(self)->highlight(haylen::core::ContractValues::fromC(path)); });
    }

    [[nodiscard]] static const HaylenDebugInspectorRootTable& getTable() noexcept {
        static constexpr HaylenDebugInspectorRootTable table{.summarize = &InspectorRootProvider::summarizeEntry, .list = &InspectorRootProvider::listEntry, .set = &InspectorRootProvider::setEntry, .highlight = &InspectorRootProvider::highlightEntry};
        return table;
    }
};

} // namespace haylen::debug
