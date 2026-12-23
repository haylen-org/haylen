#include "haylen/3d/graphics/DynamicResolution3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace haylen::graphics3d {

void DynamicResolution3D::Options::check() const {
    if (budget && !(std::isfinite(*budget) && *budget > 0.0F)) {
        throw std::invalid_argument("The budget of the dynamic resolution must be a finite number of seconds above 0, such as 0.014.");
    }

    if (!(minimum >= 0.25F && minimum <= 1.0F)) {
        throw std::invalid_argument("The smallest scale of the dynamic resolution must be a number from 0.25 to 1.");
    }
}

void DynamicResolution3D::start(const Options& value) {
    value.check();
    options = value;
    change(std::max(scale, value.minimum));
}

void DynamicResolution3D::stop() noexcept {
    options.reset();
    change(1.0F);
}

void DynamicResolution3D::addFrame(const gpu::Device::GpuFrameTime& time, double interval) noexcept {
    if (!options || time.frame == heardFrame) {
        return;
    }

    // The device that replaces a lost one counts its frames from the start, and every one of them draws at the scale of now.
    if (time.frame < heardFrame) {
        staleFrame = 0;
    }

    heardFrame = time.frame;
    if (heardFrame <= staleFrame) {
        return;
    }

    const double budget = options->budget ? static_cast<double>(*options->budget) : interval * kBudgetShare;
    const double load = time.seconds / budget;

    // The least load of the slow frames tells what every one of them needed, so a spike among them never lowers the scale further.
    leastLoad = slowFrames > 0 ? std::min(leastLoad, load) : load;
    slowFrames = load > 1.0 ? slowFrames + 1 : 0;
    if (slowFrames >= kSlowFrames && scale > options->minimum) {
        const double wanted = static_cast<double>(scale) * std::sqrt(kAim / leastLoad);
        const float stepped = static_cast<float>(std::floor(wanted / static_cast<double>(kStep))) * kStep;
        change(std::max(stepped, options->minimum));
        return;
    }

    // The larger scale fits when the budget holds the whole time of the frame grown by its pixels, although a part of that time, such as the shadows, stays the same.
    const float next = std::min(1.0F, (std::floor((scale / kStep) + 0.01F) + 1.0F) * kStep);
    const double growth = static_cast<double>(next) / static_cast<double>(scale);
    fastFrames = scale < 1.0F && load * growth * growth < kAim ? fastFrames + 1 : 0;
    if (fastFrames >= kFastFrames) {
        change(next);
    }
}

void DynamicResolution3D::change(float value) noexcept {
    if (value != scale) {
        staleFrame = heardFrame + kLateFrames;
    }

    scale = value;
    slowFrames = 0;
    fastFrames = 0;
}

} // namespace haylen::graphics3d
