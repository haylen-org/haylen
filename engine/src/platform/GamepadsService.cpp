#include "platform/GamepadsService.hpp"

#include <utility>

namespace haylen::platform {

GamepadsService::GamepadsService(Functions value) : functions(std::move(value)) {}

// The slots stay valid until the next poll, as the contract describes.
GamepadsClient::Pads GamepadsService::poll() noexcept {
    functions.poll(states);
    return pads.write(states);
}

void GamepadsService::setMotion(std::span<const bool> sensors) noexcept {
    functions.motion(ContractGamepads::read(sensors));
}

void GamepadsService::rumble(std::uint32_t slot, float low, float high, float seconds) noexcept {
    functions.rumble(slot, low, high, seconds);
}

} // namespace haylen::platform
