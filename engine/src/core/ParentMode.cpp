#include "core/ParentMode.hpp"

#include <memory>

namespace haylen::core {

std::function<ProcessMode()> ParentMode::follow(ProcessModeSourceClient source) {
    if (!source.isPresent()) {
        return {};
    }

    const auto held = std::make_shared<const Held>(source);
    return [held] { return held->getProcessMode(); };
}

ParentMode::Held::~Held() {
    source.release();
}

} // namespace haylen::core
