#include "gpu/FrameCapture.hpp"

#include <stdexcept>
#include <string>

namespace haylen::gpu {

Device::CaptureSupport FrameCapture::getSupport() const {
    if (!tool) {
        return {.tool = Device::CaptureTool::None, .missing = std::string(missing)};
    }

    return {.tool = tool->getKind(), .missing = {}};
}

void FrameCapture::begin(FrameRules& rules, const std::filesystem::path& path) {
    rules.requireNoPass();
    if (!tool) {
        throw std::logic_error(std::string(missing));
    }

    rules.beginCapture();
    try {
        tool->start(path);
    } catch (...) {
        rules.endCapture();
        throw;
    }
}

std::filesystem::path FrameCapture::end(FrameRules& rules) {
    rules.endCapture();
    return tool->finish();
}

} // namespace haylen::gpu
