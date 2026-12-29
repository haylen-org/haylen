// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `eaa53ddd89b2a159e8ae7cfa2e7505d09d8d8aa95d92ae7282e2d46dcf49fb98`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static InspectorProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<InspectorProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] InspectorClient getInner() const noexcept {
        return InspectorClient(inner);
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
    HaylenObject inner{};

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
