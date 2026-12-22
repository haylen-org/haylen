#include "audio/LentTap.hpp"

#include <span>
#include <utility>

#include "varn/dataview/DataView.h"

namespace haylen::audio {

LentTap::LentTap(std::shared_ptr<Tap> lent) noexcept : tap(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
TapClient LentTap::lend(std::shared_ptr<Tap> tap) {
    auto* lent = new LentTap(std::move(tap));
    return lent->getClient();
}

// The tap moves whole frames only, so the part of the view beyond the last whole frame stays as it was.
std::uint64_t LentTap::read(varn_dataview* target) noexcept {
    const varn::dataview::DataView view = varn::dataview::DataView::share(target);
    const std::span<float> samples(reinterpret_cast<float*>(view.data()), view.size() / sizeof(float));
    return tap->read(samples);
}

std::uint64_t LentTap::getDroppedFrames() noexcept {
    return tap->getDroppedFrames();
}

TapClient::Format LentTap::getFormat() noexcept {
    return {.sampleRate = tap->getSampleRate(), .channels = tap->getChannels(), .next = nullptr};
}

std::uint64_t LentTap::getAvailableFrames() noexcept {
    return tap->getAvailableFrames();
}

bool LentTap::isOpen() noexcept {
    return tap->isOpen();
}

// The mixer stops feeding a tap that nothing else holds, so ending the lent object ends the tap.
void LentTap::release() noexcept {
    delete this;
}

} // namespace haylen::audio
