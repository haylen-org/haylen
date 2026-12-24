// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d399558471bb36d4f97ca16747e479bd86708f298510a4b3c776083225f021fb`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewContentClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.NativeViewContent`, whose object fills the table of the contract with the functions of the class.
class NativeViewContentProvider {
  public:
    virtual ~NativeViewContentProvider() = default;

    NativeViewContentProvider(const NativeViewContentProvider&) = delete;
    NativeViewContentProvider& operator=(const NativeViewContentProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeViewContentClient getClient() noexcept {
        return NativeViewContentClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NativeViewContentProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NativeViewContentProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t getWindow() noexcept {
        return 0;
    }
    [[nodiscard]] virtual std::string_view getAccessible() noexcept {
        return {};
    }
    virtual void setParams(std::string_view /*params*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The content takes no parameters once it is made.");
    }
    virtual void setVisible(bool /*visible*/) noexcept {}
    virtual void pointer(const NativeViewClient::Pointer& /*pointer*/) {}
    virtual void key(const NativeViewClient::Key& /*key*/) {}
    virtual void text(std::string_view /*text*/) noexcept {}
    virtual void focus(NativeViewClient::FocusEntry /*entry*/) noexcept {}
    virtual void release() noexcept = 0;

  protected:
    NativeViewContentProvider() = default;

  private:
    static uint64_t getWindowEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewContentClient::kName, "getWindow", {}}, [&]() noexcept { return static_cast<NativeViewContentProvider*>(self)->getWindow(); });
    }

    static HaylenString getAccessibleEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewContentClient::kName, "getAccessible", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<NativeViewContentProvider*>(self)->getAccessible()); });
    }

    static HaylenResult setParamsEntry(void* self, HaylenString params, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewContentClient::kName, "setParams", {}}, [&] { static_cast<NativeViewContentProvider*>(self)->setParams(haylen::core::ContractValues::fromC(params)); });
    }

    static void setVisibleEntry(void* self, bool visible) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewContentClient::kName, "setVisible", {}}, [&]() noexcept { static_cast<NativeViewContentProvider*>(self)->setVisible(visible); });
    }

    static HaylenResult pointerEntry(void* self, const HaylenPlatformNativeViewPointer* pointer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewContentClient::kName, "pointer", {{pointer == nullptr ? nullptr : &pointer->header, HAYLEN_PLATFORM_NATIVE_VIEW_POINTER_TYPE, "haylen.platform.NativeView.Pointer"}}}, [&] {
            haylen::core::ContractChain::requireKnown(pointer->header.next, static_cast<NativeViewContentProvider*>(self)->getKnownChains(), NativeViewContentClient::kName, "pointer");
            static_cast<NativeViewContentProvider*>(self)->pointer(NativeViewClient::Pointer::fromC(*pointer));
        });
        // clang-format on
    }

    static HaylenResult keyEntry(void* self, const HaylenPlatformNativeViewKey* key, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewContentClient::kName, "key", {{key == nullptr ? nullptr : &key->header, HAYLEN_PLATFORM_NATIVE_VIEW_KEY_TYPE, "haylen.platform.NativeView.Key"}}}, [&] {
            haylen::core::ContractChain::requireKnown(key->header.next, static_cast<NativeViewContentProvider*>(self)->getKnownChains(), NativeViewContentClient::kName, "key");
            static_cast<NativeViewContentProvider*>(self)->key(NativeViewClient::Key::fromC(*key));
        });
        // clang-format on
    }

    static void textEntry(void* self, HaylenString text) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewContentClient::kName, "text", {}}, [&]() noexcept { static_cast<NativeViewContentProvider*>(self)->text(haylen::core::ContractValues::fromC(text)); });
    }

    static void focusEntry(void* self, uint32_t entry) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewContentClient::kName, "focus", {}}, [&]() noexcept { static_cast<NativeViewContentProvider*>(self)->focus(static_cast<NativeViewClient::FocusEntry>(entry)); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewContentClient::kName, "release", {}}, [&]() noexcept { static_cast<NativeViewContentProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformNativeViewContentTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeViewContentTable table{.getWindow = &NativeViewContentProvider::getWindowEntry, .getAccessible = &NativeViewContentProvider::getAccessibleEntry, .setParams = &NativeViewContentProvider::setParamsEntry, .setVisible = &NativeViewContentProvider::setVisibleEntry, .pointer = &NativeViewContentProvider::pointerEntry, .key = &NativeViewContentProvider::keyEntry, .text = &NativeViewContentProvider::textEntry, .focus = &NativeViewContentProvider::focusEntry, .release = &NativeViewContentProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
