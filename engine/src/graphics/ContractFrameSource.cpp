#include "graphics/ContractFrameSource.hpp"

#include <cstdint>

#include "haylen/debug/Counters.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/Viewport.hpp"

namespace haylen::graphics {

void ContractFrameSource::beginFrame(FrameComposer& composer) {
    const Viewport& viewport = composer.getViewport();
    client.beginFrame({.framebuffer = viewport.getFramebufferSize(), .area = viewport.getPixelRect(), .clearColor = composer.getClearColor()});
}

void ContractFrameSource::closeEntry() {
    client.closeEntry();
}

void ContractFrameSource::prepare(FrameComposer&) {
    client.prepare();
}

void ContractFrameSource::upload(FrameComposer&) {
    client.upload();
}

bool ContractFrameSource::readsScreen() const {
    return client.readsScreen();
}

void ContractFrameSource::renderOffscreen(FrameComposer&, std::size_t entry) {
    client.renderOffscreen(entry);
}

void ContractFrameSource::composite(FrameComposer&, std::size_t entry, const FramePass& pass) {
    const FrameSourceClient::PassKind kind = pass.kind == FramePass::Kind::Image ? FrameSourceClient::PassKind::Image : FrameSourceClient::PassKind::Swapchain;
    client.composite(entry, {.kind = kind, .destination = pass.destination, .transparent = pass.transparent, .samples = static_cast<std::uint32_t>(pass.samples), .bounds = pass.bounds});
}

void ContractFrameSource::endFrame() noexcept {
    client.endFrame();
}

// The counts of a plugin add up with those of the composer and of the renderers of the engine under the same names.
void ContractFrameSource::reportStats(debug::Counters& counters) const {
    const FrameSourceClient::Stats stats = client.getStats();
    counters.add("passes", "Passes", stats.passes);
    counters.add("drawCalls", "Draw calls", stats.drawCalls);
}

} // namespace haylen::graphics
