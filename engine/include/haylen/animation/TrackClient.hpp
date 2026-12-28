// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `455c66f4ab64d29218d751da3f780e4c90fe2b89c15527c4b64735a84405e8d6`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::animation {

// The client of the interface `haylen.animation.Track`, which calls the table of its provider. A track that a plugin adds by name, whose keys the clips of characters carry for the targets that the plugin reads, such as the glow of an aura or the volume of a sound. An animator hands the track the value of each of its targets once in every update, mixed from its clips, its layers and its crossfades and blended toward the rest of the target where they leave it unkeyed, as the engine mixes the bones toward their bind pose.
class TrackClient final {
  public:
    // The value of one target of the track that an animator reached in an update, which stays valid for the call alone.
    struct Sample {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_TRACK_SAMPLE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.Track.Sample";

        std::uint64_t tree{};
        std::uint64_t node{};
        std::string_view target{};
        haylen::math::Vec4 value{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationTrackSample toC(const Sample& value) noexcept {
            HaylenAnimationTrackSample result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tree = value.tree;
            result.node = value.node;
            result.target = haylen::core::ContractValues::toC(value.target);
            result.value = haylen::core::ContractValues::toC(value.value);
            return result;
        }
        [[nodiscard]] static Sample fromC(const HaylenAnimationTrackSample& value) noexcept {
            Sample result;
            result.tree = value.tree;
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->apply == nullptr) {
            return "the function \"apply\"";
        }
        if (table->getRest == nullptr) {
            return "the function \"getRest\"";
        }
        return {};
    }

    void apply(const TrackClient::Sample& sample) const {
        const HaylenAnimationTrackSample sampleValue = TrackClient::Sample::toC(sample);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->apply(self, &sampleValue, failure.getError());
        failure.check(code, kName, "apply");
    }

    [[nodiscard]] haylen::math::Vec4 getRest(std::uint64_t tree, std::uint64_t node, std::string_view target) const {
        HaylenVec4 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getRest(self, tree, node, haylen::core::ContractValues::toC(target), &result, failure.getError());
        failure.check(code, kName, "getRest");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenAnimationTrackTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation
