// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `112a4e1a762a3ca9fb3d7618e42dfcac22240a1b6ea1b32913ccbf59418760e5`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/animation/Timelines3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation3d {

// The base of an implementation of `haylen.animation3d.Timelines3D`, whose object fills the table of the contract with the functions of the class.
class Timelines3DProvider {
  public:
    virtual ~Timelines3DProvider() = default;

    Timelines3DProvider(const Timelines3DProvider&) = delete;
    Timelines3DProvider& operator=(const Timelines3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Timelines3DClient getClient() noexcept {
        return Timelines3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Timelines3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Timelines3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Timelines3DClient getInner() const noexcept {
        return Timelines3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Timelines3DClient::Options& options) = 0;
    virtual void replace(HaylenHandle timeline, const Timelines3DClient::Options& options) = 0;
    [[nodiscard]] virtual Timelines3DClient::Info getInfo(HaylenHandle timeline) = 0;
    virtual void getClips(HaylenHandle timeline, HaylenSink clips) = 0;
    virtual void getCameras(HaylenHandle timeline, HaylenSink cameras) = 0;
    virtual void getSounds(HaylenHandle timeline, HaylenSink sounds) = 0;
    virtual void getEvents(HaylenHandle timeline, HaylenSink events) = 0;
    virtual void getProperties(HaylenHandle timeline, HaylenSink properties) = 0;
    virtual void getKeys(HaylenHandle timeline, std::uint32_t property, HaylenSink keys) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle timeline) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle timeline) = 0;

  protected:
    Timelines3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAnimation3DTimelines3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION3D_TIMELINES3D_OPTIONS_TYPE, "haylen.animation3d.Timelines3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Timelines3DProvider*>(self)->getKnownChains(), Timelines3DClient::kName, "create");
            *result = static_cast<Timelines3DProvider*>(self)->create(owner, Timelines3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult replaceEntry(void* self, HaylenHandle timeline, const HaylenAnimation3DTimelines3DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "replace", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION3D_TIMELINES3D_OPTIONS_TYPE, "haylen.animation3d.Timelines3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Timelines3DProvider*>(self)->getKnownChains(), Timelines3DClient::kName, "replace");
            static_cast<Timelines3DProvider*>(self)->replace(timeline, Timelines3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getInfoEntry(void* self, HaylenHandle timeline, HaylenAnimation3DTimelines3DInfo* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "getInfo", {}}, [&] { *result = Timelines3DClient::Info::toC(static_cast<Timelines3DProvider*>(self)->getInfo(timeline)); });
    }

    static HaylenResult getClipsEntry(void* self, HaylenHandle timeline, HaylenSink clips, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "getClips", {}}, [&] { static_cast<Timelines3DProvider*>(self)->getClips(timeline, clips); });
    }

    static HaylenResult getCamerasEntry(void* self, HaylenHandle timeline, HaylenSink cameras, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "getCameras", {}}, [&] { static_cast<Timelines3DProvider*>(self)->getCameras(timeline, cameras); });
    }

    static HaylenResult getSoundsEntry(void* self, HaylenHandle timeline, HaylenSink sounds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "getSounds", {}}, [&] { static_cast<Timelines3DProvider*>(self)->getSounds(timeline, sounds); });
    }

    static HaylenResult getEventsEntry(void* self, HaylenHandle timeline, HaylenSink events, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "getEvents", {}}, [&] { static_cast<Timelines3DProvider*>(self)->getEvents(timeline, events); });
    }

    static HaylenResult getPropertiesEntry(void* self, HaylenHandle timeline, HaylenSink properties, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "getProperties", {}}, [&] { static_cast<Timelines3DProvider*>(self)->getProperties(timeline, properties); });
    }

    static HaylenResult getKeysEntry(void* self, HaylenHandle timeline, uint32_t property, HaylenSink keys, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "getKeys", {}}, [&] { static_cast<Timelines3DProvider*>(self)->getKeys(timeline, property, keys); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle timeline, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Timelines3DProvider*>(self)->getInstance(timeline); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Timelines3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle timeline, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Timelines3DClient::kName, "release", {}}, [&] { static_cast<Timelines3DProvider*>(self)->release(timeline); });
    }

    [[nodiscard]] static const HaylenAnimation3DTimelines3DTable& getTable() noexcept {
        static constexpr HaylenAnimation3DTimelines3DTable table{.create = &Timelines3DProvider::createEntry, .replace = &Timelines3DProvider::replaceEntry, .getInfo = &Timelines3DProvider::getInfoEntry, .getClips = &Timelines3DProvider::getClipsEntry, .getCameras = &Timelines3DProvider::getCamerasEntry, .getSounds = &Timelines3DProvider::getSoundsEntry, .getEvents = &Timelines3DProvider::getEventsEntry, .getProperties = &Timelines3DProvider::getPropertiesEntry, .getKeys = &Timelines3DProvider::getKeysEntry, .getInstance = &Timelines3DProvider::getInstanceEntry, .fromInstance = &Timelines3DProvider::fromInstanceEntry, .release = &Timelines3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::animation3d
