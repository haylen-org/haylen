#include "gpu/support/SampleView3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ViewCapture3D.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelExport3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "io/CompositePackage.hpp"

namespace haylen::test {

SampleView3D::SampleView3D(gpu::Api api, std::shared_ptr<const io::Package> samples) {
    EngineFixture::Options options;
    // clang-format off
    options.gpuDevice = [this, api]() -> std::unique_ptr<gpu::Device> {
        return GpuFixture::makeDevice(api, surface);
    };
    options.wrapPackage = [samples = std::move(samples)](std::shared_ptr<io::Package> app) -> std::shared_ptr<io::Package> {
        return std::make_shared<io::CompositePackage>("samples", std::vector<std::shared_ptr<const io::Package>>{std::move(app), samples});
    };
    // clang-format on
    fixture = std::make_unique<EngineFixture>(std::map<std::string, std::string>{}, nullptr, std::move(options));
    if (!fixture->readShaders3D()) {
        throw std::runtime_error("The shader packages of 3D did not load.");
    }

    target = fixture->engine().getGraphics().createRenderTarget(kSize, kSize);
    camera.fieldOfView = kFieldOfView;
    camera.clearColor = math::Color::fromHex(0x3C4248FF);
    camera.colorFormat = gpu::Device::PixelFormat::Rgba16Float;
    camera.samples = 4;
}

void SampleView3D::place(const std::string& file) {
    core::Engine& engine = fixture->engine();
    auto& graphics = engine.getService<graphics3d::Graphics3DPlugin>();
    // The meshes keep their triangles in memory, since `write` puts them into a file, and a processor, which filters each of the 16 samples of a device itself, takes one.
    core::Json options{{"keepData", true}};
    if (GpuFixture::isProcessor(engine.getGraphics().getAdapterName())) {
        options["anisotropy"] = 1;
    }

    const graphics3d::Model3D model = engine.getAssets().load<graphics3d::Model3D>("model3d", file, options);

    world = engine.getService<nodes::NodesPlugin>().createWorld();
    root = graphics.instantiate(model, *world->getTree<nodes3d::NodeTree3D>(), {}, {});
    scene = graphics.getRenderWorld(*world);
    scene->setEnvironment(model.getEnvironment() ? *model.getEnvironment() : makeStudio());
    if (!model.getClips().empty()) {
        const animation3d::Clip3D& clip = *model.getClips().front();
        holdFirstClip(clip.getName(), clip.getDuration());
    }

    // The bounds of a skinned mesh are those of its last frame, so the pose reaches the mesh before the camera frames it.
    fixture->frames(2);
    const std::optional<math::Box3D> bounds = graphics.getBounds(root);
    if (!bounds) {
        throw std::runtime_error(std::format("The model \"{}\" shows no mesh.", file));
    }

    frame(*bounds);
}

graphics::Image SampleView3D::draw() {
    ViewCapture3D::draw(*fixture, target, scene, camera, 1, kDrawTimeout);
    return ViewCapture3D::read(*fixture, target, kDrawTimeout);
}

std::vector<std::uint8_t> SampleView3D::write() {
    std::optional<std::vector<std::uint8_t>> file;
    std::string failure = "The write did not finish in time.";
    bool done = false;
    const core::LifetimeSource writing;
    core::Engine& engine = fixture->engine();
    // clang-format off
    engine.getService<graphics3d::Graphics3DPlugin>().encodeModel(engine, std::span(&root, 1), {}, [&](core::Result<std::vector<std::uint8_t>> bytes) {
        if (bytes.isOk()) {
            file = std::move(bytes).getValue();
        } else {
            failure = bytes.getFailure().message;
        }
        done = true;
    }, writing.getLifetime());
    // clang-format on
    if (!fixture->frameUntil([&done] { return done; }, kWriteTimeout) || !file) {
        throw std::runtime_error(failure);
    }

    return std::move(*file);
}

void SampleView3D::holdFirstClip(const std::string& clip, float duration) {
    animation3d::Animator3D animator(root.findComponent(fixture->engine().getService<animation3d::Animation3DPlugin>().getAnimatorType()));
    animator.setClip(clip);
    animator.setPaused(true);
    animator.setTime(duration * 0.5F);
}

void SampleView3D::frame(const math::Box3D& bounds) {
    const math::Vec3 middle = bounds.getCenter();
    const float radius = std::max(bounds.getSize().getLength() * 0.5F, 1e-4F);
    const float distance = radius * kMargin / std::sin(kFieldOfView * 0.5F);
    camera.position = middle + kDirection.getNormalized() * distance;
    camera.lookAt(middle);
    camera.nearPlane = distance * 0.01F;
    camera.farPlane = distance * 4.0F;
}

lighting3d::Environment3D SampleView3D::makeStudio() {
    return lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Studio});
}

} // namespace haylen::test
