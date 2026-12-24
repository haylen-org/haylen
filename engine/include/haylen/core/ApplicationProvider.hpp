// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `d8c409140421ceed28fbb81e17d227ab1d1ce8e8cfc5719fb8c6424eedb298ff`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ApplicationClient.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Application`, whose object fills the table of the contract with the functions of the class.
class ApplicationProvider {
  public:
    virtual ~ApplicationProvider() = default;

    ApplicationProvider(const ApplicationProvider&) = delete;
    ApplicationProvider& operator=(const ApplicationProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ApplicationClient getClient() noexcept {
        return ApplicationClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ApplicationProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ApplicationProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void start(std::span<const std::byte> entry, ApplicationClient::Form form, const HaylenKernel* engine) = 0;
    [[nodiscard]] virtual ApplicationClient::Change reload(std::string_view /*path*/, std::span<const std::byte> /*source*/) {
        return ApplicationClient::Change::Restart;
    }
    virtual void receiveDebugMessage(std::string_view /*message*/) noexcept {}
    virtual void disconnectDebugger() noexcept {}
    [[nodiscard]] virtual bool isHalted() noexcept {
        return false;
    }
    virtual void stop() noexcept = 0;

  protected:
    ApplicationProvider() = default;

  private:
    static HaylenResult startEntry(void* self, HaylenBytes entry, uint32_t form, const HaylenKernel* engine, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ApplicationClient::kName, "start", {}}, [&] { static_cast<ApplicationProvider*>(self)->start(core::ContractValues::fromC(entry), static_cast<ApplicationClient::Form>(form), engine); });
    }

    static HaylenResult reloadEntry(void* self, HaylenString path, HaylenBytes source, uint32_t* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ApplicationClient::kName, "reload", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<ApplicationProvider*>(self)->reload(core::ContractValues::fromC(path), core::ContractValues::fromC(source))); });
    }

    static void receiveDebugMessageEntry(void* self, HaylenString message) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, ApplicationClient::kName, "receiveDebugMessage", {}}, [&]() noexcept { static_cast<ApplicationProvider*>(self)->receiveDebugMessage(core::ContractValues::fromC(message)); });
    }

    static void disconnectDebuggerEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, ApplicationClient::kName, "disconnectDebugger", {}}, [&]() noexcept { static_cast<ApplicationProvider*>(self)->disconnectDebugger(); });
    }

    static bool isHaltedEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, ApplicationClient::kName, "isHalted", {}}, [&]() noexcept { return static_cast<ApplicationProvider*>(self)->isHalted(); });
    }

    static void stopEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, ApplicationClient::kName, "stop", {}}, [&]() noexcept { static_cast<ApplicationProvider*>(self)->stop(); });
    }

    [[nodiscard]] static const HaylenCoreApplicationTable& getTable() noexcept {
        static constexpr HaylenCoreApplicationTable table{.start = &ApplicationProvider::startEntry, .reload = &ApplicationProvider::reloadEntry, .receiveDebugMessage = &ApplicationProvider::receiveDebugMessageEntry, .disconnectDebugger = &ApplicationProvider::disconnectDebuggerEntry, .isHalted = &ApplicationProvider::isHaltedEntry, .stop = &ApplicationProvider::stopEntry};
        return table;
    }
};

} // namespace haylen::core
