// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `8cb33a45b1bb23e2e0eeb44fdaf5c3395d00148c2367fafdd2f6c31c7c4b3eb8`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/PixelFormat.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::scenes {

// The client of the interface `haylen.scenes.Transition`, which calls the table of its provider. A transition that its maker built whole, the effect that draws it with the easing curve of its progress, such as a transition of a plugin or of scripts. The service renders the scenes before and after the change into two images and asks the transition to draw them over the frame.
class TransitionClient final {
  public:
    // One of the two images of a transition.
    enum class Image : std::uint32_t {
        Outgoing,
        Incoming,
    };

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

    // How an image of a transition shows on the screen as a whole, which the native views of its scenes follow, since they lie over the images. The rectangles count in the size of the visible area of the screen, from 0 to 1, so an image that fills it lies at 0, 0 with the size 1, 1.
    struct Placement {
        static constexpr std::uint64_t kType = HAYLEN_SCENES_TRANSITION_PLACEMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.scenes.Transition.Placement";

        bool visible{};
        haylen::math::Rect2D area{};
        haylen::math::Rect2D shown{};
        float opacity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesTransitionPlacement toC(const Placement& value) noexcept {
            HaylenScenesTransitionPlacement result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.visible = value.visible;
            result.area = haylen::core::ContractValues::toC(value.area);
            result.shown = haylen::core::ContractValues::toC(value.shown);
            result.opacity = value.opacity;
            return result;
        }
        [[nodiscard]] static Placement fromC(const HaylenScenesTransitionPlacement& value) noexcept {
            Placement result;
            result.visible = value.visible;
            result.area = haylen::core::ContractValues::fromC(value.area);
            result.shown = haylen::core::ContractValues::fromC(value.shown);
            result.opacity = value.opacity;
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

    [[nodiscard]] TransitionClient::Placement getPlacement(TransitionClient::Image image, float progress) const {
        if (table->getPlacement == nullptr) {
            return {};
        }
        HaylenScenesTransitionPlacement result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPlacement(self, static_cast<std::uint32_t>(image), progress, &result, failure.getError());
        failure.check(code, kName, "getPlacement");
        return TransitionClient::Placement::fromC(result);
    }

  private:
    const HaylenScenesTransitionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes

namespace haylen::core {

template <> struct EnumNames<haylen::scenes::TransitionClient::Image> : EnumTable<haylen::scenes::TransitionClient::Image> {
    static constexpr std::array<Entry, 2> kNames{{{"outgoing", Value::Outgoing}, {"incoming", Value::Incoming}}};
};

} // namespace haylen::core
