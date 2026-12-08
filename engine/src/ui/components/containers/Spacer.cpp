#include "ui/components/containers/Spacer.hpp"

namespace haylen::ui {

math::Vec2 Spacer::measureContent(LayoutContext&, const Constraints&) {
    return {};
}

} // namespace haylen::ui
