// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `13bee0aee75ae710397dd51d564cdc73f83851ef62fadb908f99c8b7a4e77659`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/DisplaysClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Displays`, whose object fills the table of the contract with the functions of the class.
class DisplaysProvider {
  public:
    virtual ~DisplaysProvider() = default;

    DisplaysProvider(const DisplaysProvider&) = delete;
    DisplaysProvider& operator=(const DisplaysProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DisplaysClient getClient() noexcept {
        return DisplaysClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DisplaysProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DisplaysProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DisplaysClient getInner() const noexcept {
        return DisplaysClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(const DisplaysClient::Description& description, HaylenOwner owner) = 0;
    virtual void update(HaylenHandle display, const DisplaysClient::Description& description) = 0;
    virtual void setPresence(HaylenHandle display, DisplaysClient::Presence presence) = 0;
    virtual void postInput(HaylenHandle display, const DisplaysClient::Input& input) = 0;
    virtual void remove(HaylenHandle display) = 0;

  protected:
    DisplaysProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, const HaylenPlatformDisplaysDescription* description, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DisplaysClient::kName, "add", {{description == nullptr ? nullptr : &description->header, HAYLEN_PLATFORM_DISPLAYS_DESCRIPTION_TYPE, "haylen.platform.Displays.Description"}}}, [&] {
            haylen::core::ContractChain::requireKnown(description->header.next, static_cast<DisplaysProvider*>(self)->getKnownChains(), DisplaysClient::kName, "add");
            haylen::core::ContractArguments::requireOwner(owner, DisplaysClient::kName, "add", "owner");
            *result = static_cast<DisplaysProvider*>(self)->add(DisplaysClient::Description::fromC(*description), owner);
        });
        // clang-format on
    }

    static HaylenResult updateEntry(void* self, HaylenHandle display, const HaylenPlatformDisplaysDescription* description, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DisplaysClient::kName, "update", {{description == nullptr ? nullptr : &description->header, HAYLEN_PLATFORM_DISPLAYS_DESCRIPTION_TYPE, "haylen.platform.Displays.Description"}}}, [&] {
            haylen::core::ContractChain::requireKnown(description->header.next, static_cast<DisplaysProvider*>(self)->getKnownChains(), DisplaysClient::kName, "update");
            static_cast<DisplaysProvider*>(self)->update(display, DisplaysClient::Description::fromC(*description));
        });
        // clang-format on
    }

    static HaylenResult setPresenceEntry(void* self, HaylenHandle display, uint32_t presence, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DisplaysClient::kName, "setPresence", {}}, [&] { static_cast<DisplaysProvider*>(self)->setPresence(display, static_cast<DisplaysClient::Presence>(presence)); });
    }

    static HaylenResult postInputEntry(void* self, HaylenHandle display, const HaylenPlatformDisplaysInput* input, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DisplaysClient::kName, "postInput", {{input == nullptr ? nullptr : &input->header, HAYLEN_PLATFORM_DISPLAYS_INPUT_TYPE, "haylen.platform.Displays.Input"}}}, [&] {
            haylen::core::ContractChain::requireKnown(input->header.next, static_cast<DisplaysProvider*>(self)->getKnownChains(), DisplaysClient::kName, "postInput");
            static_cast<DisplaysProvider*>(self)->postInput(display, DisplaysClient::Input::fromC(*input));
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle display, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DisplaysClient::kName, "remove", {}}, [&] { static_cast<DisplaysProvider*>(self)->remove(display); });
    }

    [[nodiscard]] static const HaylenPlatformDisplaysTable& getTable() noexcept {
        static constexpr HaylenPlatformDisplaysTable table{.add = &DisplaysProvider::addEntry, .update = &DisplaysProvider::updateEntry, .setPresence = &DisplaysProvider::setPresenceEntry, .postInput = &DisplaysProvider::postInputEntry, .remove = &DisplaysProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::platform
