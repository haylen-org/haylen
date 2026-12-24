#include "gpu/support/ViewCapture3D.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <utility>

#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/math/Color.hpp"
#include "support/DrawingScene.hpp"

namespace haylen::test {

void ViewCapture3D::draw(EngineFixture& fixture, const graphics::RenderTarget& target, const std::shared_ptr<graphics3d::RenderWorld3D>& world, const graphics3d::Camera3D& camera, int frames, std::chrono::milliseconds timeout) {
    // clang-format off
    const auto scene = std::make_shared<DrawingScene>([&target, &world, &camera](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
        engine.getFrameComposer().endCapture();
    }, frames);
    // clang-format on
    fixture.engine().getService<core::SceneManager>().replace(scene);
    EXPECT_TRUE(fixture.frameUntil([&fixture, &scene] { return scene->hasDrawnItsFrames(fixture.engine()); }, timeout)) << "The scene never drew its frames.";
}

graphics::Image ViewCapture3D::read(EngineFixture& fixture, const graphics::RenderTarget& target, std::chrono::milliseconds timeout) {
    std::optional<graphics::Image> image;
    std::string failure;
    bool done = false;
    // The read ends with this call, so a read that the wait gave up on never writes into it later.
    const core::LifetimeSource reading;
    // clang-format off
    fixture.engine().getGraphics().readTarget(target, [&](core::Result<graphics::Image> read) {
        if (read.isOk()) {
            image = std::move(read).getValue();
        } else {
            failure = read.getFailure().message;
        }

        done = true;
    }, reading.getLifetime());
    // clang-format on
    EXPECT_TRUE(fixture.frameUntil([&done] { return done; }, timeout)) << "The read of the render target never finished.";
    if (!image) {
        ADD_FAILURE() << failure;
        return graphics::Image(1, 1, math::Color::transparent());
    }

    return std::move(*image);
}

graphics::Device::TargetLight ViewCapture3D::readLight(EngineFixture& fixture, const graphics::RenderTarget& target, std::chrono::milliseconds timeout) {
    std::optional<core::Result<graphics::Device::TargetLight>> light;
    const core::LifetimeSource reading;
    fixture.engine().getGraphics().readTargetLight(target, [&light](core::Result<graphics::Device::TargetLight> read) { light = std::move(read); }, reading.getLifetime());
    EXPECT_TRUE(fixture.frameUntil([&light] { return light.has_value(); }, timeout)) << "The read of the light of the render target never finished.";
    if (!light) {
        return {};
    }

    if (!light->isOk()) {
        ADD_FAILURE() << light->getFailure().message;
        return {};
    }

    return std::move(*light).getValue();
}

void ViewCapture3D::holdClip(EngineFixture& fixture, const nodes3d::Node3D& root, const animation3d::Clip3D& clip, float time) {
    animation3d::Animator3D animator(root.findComponent(fixture.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType()));
    animator.setClip(clip.getName());
    animator.setPaused(true);
    animator.setTime(time);
}

} // namespace haylen::test
