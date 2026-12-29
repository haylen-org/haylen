// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `939ae8e61becb360f14fd42c663a62aa9b8b62fcab3043877b7c6596baa8bee2`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/conversation/FunctionClient.hpp"
#include "haylen/conversation/FunctionsClient.hpp"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::conversation {

// The base of an implementation of `haylen.conversation.Functions`, whose object fills the table of the contract with the functions of the class.
class FunctionsProvider {
  public:
    virtual ~FunctionsProvider() = default;

    FunctionsProvider(const FunctionsProvider&) = delete;
    FunctionsProvider& operator=(const FunctionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FunctionsClient getClient() noexcept {
        return FunctionsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FunctionsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FunctionsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FunctionsClient getInner() const noexcept {
        return FunctionsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, FunctionClient function, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle function) = 0;

  protected:
    FunctionsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject function, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FunctionsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<FunctionClient>(function, FunctionsClient::kName, "add", "function");
            haylen::core::ContractArguments::requireOwner(owner, FunctionsClient::kName, "add", "owner");
            *result = static_cast<FunctionsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), FunctionClient(function), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle function, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FunctionsClient::kName, "remove", {}}, [&] { static_cast<FunctionsProvider*>(self)->remove(function); });
    }

    [[nodiscard]] static const HaylenConversationFunctionsTable& getTable() noexcept {
        static constexpr HaylenConversationFunctionsTable table{.add = &FunctionsProvider::addEntry, .remove = &FunctionsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::conversation
