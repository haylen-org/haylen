#include "graphics/OutputTapsService.hpp"

#include <format>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics {

void OutputTapsService::start(core::Engine& owner) noexcept {
    engine = &owner;
    composer = &owner.getFrameComposer();
}

void OutputTapsService::stop() {
    taps.clear();
    composer = nullptr;
    engine = nullptr;
}

// A tap that fails throws the error of the contract out of the frame, which ends it as a draw that fails does.
HaylenHandle OutputTapsService::add(OutputTapClient tap, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    // clang-format off
    core::Connection connection = composer->outputDrawn.connect([tap](const FrameComposer::OutputImage& drawn) {
        tap.tap({.surface = drawn.surface, .image = drawn.image.id, .size = drawn.size});
    }, {.owner = lifetime});
    // clang-format on
    return taps.add(std::move(connection), lifetime);
}

void OutputTapsService::remove(HaylenHandle tap) {
    taps.remove(tap, std::format("The output tap {}", tap));
}

} // namespace haylen::graphics
