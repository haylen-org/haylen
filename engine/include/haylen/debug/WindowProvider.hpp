// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `604f0742b18891988dc161f669889dc890a0163e01d05090641da8a6f1a6ab31`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/WindowClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.Window`, whose object fills the table of the contract with the functions of the class.
class WindowProvider {
  public:
    virtual ~WindowProvider() = default;

    WindowProvider(const WindowProvider&) = delete;
    WindowProvider& operator=(const WindowProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WindowClient getClient() noexcept {
        return WindowClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WindowProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WindowProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getTitle() noexcept = 0;
    [[nodiscard]] virtual bool isShown() noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getRevision() noexcept = 0;
    [[nodiscard]] virtual std::string_view getBody() = 0;
    virtual void hear(std::string_view node, std::string_view event) = 0;
    virtual void close() noexcept = 0;

  protected:
    WindowProvider() = default;

  private:
    static HaylenString getTitleEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "getTitle", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<WindowProvider*>(self)->getTitle()); });
    }

    static bool isShownEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "isShown", {}}, [&]() noexcept { return static_cast<WindowProvider*>(self)->isShown(); });
    }

    static uint64_t getRevisionEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "getRevision", {}}, [&]() noexcept { return static_cast<WindowProvider*>(self)->getRevision(); });
    }

    static HaylenResult getBodyEntry(void* self, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "getBody", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<WindowProvider*>(self)->getBody()); });
    }

    static HaylenResult hearEntry(void* self, HaylenString node, HaylenString event, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "hear", {}}, [&] { static_cast<WindowProvider*>(self)->hear(haylen::core::ContractValues::fromC(node), haylen::core::ContractValues::fromC(event)); });
    }

    static void closeEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowClient::kName, "close", {}}, [&]() noexcept { static_cast<WindowProvider*>(self)->close(); });
    }

    [[nodiscard]] static const HaylenDebugWindowTable& getTable() noexcept {
        static constexpr HaylenDebugWindowTable table{.getTitle = &WindowProvider::getTitleEntry, .isShown = &WindowProvider::isShownEntry, .getRevision = &WindowProvider::getRevisionEntry, .getBody = &WindowProvider::getBodyEntry, .hear = &WindowProvider::hearEntry, .close = &WindowProvider::closeEntry};
        return table;
    }
};

} // namespace haylen::debug
