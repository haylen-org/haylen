// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `d932d3f0983be999143ea55a763eae79021bc8821ddbb31f0ad37ca70814a24e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::animation {

// The client of the interface `haylen.animation.Track`, which calls the table of its provider. A track that a plugin adds by name, whose keys the clips of characters carry for the targets that the plugin reads, such as the glow of an aura or the volume of a sound. An animator hands the track the value of each of its targets once in every update, mixed from its clips, its layers and its crossfades as the engine mixes the values of the bones.
class TrackClient final {
  public:
    // The value of one target of the track that an animator reached in an update, which stays valid for the call alone.
    struct Sample {
        std::uint64_t node{};
        std::string_view target{};
        haylen::math::Vec4 value{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationTrackSample toC(const Sample& value) noexcept {
            HaylenAnimationTrackSample result{};
            result.header.type = HAYLEN_ANIMATION_TRACK_SAMPLE_TYPE;
            result.header.next = value.next;
            result.node = value.node;
            result.target = haylen::core::ContractValues::toC(value.target);
            result.value = haylen::core::ContractValues::toC(value.value);
            return result;
        }
        [[nodiscard]] static Sample fromC(const HaylenAnimationTrackSample& value) noexcept {
            Sample result;
            result.node = value.node;
            result.target = haylen::core::ContractValues::fromC(value.target);
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation.Track";

    TrackClient() = default;
    explicit TrackClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimationTrackTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void apply(const TrackClient::Sample& sample) const {
        const HaylenAnimationTrackSample sampleValue = TrackClient::Sample::toC(sample);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->apply(self, &sampleValue, failure.getError());
        failure.check(code, kName, "apply");
    }

  private:
    const HaylenAnimationTrackTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation
