// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `50a8c3a0d49d4f2d076678b50acd0cdd2166f95f35d01d6a9a15583ce7127109`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/animation/TrackClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::animation {

// The base of an implementation of `haylen.animation.Track`, whose object fills the table of the contract with the functions of the class.
class TrackProvider {
  public:
    virtual ~TrackProvider() = default;

    TrackProvider(const TrackProvider&) = delete;
    TrackProvider& operator=(const TrackProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TrackClient getClient() noexcept {
        return TrackClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TrackProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TrackProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void apply(const TrackClient::Sample& sample) = 0;
    [[nodiscard]] virtual haylen::math::Vec4 getRest(std::uint64_t /*tree*/, std::uint64_t /*node*/, std::string_view /*target*/) {
        return {};
    }

  protected:
    TrackProvider() = default;

  private:
    static HaylenResult applyEntry(void* self, const HaylenAnimationTrackSample* sample, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackClient::kName, "apply", {{sample == nullptr ? nullptr : &sample->header, HAYLEN_ANIMATION_TRACK_SAMPLE_TYPE, "haylen.animation.Track.Sample"}}}, [&] {
            haylen::core::ContractChain::requireKnown(sample->header.next, static_cast<TrackProvider*>(self)->getKnownChains(), TrackClient::kName, "apply");
            static_cast<TrackProvider*>(self)->apply(TrackClient::Sample::fromC(*sample));
        });
        // clang-format on
    }

    static HaylenResult getRestEntry(void* self, uint64_t tree, uint64_t node, HaylenString target, HaylenVec4* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TrackClient::kName, "getRest", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<TrackProvider*>(self)->getRest(tree, node, haylen::core::ContractValues::fromC(target))); });
    }

    [[nodiscard]] static const HaylenAnimationTrackTable& getTable() noexcept {
        static constexpr HaylenAnimationTrackTable table{.apply = &TrackProvider::applyEntry, .getRest = &TrackProvider::getRestEntry};
        return table;
    }
};

} // namespace haylen::animation
