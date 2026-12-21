// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `2adb6f3490f9a4fde8e10ffacddeebdf984c5b3d2880580d6fb9b7cf548f3d3c`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DebugWindowClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.DebugWindow`, whose object fills the table of the contract with the functions of the class.
class DebugWindowProvider {
  public:
    virtual ~DebugWindowProvider() = default;

    DebugWindowProvider(const DebugWindowProvider&) = delete;
    DebugWindowProvider& operator=(const DebugWindowProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DebugWindowClient getClient() noexcept {
        return DebugWindowClient(getObject());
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
    DebugWindowProvider() = default;

  private:
    static HaylenString getTitleEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, DebugWindowClient::kName, "getTitle", {}}, [&]() noexcept { return core::ContractValues::toC(static_cast<DebugWindowProvider*>(self)->getTitle()); });
    }

    static bool isShownEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, DebugWindowClient::kName, "isShown", {}}, [&]() noexcept { return static_cast<DebugWindowProvider*>(self)->isShown(); });
    }

    static uint64_t getRevisionEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, DebugWindowClient::kName, "getRevision", {}}, [&]() noexcept { return static_cast<DebugWindowProvider*>(self)->getRevision(); });
    }

    static HaylenResult getBodyEntry(void* self, HaylenString* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, DebugWindowClient::kName, "getBody", {}}, [&] { *result = core::ContractValues::toC(static_cast<DebugWindowProvider*>(self)->getBody()); });
    }

    static HaylenResult hearEntry(void* self, HaylenString node, HaylenString event, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, DebugWindowClient::kName, "hear", {}}, [&] { static_cast<DebugWindowProvider*>(self)->hear(core::ContractValues::fromC(node), core::ContractValues::fromC(event)); });
    }

    static void closeEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, DebugWindowClient::kName, "close", {}}, [&]() noexcept { static_cast<DebugWindowProvider*>(self)->close(); });
    }

    [[nodiscard]] static const HaylenDebugDebugWindowTable& getTable() noexcept {
        static constexpr HaylenDebugDebugWindowTable table{.getTitle = &DebugWindowProvider::getTitleEntry, .isShown = &DebugWindowProvider::isShownEntry, .getRevision = &DebugWindowProvider::getRevisionEntry, .getBody = &DebugWindowProvider::getBodyEntry, .hear = &DebugWindowProvider::hearEntry, .close = &DebugWindowProvider::closeEntry};
        return table;
    }
};

} // namespace haylen::debug
