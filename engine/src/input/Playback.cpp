#include "haylen/input/Playback.hpp"

#include <stdexcept>
#include <string>
#include <utility>

namespace haylen::input {

Playback::Playback(std::shared_ptr<const Recording> value) : recording(std::move(value)) {}

std::uint32_t Playback::getMask(std::size_t player) const {
    if (player >= recording->getHeader().players) {
        throw std::out_of_range("The input recording has no player " + std::to_string(player + 1) + ".");
    }

    return isFinished() ? 0 : recording->getMask(step, player);
}

std::optional<std::uint32_t> Playback::getHash() const {
    return recording->getHash(step);
}

void Playback::advance() noexcept {
    if (!isFinished()) {
        ++step;
    }
}

void Playback::seek(std::uint32_t value) {
    if (value > recording->getStepCount()) {
        throw std::out_of_range("The playback has steps from 0 to " + std::to_string(recording->getStepCount()) + ".");
    }

    step = value;
}

} // namespace haylen::input
