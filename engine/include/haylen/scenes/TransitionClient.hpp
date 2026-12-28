// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `ae68b0c8f7965accc12156430500055b2ca650b81b01e6928195d2b7059d6fe4`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/PixelFormat.hpp"

namespace haylen::scenes {

// The client of the interface `haylen.scenes.Transition`, which calls the table of its provider. A transition that its maker built whole, the effect that draws it with the easing curve of its progress, such as a transition of a plugin or of scripts. The service renders the scenes before and after the change into two images and asks the transition to draw them over the frame.
class TransitionClient final {
  public:
    // What a transition needs from the change that plays it.
    struct Needs {
        static constexpr std::uint64_t kType = HAYLEN_SCENES_TRANSITION_NEEDS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.scenes.Transition.Needs";

        float switchProgress{};
        float exitProgress{};
        bool depth{};
        haylen::gpu::PixelFormat depthFormat{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesTransitionNeeds toC(const Needs& value) noexcept {
            HaylenScenesTransitionNeeds result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.switchProgress = value.switchProgress;
            result.exitProgress = value.exitProgress;
            result.depth = value.depth;
            result.depthFormat = static_cast<std::uint32_t>(value.depthFormat);
            return result;
        }
        [[nodiscard]] static Needs fromC(const HaylenScenesTransitionNeeds& value) noexcept {
            Needs result;
            result.switchProgress = value.switchProgress;
            result.exitProgress = value.exitProgress;
            result.depth = value.depth;
            result.depthFormat = static_cast<haylen::gpu::PixelFormat>(value.depthFormat);
            result.next = value.header.next;
            return result;
        }
    };

    // What a transition draws in one frame. The handles belong to the engine, stay the same while the images do and go stale once the transition is released.
    struct Frames {
        static constexpr std::uint64_t kType = HAYLEN_SCENES_TRANSITION_FRAMES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.scenes.Transition.Frames";

        HaylenHandle outgoing{};
        HaylenHandle incoming{};
        float progress{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesTransitionFrames toC(const Frames& value) noexcept {
            HaylenScenesTransitionFrames result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outgoing = value.outgoing;
            result.incoming = value.incoming;
            result.progress = value.progress;
            return result;
        }
        [[nodiscard]] static Frames fromC(const HaylenScenesTransitionFrames& value) noexcept {
            Frames result;
            result.outgoing = value.outgoing;
            result.incoming = value.incoming;
            result.progress = value.progress;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.scenes.Transition";

    TransitionClient() = default;
    explicit TransitionClient(HaylenObject object) noexcept : table(static_cast<const HaylenScenesTransitionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getNeeds == nullptr) {
            return "the function \"getNeeds\"";
        }
        if (table->ease == nullptr) {
            return "the function \"ease\"";
        }
        if (table->render == nullptr) {
            return "the function \"render\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] TransitionClient::Needs getNeeds() const {
        HaylenScenesTransitionNeeds result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNeeds(self, &result, failure.getError());
        failure.check(code, kName, "getNeeds");
        return TransitionClient::Needs::fromC(result);
    }

    [[nodiscard]] float ease(float progress) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->ease(self, progress, &result, failure.getError());
        failure.check(code, kName, "ease");
        return result;
    }

    void render(const TransitionClient::Frames& frames) const {
        const HaylenScenesTransitionFrames framesValue = TransitionClient::Frames::toC(frames);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->render(self, &framesValue, failure.getError());
        failure.check(code, kName, "render");
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenScenesTransitionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
