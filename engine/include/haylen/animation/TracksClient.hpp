// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `e0499e618104e51ca1a9a892b7fe5a211febbf13e95140a7a5527dfdb4051a68`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/animation/TrackClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation {

// The client of the service `haylen.animation.Tracks`, which calls the table of its provider. The tracks that plugins add by name, which the clips of characters key under the name of the track.
class TracksClient final {
  public:
    static constexpr std::string_view kName = "haylen.animation.Tracks";

    TracksClient() = default;
    explicit TracksClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimationTracksTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, TrackClient track, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), track.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle track) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, track, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] TrackClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<TrackClient>(result, kName, "find");
        return TrackClient(result);
    }

  private:
    const HaylenAnimationTracksTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation
