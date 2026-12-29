// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `a141303cbc5f41afd041089cbd17faf06554ca9c0daa2a3eff82b3d61067ba15`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/NativeRepliesClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.NativeReplies`, whose object fills the table of the contract with the functions of the class.
class NativeRepliesProvider {
  public:
    virtual ~NativeRepliesProvider() = default;

    NativeRepliesProvider(const NativeRepliesProvider&) = delete;
    NativeRepliesProvider& operator=(const NativeRepliesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeRepliesClient getClient() noexcept {
        return NativeRepliesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NativeRepliesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NativeRepliesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] NativeRepliesClient getInner() const noexcept {
        return NativeRepliesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void resolve(const NativeRepliesClient::Reply& reply) = 0;
    virtual void emit(const NativeRepliesClient::Event& event) = 0;
    virtual void finishScreen(const NativeRepliesClient::Reply& reply) = 0;
    virtual void restoreScreen(const NativeRepliesClient::Restored& restored) = 0;
    virtual HaylenHandle listen(std::string_view event, HaylenOwner owner) = 0;
    virtual void removeListener(HaylenHandle listener) = 0;

  protected:
    NativeRepliesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult resolveEntry(void* self, const HaylenPlatformNativeRepliesReply* reply, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, NativeRepliesClient::kName, "resolve", {{reply == nullptr ? nullptr : &reply->header, HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE, "haylen.platform.NativeReplies.Reply"}}}, [&] {
            haylen::core::ContractChain::requireKnown(reply->header.next, static_cast<NativeRepliesProvider*>(self)->getKnownChains(), NativeRepliesClient::kName, "resolve");
            static_cast<NativeRepliesProvider*>(self)->resolve(NativeRepliesClient::Reply::fromC(*reply));
        });
        // clang-format on
    }

    static HaylenResult emitEntry(void* self, const HaylenPlatformNativeRepliesEvent* event, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, NativeRepliesClient::kName, "emit", {{event == nullptr ? nullptr : &event->header, HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE, "haylen.platform.NativeReplies.Event"}}}, [&] {
            haylen::core::ContractChain::requireKnown(event->header.next, static_cast<NativeRepliesProvider*>(self)->getKnownChains(), NativeRepliesClient::kName, "emit");
            static_cast<NativeRepliesProvider*>(self)->emit(NativeRepliesClient::Event::fromC(*event));
        });
        // clang-format on
    }

    static HaylenResult finishScreenEntry(void* self, const HaylenPlatformNativeRepliesReply* reply, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, NativeRepliesClient::kName, "finishScreen", {{reply == nullptr ? nullptr : &reply->header, HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE, "haylen.platform.NativeReplies.Reply"}}}, [&] {
            haylen::core::ContractChain::requireKnown(reply->header.next, static_cast<NativeRepliesProvider*>(self)->getKnownChains(), NativeRepliesClient::kName, "finishScreen");
            static_cast<NativeRepliesProvider*>(self)->finishScreen(NativeRepliesClient::Reply::fromC(*reply));
        });
        // clang-format on
    }

    static HaylenResult restoreScreenEntry(void* self, const HaylenPlatformNativeRepliesRestored* restored, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, NativeRepliesClient::kName, "restoreScreen", {{restored == nullptr ? nullptr : &restored->header, HAYLEN_PLATFORM_NATIVE_REPLIES_RESTORED_TYPE, "haylen.platform.NativeReplies.Restored"}}}, [&] {
            haylen::core::ContractChain::requireKnown(restored->header.next, static_cast<NativeRepliesProvider*>(self)->getKnownChains(), NativeRepliesClient::kName, "restoreScreen");
            static_cast<NativeRepliesProvider*>(self)->restoreScreen(NativeRepliesClient::Restored::fromC(*restored));
        });
        // clang-format on
    }

    static HaylenResult listenEntry(void* self, HaylenString event, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, [&] {
            haylen::core::ContractArguments::requireOwner(owner, NativeRepliesClient::kName, "listen", "owner");
            *result = static_cast<NativeRepliesProvider*>(self)->listen(haylen::core::ContractValues::fromC(event), owner);
        });
        // clang-format on
    }

    static HaylenResult removeListenerEntry(void* self, HaylenHandle listener, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<NativeRepliesProvider*>(self)->removeListener(listener); });
    }

    [[nodiscard]] static const HaylenPlatformNativeRepliesTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeRepliesTable table{.resolve = &NativeRepliesProvider::resolveEntry, .emit = &NativeRepliesProvider::emitEntry, .finishScreen = &NativeRepliesProvider::finishScreenEntry, .restoreScreen = &NativeRepliesProvider::restoreScreenEntry, .listen = &NativeRepliesProvider::listenEntry, .removeListener = &NativeRepliesProvider::removeListenerEntry};
        return table;
    }
};

} // namespace haylen::platform
