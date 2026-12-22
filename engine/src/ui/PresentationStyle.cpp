#include "haylen/ui/PresentationStyle.hpp"

#include "haylen/ui/Presentation.hpp"

namespace haylen::ui {

bool PresentationStyle::isCompact(const Frame& frame) noexcept {
    const float formWidth = Presentation::kSheetWidth + Presentation::kSheetMargin * 2.0F;
    const bool narrow = frame.safe.width < formWidth || frame.safe.width * frame.pointsPerUnit < formWidth * Scaling::kPointsPerUnit;
    return narrow || frame.safe.height < Presentation::kSheetMargin * 4.0F;
}

} // namespace haylen::ui
