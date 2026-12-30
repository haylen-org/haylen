#include "graphics/ContractFrameSource.hpp"

#include <cstdint>

#include "haylen/debug/Counters.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/FrameTarget.hpp"
#include "haylen/graphics/RenderGraph.hpp"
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

bool ContractFrameSource::usesWindowDepth() const {
    return client.usesWindowDepth();
}

void ContractFrameSource::addOffscreenPasses(FrameComposer& composer, std::size_t entry) {
    composer.getRenderGraph().addStep("haylen-source-offscreen", [this, entry](const RenderGraph&) { client.renderOffscreen(entry); });
}

void ContractFrameSource::addCompositePasses(FrameComposer&, std::size_t entry, FrameTarget& target) {
    // clang-format off
    target.addPass("haylen-source-composite", [this, entry, &target](const RenderGraph&) {
        const FramePass& pass = target.getPass();
        const FrameSourceClient::PassKind kind = pass.kind == FramePass::Kind::Image ? FrameSourceClient::PassKind::Image : FrameSourceClient::PassKind::Swapchain;
        client.composite(entry, {.kind = kind, .destination = pass.destination, .transparent = pass.transparent, .samples = static_cast<std::uint32_t>(pass.samples), .bounds = pass.bounds, .colorOnly = pass.colorOnly});
    });
    // clang-format on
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
