#include "ui/ContractPresentationStyle.hpp"

#include <format>
#include <stdexcept>
#include <string>

#include "haylen/core/EnumNames.hpp"
#include "haylen/ui/Presentation.hpp"

namespace haylen::ui {

PresentationStyle::Traits ContractPresentationStyle::toTraits(const PresentationStyleClient::Traits& described) {
    Traits result{.modeless = described.modeless, .anchored = described.anchored};
    if (!described.effect.empty()) {
        result.transition.effect = std::string(described.effect);
    }

    if (described.duration > 0.0F) {
        result.transition.duration = described.duration;
    }

    return result;
}

PresentationStyleClient::Frame ContractPresentationStyle::toFrame(const Presentation& presentation, const Frame& frame) {
    const Presentation::Options& options = presentation.getOptions();
    return {
        .display = frame.display,
        .safe = frame.safe,
        .pointsPerUnit = frame.pointsPerUnit,
        .radius = frame.radius,
        .contentHeight = frame.contentHeight,
        .anchored = frame.anchor.has_value(),
        .anchor = frame.anchor.value_or(math::Rect2D{}),
        .rightToLeft = frame.rightToLeft,
        .compact = frame.compact,
        .offset = frame.offset,
        .top = frame.top,
        .highest = frame.highest,
        .lowest = frame.lowest,
        .modal = options.modal,
        .width = options.width.value_or(0.0F),
        .maxWidth = options.maxWidth,
        .maxHeight = options.maxHeight,
        .grabber = presentation.hasGrabber(),
    };
}

std::string ContractPresentationStyle::adapt(const Presentation& presentation, const Frame& frame) const {
    return std::string(style.adapt(toFrame(presentation, frame)));
}

PresentationStyle::Layout ContractPresentationStyle::layout(const Presentation& presentation, const Frame& frame) const {
    const PresentationStyleClient::Layout answer = style.layout(toFrame(presentation, frame));
    if (!core::EnumNames<PresentationStyleClient::Drag>::indexOf(answer.drag)) {
        throw std::invalid_argument(std::format("The presentation style \"{}\" answered a layout with a drag that the contract does not describe.", presentation.getStyle()));
    }

    Layout result{
        .area = answer.area,
        .surface = answer.surface,
        .radii = {answer.radii.x, answer.radii.y, answer.radii.z, answer.radii.w},
        .grabber = answer.grabber,
        .arrowUp = answer.arrowUp,
        .behindScale = answer.behindScale,
        .backdrop = answer.backdrop,
        .shadow = answer.shadow,
        .background = answer.background,
        .drag = core::EnumNames<Drag>::fromName(core::EnumNames<PresentationStyleClient::Drag>::name(answer.drag)).value(),
    };
    if (answer.arrow) {
        result.arrow = answer.arrowTip;
    }

    return result;
}

} // namespace haylen::ui
