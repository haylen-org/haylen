// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `0e3847c5774d17860f8e681439d1473f857055b992eca1c6878a48b5e26967a9`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/TextInputSessionClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.TextInputSession`, whose object fills the table of the contract with the functions of the class.
class TextInputSessionProvider {
  public:
    virtual ~TextInputSessionProvider() = default;

    TextInputSessionProvider(const TextInputSessionProvider&) = delete;
    TextInputSessionProvider& operator=(const TextInputSessionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TextInputSessionClient getClient() noexcept {
        return TextInputSessionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TextInputSessionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TextInputSessionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void edit(std::string_view text, std::int32_t selectionStart, std::int32_t selectionEnd) = 0;
    virtual void submit() = 0;
    virtual void end() = 0;

  protected:
    TextInputSessionProvider() = default;

  private:
    static HaylenResult editEntry(void* self, HaylenString text, int32_t selectionStart, int32_t selectionEnd, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TextInputSessionClient::kName, "edit", {}}, [&] { static_cast<TextInputSessionProvider*>(self)->edit(haylen::core::ContractValues::fromC(text), selectionStart, selectionEnd); });
    }

    static HaylenResult submitEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TextInputSessionClient::kName, "submit", {}}, [&] { static_cast<TextInputSessionProvider*>(self)->submit(); });
    }

    static HaylenResult endEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TextInputSessionClient::kName, "end", {}}, [&] { static_cast<TextInputSessionProvider*>(self)->end(); });
    }

    [[nodiscard]] static const HaylenUiTextInputSessionTable& getTable() noexcept {
        static constexpr HaylenUiTextInputSessionTable table{.edit = &TextInputSessionProvider::editEntry, .submit = &TextInputSessionProvider::submitEntry, .end = &TextInputSessionProvider::endEntry};
        return table;
    }
};

} // namespace haylen::ui
