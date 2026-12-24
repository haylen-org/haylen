#include "graphics/CaptureRequest.hpp"

#include <exception>
#include <stdexcept>
#include <utility>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::graphics {

void CaptureRequest::begin(gpu::Device& gpu, int frames, const std::filesystem::path& path, Device::CaptureCallback done) {
    if (frames < 1) {
        throw std::invalid_argument("A capture records at least 1 frame.");
    }

    if (pending) {
        throw std::logic_error("A GPU capture is already recording. Wait for it to end before capturing again.");
    }

    gpu::Device::CaptureSupport support = gpu.getCaptureSupport();
    if (support.tool == gpu::CaptureTool::None) {
        throw std::runtime_error(std::move(support.missing));
    }

    gpu.beginCapture(path);
    pending = Pending{.framesLeft = frames, .done = std::move(done)};
}

// The callback runs once the capture is over, so it may start another one.
void CaptureRequest::process(gpu::Device& gpu) {
    if (!pending || --pending->framesLeft > 0) {
        return;
    }

    Device::CaptureCallback done = std::move(pending->done);
    pending.reset();

    std::filesystem::path path;
    try {
        path = gpu.endCapture();
    } catch (const std::exception& error) {
        done(core::Failure::from(error));
        return;
    }

    done(std::move(path));
}

void CaptureRequest::cancel(gpu::Device& gpu) noexcept {
    static_cast<void>(abandon(gpu));
}

void CaptureRequest::fail(gpu::Device& gpu, const std::string& reason) {
    if (const Device::CaptureCallback done = abandon(gpu)) {
        done(core::Failure{.message = reason});
    }
}

Device::CaptureCallback CaptureRequest::abandon(gpu::Device& gpu) noexcept {
    if (!pending) {
        return {};
    }

    Device::CaptureCallback done = std::move(pending->done);
    pending.reset();
    try {
        static_cast<void>(gpu.endCapture());
    } catch (const std::exception& error) {
        core::Log::warning("The GPU capture that stopped before its last frame failed to end: {}", core::ExceptionText::describe(error));
    }

    return done;
}

} // namespace haylen::graphics
