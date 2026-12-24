// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3f91465aaebbed60f71670a52173167406709778b2c76d3694e28d15237d1496`.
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

namespace haylen::platform {

// The base of an implementation of `haylen.platform.NativeView`, whose object fills the table of the contract with the functions of the class.
class NativeViewProvider {
  public:
    virtual ~NativeViewProvider() = default;

    NativeViewProvider(const NativeViewProvider&) = delete;
    NativeViewProvider& operator=(const NativeViewProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeViewClient getClient() noexcept {
        return NativeViewClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NativeViewProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NativeViewProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void update(const NativeViewClient::Frame& frame) = 0;
    virtual void setParams(std::string_view /*params*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The view takes no parameters once it is made.");
    }
    virtual void pointer(const NativeViewClient::Pointer& /*pointer*/) {}
    virtual void key(const NativeViewClient::Key& /*key*/) {}
    virtual void text(std::string_view /*text*/) noexcept {}
    virtual void focus(NativeViewClient::FocusEntry /*entry*/) noexcept {}
    virtual void blur() noexcept {}
    virtual void release() noexcept = 0;

  protected:
    NativeViewProvider() = default;

  private:
    static HaylenResult updateEntry(void* self, const HaylenPlatformNativeViewFrame* frame, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewClient::kName, "update", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_PLATFORM_NATIVE_VIEW_FRAME_TYPE, "haylen.platform.NativeView.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<NativeViewProvider*>(self)->getKnownChains(), NativeViewClient::kName, "update");
            static_cast<NativeViewProvider*>(self)->update(NativeViewClient::Frame::fromC(*frame));
        });
        // clang-format on
    }

    static HaylenResult setParamsEntry(void* self, HaylenString params, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewClient::kName, "setParams", {}}, [&] { static_cast<NativeViewProvider*>(self)->setParams(haylen::core::ContractValues::fromC(params)); });
    }

    static HaylenResult pointerEntry(void* self, const HaylenPlatformNativeViewPointer* pointer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewClient::kName, "pointer", {{pointer == nullptr ? nullptr : &pointer->header, HAYLEN_PLATFORM_NATIVE_VIEW_POINTER_TYPE, "haylen.platform.NativeView.Pointer"}}}, [&] {
            haylen::core::ContractChain::requireKnown(pointer->header.next, static_cast<NativeViewProvider*>(self)->getKnownChains(), NativeViewClient::kName, "pointer");
            static_cast<NativeViewProvider*>(self)->pointer(NativeViewClient::Pointer::fromC(*pointer));
        });
        // clang-format on
    }

    static HaylenResult keyEntry(void* self, const HaylenPlatformNativeViewKey* key, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewClient::kName, "key", {{key == nullptr ? nullptr : &key->header, HAYLEN_PLATFORM_NATIVE_VIEW_KEY_TYPE, "haylen.platform.NativeView.Key"}}}, [&] {
            haylen::core::ContractChain::requireKnown(key->header.next, static_cast<NativeViewProvider*>(self)->getKnownChains(), NativeViewClient::kName, "key");
            static_cast<NativeViewProvider*>(self)->key(NativeViewClient::Key::fromC(*key));
        });
        // clang-format on
    }

    static void textEntry(void* self, HaylenString text) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewClient::kName, "text", {}}, [&]() noexcept { static_cast<NativeViewProvider*>(self)->text(haylen::core::ContractValues::fromC(text)); });
    }

    static void focusEntry(void* self, uint32_t entry) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewClient::kName, "focus", {}}, [&]() noexcept { static_cast<NativeViewProvider*>(self)->focus(static_cast<NativeViewClient::FocusEntry>(entry)); });
    }

    static void blurEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewClient::kName, "blur", {}}, [&]() noexcept { static_cast<NativeViewProvider*>(self)->blur(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewClient::kName, "release", {}}, [&]() noexcept { static_cast<NativeViewProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformNativeViewTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeViewTable table{.update = &NativeViewProvider::updateEntry, .setParams = &NativeViewProvider::setParamsEntry, .pointer = &NativeViewProvider::pointerEntry, .key = &NativeViewProvider::keyEntry, .text = &NativeViewProvider::textEntry, .focus = &NativeViewProvider::focusEntry, .blur = &NativeViewProvider::blurEntry, .release = &NativeViewProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
