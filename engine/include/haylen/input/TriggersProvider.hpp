// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `17d05eb3ef314635d6c36cad14512c5c44c9f0777a282f3befcc6db48850f549`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/TriggerClient.hpp"
#include "haylen/input/TriggersClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Triggers`, whose object fills the table of the contract with the functions of the class.
class TriggersProvider {
  public:
    virtual ~TriggersProvider() = default;

    TriggersProvider(const TriggersProvider&) = delete;
    TriggersProvider& operator=(const TriggersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TriggersClient getClient() noexcept {
        return TriggersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TriggersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TriggersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TriggersClient getInner() const noexcept {
        return TriggersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, TriggerClient trigger, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle trigger) = 0;

  protected:
    TriggersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject trigger, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TriggersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<TriggerClient>(trigger, TriggersClient::kName, "add", "trigger");
            haylen::core::ContractArguments::requireOwner(owner, TriggersClient::kName, "add", "owner");
            *result = static_cast<TriggersProvider*>(self)->add(haylen::core::ContractValues::fromC(name), TriggerClient(trigger), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle trigger, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TriggersClient::kName, "remove", {}}, [&] { static_cast<TriggersProvider*>(self)->remove(trigger); });
    }

    [[nodiscard]] static const HaylenInputTriggersTable& getTable() noexcept {
        static constexpr HaylenInputTriggersTable table{.add = &TriggersProvider::addEntry, .remove = &TriggersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::input
