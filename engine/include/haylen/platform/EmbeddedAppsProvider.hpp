// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c1880dab5ebf4c6e1db72477cc187d422306c79a86afe134f9f3b6c4a9bbd5b9`.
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
#include "haylen/io/PackageClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/EmbeddedAppsClient.hpp"
#include "haylen/platform/EventQueueClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.EmbeddedApps`, whose object fills the table of the contract with the functions of the class.
class EmbeddedAppsProvider {
  public:
    virtual ~EmbeddedAppsProvider() = default;

    EmbeddedAppsProvider(const EmbeddedAppsProvider&) = delete;
    EmbeddedAppsProvider& operator=(const EmbeddedAppsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EmbeddedAppsClient getClient() noexcept {
        return EmbeddedAppsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EmbeddedAppsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EmbeddedAppsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] EmbeddedAppsClient getInner() const noexcept {
        return EmbeddedAppsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual HaylenHandle open(const EmbeddedAppsClient::Options& options, HaylenCallback listener, HaylenOwner owner) = 0;
    virtual void start(HaylenHandle app) = 0;
    virtual void stop(HaylenHandle app) = 0;
    virtual void restart(HaylenHandle app) = 0;
    virtual void pause(HaylenHandle app) = 0;
    virtual void resume(HaylenHandle app) = 0;
    virtual void setSurface(HaylenHandle app, const EmbeddedAppsClient::Surface& surface) = 0;
    virtual void focus(HaylenHandle app) = 0;
    virtual void blur(HaylenHandle app) = 0;
    virtual void setPlacement(HaylenHandle app, haylen::math::Rect2D area) = 0;
    virtual void postInput(HaylenHandle app, const EventQueueClient::Event& event) = 0;
    virtual void send(HaylenHandle app, std::string_view name, std::string_view data) = 0;
    [[nodiscard]] virtual EmbeddedAppsClient::State getState(HaylenHandle app) = 0;
    [[nodiscard]] virtual HaylenHandle getTexture(HaylenHandle app, HaylenOwner owner) = 0;
    virtual void close(HaylenHandle app) = 0;

  protected:
    EmbeddedAppsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult openEntry(void* self, const HaylenPlatformEmbeddedAppsOptions* options, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "open", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_EMBEDDED_APPS_OPTIONS_TYPE, "haylen.platform.EmbeddedApps.Options"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_PLATFORM_EMBEDDED_APPS_OPTIONS_TYPE) {
                haylen::core::ContractArguments::release<haylen::io::PackageClient>(options->package);
                static_cast<EmbeddedAppsProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(listener);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<EmbeddedAppsProvider*>(self)->getKnownChains(), EmbeddedAppsClient::kName, "open");
            haylen::core::ContractArguments::requireWholeOrNone<haylen::io::PackageClient>(options->package, EmbeddedAppsClient::kName, "open", "options.package");
            const auto optionsValue = EmbeddedAppsClient::Options::fromC(*options);
            handed.pass();
            *result = static_cast<EmbeddedAppsProvider*>(self)->open(optionsValue, listener, owner);
        });
        // clang-format on
    }

    static HaylenResult startEntry(void* self, HaylenHandle app, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "start", {}}, [&] { static_cast<EmbeddedAppsProvider*>(self)->start(app); });
    }

    static HaylenResult stopEntry(void* self, HaylenHandle app, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "stop", {}}, [&] { static_cast<EmbeddedAppsProvider*>(self)->stop(app); });
    }

    static HaylenResult restartEntry(void* self, HaylenHandle app, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "restart", {}}, [&] { static_cast<EmbeddedAppsProvider*>(self)->restart(app); });
    }

    static HaylenResult pauseEntry(void* self, HaylenHandle app, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "pause", {}}, [&] { static_cast<EmbeddedAppsProvider*>(self)->pause(app); });
    }

    static HaylenResult resumeEntry(void* self, HaylenHandle app, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "resume", {}}, [&] { static_cast<EmbeddedAppsProvider*>(self)->resume(app); });
    }

    static HaylenResult setSurfaceEntry(void* self, HaylenHandle app, const HaylenPlatformEmbeddedAppsSurface* surface, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "setSurface", {{surface == nullptr ? nullptr : &surface->header, HAYLEN_PLATFORM_EMBEDDED_APPS_SURFACE_TYPE, "haylen.platform.EmbeddedApps.Surface"}}}, [&] {
            haylen::core::ContractChain::requireKnown(surface->header.next, static_cast<EmbeddedAppsProvider*>(self)->getKnownChains(), EmbeddedAppsClient::kName, "setSurface");
            static_cast<EmbeddedAppsProvider*>(self)->setSurface(app, EmbeddedAppsClient::Surface::fromC(*surface));
        });
        // clang-format on
    }

    static HaylenResult focusEntry(void* self, HaylenHandle app, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "focus", {}}, [&] { static_cast<EmbeddedAppsProvider*>(self)->focus(app); });
    }

    static HaylenResult blurEntry(void* self, HaylenHandle app, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "blur", {}}, [&] { static_cast<EmbeddedAppsProvider*>(self)->blur(app); });
    }

    static HaylenResult setPlacementEntry(void* self, HaylenHandle app, HaylenRect area, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "setPlacement", {}}, [&] { static_cast<EmbeddedAppsProvider*>(self)->setPlacement(app, haylen::core::ContractValues::fromC(area)); });
    }

    static HaylenResult postInputEntry(void* self, HaylenHandle app, const HaylenPlatformEventQueueEvent* event, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "postInput", {{event == nullptr ? nullptr : &event->header, HAYLEN_PLATFORM_EVENT_QUEUE_EVENT_TYPE, "haylen.platform.EventQueue.Event"}}}, [&] {
            haylen::core::ContractChain::requireKnown(event->header.next, static_cast<EmbeddedAppsProvider*>(self)->getKnownChains(), EmbeddedAppsClient::kName, "postInput");
            static_cast<EmbeddedAppsProvider*>(self)->postInput(app, EventQueueClient::Event::fromC(*event));
        });
        // clang-format on
    }

    static HaylenResult sendEntry(void* self, HaylenHandle app, HaylenString name, HaylenString data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "send", {}}, [&] { static_cast<EmbeddedAppsProvider*>(self)->send(app, haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle app, HaylenPlatformEmbeddedAppsState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "getState", {}}, [&] { *result = EmbeddedAppsClient::State::toC(static_cast<EmbeddedAppsProvider*>(self)->getState(app)); });
    }

    static HaylenResult getTextureEntry(void* self, HaylenHandle app, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "getTexture", {}}, [&] { *result = static_cast<EmbeddedAppsProvider*>(self)->getTexture(app, owner); });
    }

    static HaylenResult closeEntry(void* self, HaylenHandle app, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EmbeddedAppsClient::kName, "close", {}}, [&] { static_cast<EmbeddedAppsProvider*>(self)->close(app); });
    }

    [[nodiscard]] static const HaylenPlatformEmbeddedAppsTable& getTable() noexcept {
        static constexpr HaylenPlatformEmbeddedAppsTable table{.open = &EmbeddedAppsProvider::openEntry, .start = &EmbeddedAppsProvider::startEntry, .stop = &EmbeddedAppsProvider::stopEntry, .restart = &EmbeddedAppsProvider::restartEntry, .pause = &EmbeddedAppsProvider::pauseEntry, .resume = &EmbeddedAppsProvider::resumeEntry, .setSurface = &EmbeddedAppsProvider::setSurfaceEntry, .focus = &EmbeddedAppsProvider::focusEntry, .blur = &EmbeddedAppsProvider::blurEntry, .setPlacement = &EmbeddedAppsProvider::setPlacementEntry, .postInput = &EmbeddedAppsProvider::postInputEntry, .send = &EmbeddedAppsProvider::sendEntry, .getState = &EmbeddedAppsProvider::getStateEntry, .getTexture = &EmbeddedAppsProvider::getTextureEntry, .close = &EmbeddedAppsProvider::closeEntry};
        return table;
    }
};

} // namespace haylen::platform
