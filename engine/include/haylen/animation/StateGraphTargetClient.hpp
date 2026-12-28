// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `6607d6b45ce298dab8ede341e08159808dede84a16814344e1017a16de76a099`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/animation/BoneWeight.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation {

// The client of the interface `haylen.animation.StateGraphTarget`, which calls the table of its provider. What the player of a state graph plays on, which a plugin that animates its characters by itself implements for each of them, such as a runtime of characters of another format. The player asks it for its clips and its time, tells it which clip a state plays and hands it the clips of blend trees with their weights, and the plugin moves the character as it always does, since a player never advances what it plays on.
class StateGraphTargetClient final {
  public:
    // Where the clip that plays stands.
    struct Playback {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_STATE_GRAPH_TARGET_PLAYBACK_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.StateGraphTarget.Playback";

        double time{};
        double elapsed{};
        float cycleDuration{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationStateGraphTargetPlayback toC(const Playback& value) noexcept {
            HaylenAnimationStateGraphTargetPlayback result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.time = value.time;
            result.elapsed = value.elapsed;
            result.cycleDuration = value.cycleDuration;
            return result;
        }
        [[nodiscard]] static Playback fromC(const HaylenAnimationStateGraphTargetPlayback& value) noexcept {
            Playback result;
            result.time = value.time;
            result.elapsed = value.elapsed;
            result.cycleDuration = value.cycleDuration;
            result.next = value.header.next;
            return result;
        }
    };

    // The clip that a state plays, with the fade of the transition that led to it.
    struct Play {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_STATE_GRAPH_TARGET_PLAY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.StateGraphTarget.Play";

        std::string_view clip{};
        double share{};
        float fadeSeconds{};
        std::string_view curve{};
        bool sync{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationStateGraphTargetPlay toC(const Play& value) noexcept {
            HaylenAnimationStateGraphTargetPlay result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.clip = haylen::core::ContractValues::toC(value.clip);
            result.share = value.share;
            result.fadeSeconds = value.fadeSeconds;
            result.curve = haylen::core::ContractValues::toC(value.curve);
            result.sync = value.sync;
            return result;
        }
        [[nodiscard]] static Play fromC(const HaylenAnimationStateGraphTargetPlay& value) noexcept {
            Play result;
            result.clip = haylen::core::ContractValues::fromC(value.clip);
            result.share = value.share;
            result.fadeSeconds = value.fadeSeconds;
            result.curve = haylen::core::ContractValues::fromC(value.curve);
            result.sync = value.sync;
            result.next = value.header.next;
            return result;
        }
    };

    // A clip of the blend trees that play, in one update.
    struct Leaf {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_STATE_GRAPH_TARGET_LEAF_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.StateGraphTarget.Leaf";

        std::uint64_t key{};
        std::string_view clip{};
        float weight{};
        float speed{};
        Loop loop{};
        bool additive{};
        std::span<const HaylenAnimationBoneWeight> mask{};
        bool hasSeek{};
        float seek{};
        bool hasGroup{};
        std::uint64_t group{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationStateGraphTargetLeaf toC(const Leaf& value) noexcept {
            HaylenAnimationStateGraphTargetLeaf result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.key = value.key;
            result.clip = haylen::core::ContractValues::toC(value.clip);
            result.weight = value.weight;
            result.speed = value.speed;
            result.loop = static_cast<std::uint32_t>(value.loop);
            result.additive = value.additive;
            result.mask = value.mask.data();
            result.maskCount = value.mask.size();
            result.hasSeek = value.hasSeek;
            result.seek = value.seek;
            result.hasGroup = value.hasGroup;
            result.group = value.group;
            return result;
        }
        [[nodiscard]] static Leaf fromC(const HaylenAnimationStateGraphTargetLeaf& value) noexcept {
            Leaf result;
            result.key = value.key;
            result.clip = haylen::core::ContractValues::fromC(value.clip);
            result.weight = value.weight;
            result.speed = value.speed;
            result.loop = static_cast<Loop>(value.loop);
            result.additive = value.additive;
            result.mask = value.maskCount == 0 ? std::span<const HaylenAnimationBoneWeight>() : std::span<const HaylenAnimationBoneWeight>(value.mask, value.maskCount);
            result.hasSeek = value.hasSeek;
            result.seek = value.seek;
            result.hasGroup = value.hasGroup;
            result.group = value.group;
            result.next = value.header.next;
            return result;
        }
    };

    // The clips of the blend trees that play, in one update, which stay valid for the call alone.
    struct Blend {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_STATE_GRAPH_TARGET_BLEND_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.StateGraphTarget.Blend";

        std::span<const HaylenAnimationStateGraphTargetLeaf> leaves{};
        float weight{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationStateGraphTargetBlend toC(const Blend& value) noexcept {
            HaylenAnimationStateGraphTargetBlend result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.leaves = value.leaves.data();
            result.leavesCount = value.leaves.size();
            result.weight = value.weight;
            return result;
        }
        [[nodiscard]] static Blend fromC(const HaylenAnimationStateGraphTargetBlend& value) noexcept {
            Blend result;
            result.leaves = value.leavesCount == 0 ? std::span<const HaylenAnimationStateGraphTargetLeaf>() : std::span<const HaylenAnimationStateGraphTargetLeaf>(value.leaves, value.leavesCount);
            result.weight = value.weight;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation.StateGraphTarget";

    StateGraphTargetClient() = default;
    explicit StateGraphTargetClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimationStateGraphTargetTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->hasClip == nullptr) {
            return "the function \"hasClip\"";
        }
        if (table->getDuration == nullptr) {
            return "the function \"getDuration\"";
        }
        if (table->getPlayback == nullptr) {
            return "the function \"getPlayback\"";
        }
        if (table->play == nullptr) {
            return "the function \"play\"";
        }
        if ((table->canBlend == nullptr) != (table->blend == nullptr)) {
            return "all of the functions \"canBlend\" and \"blend\" or none of them";
        }
        return {};
    }

    [[nodiscard]] bool hasClip(std::string_view clip) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->hasClip(self, haylen::core::ContractValues::toC(clip), &result, failure.getError());
        failure.check(code, kName, "hasClip");
        return result;
    }

    [[nodiscard]] bool canBlend() const {
        if (table->canBlend == nullptr) {
            return false;
        }
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->canBlend(self, &result, failure.getError());
        failure.check(code, kName, "canBlend");
        return result;
    }

    [[nodiscard]] float getDuration(std::string_view clip) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDuration(self, haylen::core::ContractValues::toC(clip), &result, failure.getError());
        failure.check(code, kName, "getDuration");
        return result;
    }

    [[nodiscard]] StateGraphTargetClient::Playback getPlayback() const {
        HaylenAnimationStateGraphTargetPlayback result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPlayback(self, &result, failure.getError());
        failure.check(code, kName, "getPlayback");
        return StateGraphTargetClient::Playback::fromC(result);
    }

    void play(const StateGraphTargetClient::Play& options) const {
        const HaylenAnimationStateGraphTargetPlay optionsValue = StateGraphTargetClient::Play::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->play(self, &optionsValue, failure.getError());
        failure.check(code, kName, "play");
    }

    void blend(const StateGraphTargetClient::Blend& blend) const {
        if (table->blend == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The character blends no clips.");
        }
        const HaylenAnimationStateGraphTargetBlend blendValue = StateGraphTargetClient::Blend::toC(blend);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->blend(self, &blendValue, failure.getError());
        failure.check(code, kName, "blend");
    }

  private:
    const HaylenAnimationStateGraphTargetTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation
