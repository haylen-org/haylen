// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `181e66d8071cf8a7d68d49d096adba9f666228376df7ccfc6e40057c41e67260`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/TextInputClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.TextInput`, whose object fills the table of the contract with the functions of the class.
class TextInputProvider {
  public:
    virtual ~TextInputProvider() = default;

    TextInputProvider(const TextInputProvider&) = delete;
    TextInputProvider& operator=(const TextInputProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TextInputClient getClient() noexcept {
        return TextInputClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TextInputProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TextInputProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TextInputClient getInner() const noexcept {
        return TextInputClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool isNative() noexcept = 0;
    virtual void edit(const TextInputClient::Field& field) = 0;
    virtual void finish() noexcept = 0;
    virtual void setVisibleFields(std::span<const HaylenPlatformTextInputField> fields, float tapSlop) = 0;
    virtual void submitForm(std::uint64_t form) noexcept = 0;
    virtual void showEditMenu(std::uint64_t field, haylen::math::Rect2D target, std::span<const uint32_t> commands) = 0;
    virtual void hideEditMenu() noexcept = 0;
    [[nodiscard]] virtual bool isOpenedAtEnd() noexcept {
        if (inner.table != nullptr) {
            return getInner().isOpenedAtEnd();
        }
        return false;
    }

  protected:
    TextInputProvider() = default;

  private:
    HaylenObject inner{};

    static bool isNativeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TextInputClient::kName, "isNative", {}}, [&]() noexcept { return static_cast<TextInputProvider*>(self)->isNative(); });
    }

    static HaylenResult editEntry(void* self, const HaylenPlatformTextInputField* field, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TextInputClient::kName, "edit", {{field == nullptr ? nullptr : &field->header, HAYLEN_PLATFORM_TEXT_INPUT_FIELD_TYPE, "haylen.platform.TextInput.Field"}}}, [&] {
            haylen::core::ContractChain::requireKnown(field->header.next, static_cast<TextInputProvider*>(self)->getKnownChains(), TextInputClient::kName, "edit");
            static_cast<TextInputProvider*>(self)->edit(TextInputClient::Field::fromC(*field));
        });
        // clang-format on
    }

    static void finishEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TextInputClient::kName, "finish", {}}, [&]() noexcept { static_cast<TextInputProvider*>(self)->finish(); });
    }

    static HaylenResult setVisibleFieldsEntry(void* self, const HaylenPlatformTextInputField* fields, size_t fieldsCount, float tapSlop, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TextInputClient::kName, "setVisibleFields", {}}, [&] { static_cast<TextInputProvider*>(self)->setVisibleFields(fieldsCount == 0 ? std::span<const HaylenPlatformTextInputField>() : std::span<const HaylenPlatformTextInputField>(fields, fieldsCount), tapSlop); });
    }

    static void submitFormEntry(void* self, uint64_t form) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TextInputClient::kName, "submitForm", {}}, [&]() noexcept { static_cast<TextInputProvider*>(self)->submitForm(form); });
    }

    static HaylenResult showEditMenuEntry(void* self, uint64_t field, HaylenRect target, const uint32_t* commands, size_t commandsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TextInputClient::kName, "showEditMenu", {}}, [&] { static_cast<TextInputProvider*>(self)->showEditMenu(field, haylen::core::ContractValues::fromC(target), commandsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(commands, commandsCount)); });
    }

    static void hideEditMenuEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TextInputClient::kName, "hideEditMenu", {}}, [&]() noexcept { static_cast<TextInputProvider*>(self)->hideEditMenu(); });
    }

    static bool isOpenedAtEndEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TextInputClient::kName, "isOpenedAtEnd", {}}, [&]() noexcept { return static_cast<TextInputProvider*>(self)->isOpenedAtEnd(); });
    }

    [[nodiscard]] static const HaylenPlatformTextInputTable& getTable() noexcept {
        static constexpr HaylenPlatformTextInputTable table{.isNative = &TextInputProvider::isNativeEntry, .edit = &TextInputProvider::editEntry, .finish = &TextInputProvider::finishEntry, .setVisibleFields = &TextInputProvider::setVisibleFieldsEntry, .submitForm = &TextInputProvider::submitFormEntry, .showEditMenu = &TextInputProvider::showEditMenuEntry, .hideEditMenu = &TextInputProvider::hideEditMenuEntry, .isOpenedAtEnd = &TextInputProvider::isOpenedAtEndEntry};
        return table;
    }
};

} // namespace haylen::platform
