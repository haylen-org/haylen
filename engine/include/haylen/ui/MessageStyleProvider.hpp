// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `b82f7ce0b18e4b5df27fc3a07fc85d48a8128a813b3c32af1eeb669beeac06a7`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/ui/MessageStyleClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.MessageStyle`, whose object fills the table of the contract with the functions of the class.
class MessageStyleProvider {
  public:
    virtual ~MessageStyleProvider() = default;

    MessageStyleProvider(const MessageStyleProvider&) = delete;
    MessageStyleProvider& operator=(const MessageStyleProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MessageStyleClient getClient() noexcept {
        return MessageStyleClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MessageStyleProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MessageStyleProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual MessageStyleClient::Traits describe() = 0;

  protected:
    MessageStyleProvider() = default;

  private:
    static HaylenResult describeEntry(void* self, HaylenUiMessageStyleTraits* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MessageStyleClient::kName, "describe", {}}, [&] { *result = MessageStyleClient::Traits::toC(static_cast<MessageStyleProvider*>(self)->describe()); });
    }

    [[nodiscard]] static const HaylenUiMessageStyleTable& getTable() noexcept {
        static constexpr HaylenUiMessageStyleTable table{.describe = &MessageStyleProvider::describeEntry};
        return table;
    }
};

} // namespace haylen::ui
