#include "3d/graphics/Views3DService.hpp"

#include <memory>

#include "3d/graphics/Cameras3DService.hpp"
#include "3d/graphics/Materials3DService.hpp"
#include "3d/graphics/RenderWorlds3DService.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics3d {

void Views3DService::render(HaylenHandle world, HaylenHandle camera, const Views3DClient::Options& options) {
    const std::shared_ptr<RenderWorld3D> shown = worlds.get(world);
    const Camera3D& viewer = cameras.get(camera);
    Renderer3D::ViewOptions view{.order = options.order, .feedsWorld = options.feedsWorld};
    if (options.without != 0) {
        view.without = materials.get(options.without);
    }

    if (options.target == 0) {
        // clang-format off
        graphics::DeviceCalls::run([&] { renderer.render(shown, viewer, view); });
        // clang-format on
        return;
    }

    const graphics::RenderTarget target = graphics::ContractTextures::getTarget(*engine, options.target);
    graphics::FrameComposer& composer = engine->getFrameComposer();
    // clang-format off
    graphics::DeviceCalls::run([&] { composer.beginCapture(target, options.clear); });
    try {
        graphics::DeviceCalls::run([&] { renderer.render(shown, viewer, view); });
    } catch (...) {
        composer.endCapture();
        throw;
    }
    // clang-format on

    composer.endCapture();
}

} // namespace haylen::graphics3d
