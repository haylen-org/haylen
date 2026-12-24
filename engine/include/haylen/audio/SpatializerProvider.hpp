// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `abcb5c805a075a08dd40b9a83c5585af3ac8d8b57776d77892b2468511fd4483`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Spatializer`, whose object fills the table of the contract with the functions of the class.
class SpatializerProvider {
  public:
    virtual ~SpatializerProvider() = default;

    SpatializerProvider(const SpatializerProvider&) = delete;
    SpatializerProvider& operator=(const SpatializerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SpatializerClient getClient() noexcept {
        return SpatializerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SpatializerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SpatializerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual SpatializerClient::SpatialMix spatialize(const SpatializerClient::Listener& listener, const SpatializerClient::Emitter& emitter, haylen::math::Vec3 velocity, const SpatializerClient::Spatialization& settings) = 0;

  protected:
    SpatializerProvider() = default;

  private:
    static HaylenResult spatializeEntry(void* self, const HaylenAudioSpatializerListener* listener, const HaylenAudioSpatializerEmitter* emitter, HaylenVec3 velocity, const HaylenAudioSpatializerSpatialization* settings, HaylenAudioSpatializerSpatialMix* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpatializerClient::kName, "spatialize", {{listener == nullptr ? nullptr : &listener->header, HAYLEN_AUDIO_SPATIALIZER_LISTENER_TYPE, "haylen.audio.Spatializer.Listener"}, {emitter == nullptr ? nullptr : &emitter->header, HAYLEN_AUDIO_SPATIALIZER_EMITTER_TYPE, "haylen.audio.Spatializer.Emitter"}, {settings == nullptr ? nullptr : &settings->header, HAYLEN_AUDIO_SPATIALIZER_SPATIALIZATION_TYPE, "haylen.audio.Spatializer.Spatialization"}}}, [&] {
            haylen::core::ContractChain::requireKnown(listener->header.next, static_cast<SpatializerProvider*>(self)->getKnownChains(), SpatializerClient::kName, "spatialize");
            haylen::core::ContractChain::requireKnown(emitter->header.next, static_cast<SpatializerProvider*>(self)->getKnownChains(), SpatializerClient::kName, "spatialize");
            haylen::core::ContractChain::requireKnown(settings->header.next, static_cast<SpatializerProvider*>(self)->getKnownChains(), SpatializerClient::kName, "spatialize");
            *result = SpatializerClient::SpatialMix::toC(static_cast<SpatializerProvider*>(self)->spatialize(SpatializerClient::Listener::fromC(*listener), SpatializerClient::Emitter::fromC(*emitter), haylen::core::ContractValues::fromC(velocity), SpatializerClient::Spatialization::fromC(*settings)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAudioSpatializerTable& getTable() noexcept {
        static constexpr HaylenAudioSpatializerTable table{.spatialize = &SpatializerProvider::spatializeEntry};
        return table;
    }
};

} // namespace haylen::audio
