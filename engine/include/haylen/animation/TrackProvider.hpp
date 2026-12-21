// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `b7d24b30dec9efb0293ac04e0edb1239ecd77a2721d9ed6965dbedfdd4cde8b2`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/animation/TrackClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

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

    [[nodiscard]] static const HaylenAnimationTrackTable& getTable() noexcept {
        static constexpr HaylenAnimationTrackTable table{.apply = &TrackProvider::applyEntry};
        return table;
    }
};

} // namespace haylen::animation
