// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `45bd7e0a54658a1e5e2f9f41676254626f97a4c30450e1bda1a67d3a58f25cb8`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/MessageStyleClient.hpp"
#include "haylen/ui/MessageStylesClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.MessageStyles`, whose object fills the table of the contract with the functions of the class.
class MessageStylesProvider {
  public:
    virtual ~MessageStylesProvider() = default;

    MessageStylesProvider(const MessageStylesProvider&) = delete;
    MessageStylesProvider& operator=(const MessageStylesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MessageStylesClient getClient() noexcept {
        return MessageStylesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MessageStylesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MessageStylesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] MessageStylesClient getInner() const noexcept {
        return MessageStylesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, MessageStyleClient style, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle style) = 0;

  protected:
    MessageStylesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject style, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MessageStylesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<MessageStyleClient>(style, MessageStylesClient::kName, "add", "style");
            haylen::core::ContractArguments::requireOwner(owner, MessageStylesClient::kName, "add", "owner");
            *result = static_cast<MessageStylesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), MessageStyleClient(style), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle style, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MessageStylesClient::kName, "remove", {}}, [&] { static_cast<MessageStylesProvider*>(self)->remove(style); });
    }

    [[nodiscard]] static const HaylenUiMessageStylesTable& getTable() noexcept {
        static constexpr HaylenUiMessageStylesTable table{.add = &MessageStylesProvider::addEntry, .remove = &MessageStylesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::ui
