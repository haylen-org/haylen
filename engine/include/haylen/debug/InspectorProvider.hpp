// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `f762d505107115a4cc85595cb9969facf39a5ee2560f8e71a8c9ca5ac7b5cf5b`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/InspectorClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.Inspector`, whose object fills the table of the contract with the functions of the class.
class InspectorProvider {
  public:
    virtual ~InspectorProvider() = default;

    InspectorProvider(const InspectorProvider&) = delete;
    InspectorProvider& operator=(const InspectorProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] InspectorClient getClient() noexcept {
        return InspectorClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setVisible(bool visible) = 0;
    [[nodiscard]] virtual bool isVisible() noexcept = 0;
    [[nodiscard]] virtual std::string_view list(std::string_view path) = 0;
    virtual void set(std::string_view path, std::string_view value) = 0;

  protected:
    InspectorProvider() = default;

  private:
    static HaylenResult setVisibleEntry(void* self, bool visible, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InspectorClient::kName, "setVisible", {}}, [&] { static_cast<InspectorProvider*>(self)->setVisible(visible); });
    }

    static bool isVisibleEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, InspectorClient::kName, "isVisible", {}}, [&]() noexcept { return static_cast<InspectorProvider*>(self)->isVisible(); });
    }

    static HaylenResult listEntry(void* self, HaylenString path, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InspectorClient::kName, "list", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<InspectorProvider*>(self)->list(haylen::core::ContractValues::fromC(path))); });
    }

    static HaylenResult setEntry(void* self, HaylenString path, HaylenString value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InspectorClient::kName, "set", {}}, [&] { static_cast<InspectorProvider*>(self)->set(haylen::core::ContractValues::fromC(path), haylen::core::ContractValues::fromC(value)); });
    }

    [[nodiscard]] static const HaylenDebugInspectorTable& getTable() noexcept {
        static constexpr HaylenDebugInspectorTable table{.setVisible = &InspectorProvider::setVisibleEntry, .isVisible = &InspectorProvider::isVisibleEntry, .list = &InspectorProvider::listEntry, .set = &InspectorProvider::setEntry};
        return table;
    }
};

} // namespace haylen::debug
