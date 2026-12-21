// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `333ee6261baf694f4dfbdb576ab37dc83dec7246329380de29014cc8477cf0c1`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/TextInputClient.hpp"
#include "haylen/ui/TextInputSessionClient.hpp"
#include "haylen/ui/TextInputSessionsClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.TextInputSessions`, whose object fills the table of the contract with the functions of the class.
class TextInputSessionsProvider {
  public:
    virtual ~TextInputSessionsProvider() = default;

    TextInputSessionsProvider(const TextInputSessionsProvider&) = delete;
    TextInputSessionsProvider& operator=(const TextInputSessionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TextInputSessionsClient getClient() noexcept {
        return TextInputSessionsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(const platform::TextInputClient::Field& field, TextInputSessionClient session, HaylenOwner owner) = 0;
    virtual void update(HaylenHandle session, const platform::TextInputClient::Field& field) = 0;
    virtual void remove(HaylenHandle session) = 0;

  protected:
    TextInputSessionsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, const HaylenPlatformTextInputField* field, HaylenObject session, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TextInputSessionsClient::kName, "add", {{field == nullptr ? nullptr : &field->header, HAYLEN_PLATFORM_TEXT_INPUT_FIELD_TYPE, "haylen.platform.TextInput.Field"}}}, [&] {
            core::ContractChain::requireKnown(field->header.next, static_cast<TextInputSessionsProvider*>(self)->getKnownChains(), TextInputSessionsClient::kName, "add");
            *result = static_cast<TextInputSessionsProvider*>(self)->add(platform::TextInputClient::Field::fromC(*field), TextInputSessionClient(session), owner);
        });
        // clang-format on
    }

    static HaylenResult updateEntry(void* self, HaylenHandle session, const HaylenPlatformTextInputField* field, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TextInputSessionsClient::kName, "update", {{field == nullptr ? nullptr : &field->header, HAYLEN_PLATFORM_TEXT_INPUT_FIELD_TYPE, "haylen.platform.TextInput.Field"}}}, [&] {
            core::ContractChain::requireKnown(field->header.next, static_cast<TextInputSessionsProvider*>(self)->getKnownChains(), TextInputSessionsClient::kName, "update");
            static_cast<TextInputSessionsProvider*>(self)->update(session, platform::TextInputClient::Field::fromC(*field));
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle session, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TextInputSessionsClient::kName, "remove", {}}, [&] { static_cast<TextInputSessionsProvider*>(self)->remove(session); });
    }

    [[nodiscard]] static const HaylenUiTextInputSessionsTable& getTable() noexcept {
        static constexpr HaylenUiTextInputSessionsTable table{.add = &TextInputSessionsProvider::addEntry, .update = &TextInputSessionsProvider::updateEntry, .remove = &TextInputSessionsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::ui
