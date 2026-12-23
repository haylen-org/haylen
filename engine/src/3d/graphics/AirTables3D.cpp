#include "3d/graphics/AirTables3D.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

AirTables3D::AirTables3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages) : device(graphics), composer(frames), shaders(packages) {}

AirTables3D::Sky AirTables3D::request(const lighting3d::Environment3D::Atmosphere& atmosphere, const SkySight3D& sight, std::uint64_t frame) {
    const Air& air = findAir(atmosphere, frame);
    View& view = findView(atmosphere, sight, frame);
    const AirOptics3D optics(view.atmosphere);
    return {.table = view.table.get(), .scale = view.scale, .horizon = static_cast<float>(optics.getHorizon(view.sight.height)), .rows = static_cast<float>(kSkyRows), .through = air.through.get(), .scattered = air.scattered.get()};
}

void AirTables3D::draw(std::uint64_t frame) {
    for (Air& air : airs) {
        if (air.waits && air.usedFrame == frame) {
            drawAir(air);
            air.waits = false;
        }
    }

    for (View& view : views) {
        if (view.waits && view.usedFrame == frame) {
            drawView(view, findAir(view.atmosphere, frame));
            view.waits = false;
        }
    }
}

void AirTables3D::endFrame(std::uint64_t frame) {
    std::erase_if(airs, [frame](const Air& air) { return air.usedFrame + kKeptFrames < frame; });
    std::erase_if(views, [frame](const View& view) { return view.usedFrame + kKeptFrames < frame; });
}

void AirTables3D::refill() noexcept {
    for (Air& air : airs) {
        air.waits = true;
    }

    for (View& view : views) {
        view.waits = true;
    }
}

// An air that no table holds takes the tables of one that the frame does not use, so an app that changes its air in every frame keeps two.
AirTables3D::Air& AirTables3D::findAir(const lighting3d::Environment3D::Atmosphere& atmosphere, std::uint64_t frame) {
    auto found = std::ranges::find(airs, atmosphere, &Air::atmosphere);
    if (found == airs.end()) {
        found = std::ranges::find_if(airs, [frame](const Air& air) { return air.usedFrame + 1 < frame; });
        if (found == airs.end()) {
            found = airs.insert(airs.end(), Air{.through = makeTable(kThroughWidth, kThroughRows, "haylen-atmosphere3d-through"), .scattered = makeTable(kScatteredSide, kScatteredSide, "haylen-atmosphere3d-scattered")});
        }

        found->atmosphere = atmosphere;
        found->waits = true;
    }

    found->usedFrame = frame;
    return *found;
}

// An eye that no table of the frame before serves takes the table of its world whose height lies the closest among those that the frame does not use, so an eye that climbs draws into the table that it had.
AirTables3D::View& AirTables3D::findView(const lighting3d::Environment3D::Atmosphere& atmosphere, const SkySight3D& sight, std::uint64_t frame) {
    // clang-format off
    auto found = std::ranges::find_if(views, [&](const View& view) {
        const bool serves = view.usedFrame != frame || view.sight.bodies.isNear(sight.bodies);
        return serves && view.atmosphere == atmosphere && view.sight.isNear(sight, kNearMeters, kNearShare);
    });
    // clang-format on
    if (found == views.end()) {
        for (auto view = views.begin(); view != views.end(); ++view) {
            const bool closer = found == views.end() || std::abs(view->sight.height - sight.height) < std::abs(found->sight.height - sight.height);
            if (view->usedFrame != frame && view->sight.world == sight.world && closer) {
                found = view;
            }
        }

        if (found == views.end()) {
            found = views.insert(views.end(), View{.table = makeTable(kSkyWidth, kSkyRows, "haylen-atmosphere3d-sky")});
        }

        found->atmosphere = atmosphere;
        found->sight = sight;
        found->scale = AirOptics3D(atmosphere).getScale(sight);
        found->waits = true;
    } else if (!found->sight.bodies.isNear(sight.bodies)) {
        found->sight = sight;
        found->scale = AirOptics3D(atmosphere).getScale(sight);
        found->waits = true;
    }

    found->usedFrame = frame;
    return *found;
}

graphics::GpuObject<gpu::Device::Image> AirTables3D::makeTable(int width, int rows, std::string_view label) {
    return device.makeImage({.width = width, .height = rows, .format = kFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = label});
}

void AirTables3D::drawAir(Air& air) {
    gpu::Device& gpu = device.getGpu();
    const AirOptics3D::Numbers numbers = AirOptics3D(air.atmosphere).getNumbers();
    beginTable(air.through.get(), kThroughWidth, kThroughRows, Table::Through);
    gpu.applyUniforms(kAirBlock, std::as_bytes(std::span(numbers)));
    endTable();

    beginTable(air.scattered.get(), kScatteredSide, kScatteredSide, Table::Scattered);
    gpu::Device::Bindings bindings;
    bindings.textures[0] = air.through.get();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear});
    gpu.applyBindings(bindings);
    gpu.applyUniforms(kAirBlock, std::as_bytes(std::span(numbers)));
    endTable();
}

void AirTables3D::drawView(View& view, const Air& air) {
    gpu::Device& gpu = device.getGpu();
    const AirOptics3D optics(view.atmosphere);
    SkyBlock block{.eye = {static_cast<float>(view.sight.height), static_cast<float>(optics.getHorizon(view.sight.height)), static_cast<float>(kSkyRows), 0.0F}};
    std::size_t place = 0;
    for (const SkyBodies3D::Body& body : {view.sight.bodies.sun, view.sight.bodies.moon}) {
        const math::Vec3 light = body.getShine() / view.scale;
        block.toward[place] = {body.toward.x, body.toward.y, body.toward.z, body.edge};
        block.light[place] = {light.x, light.y, light.z, 0.0F};
        ++place;
    }

    beginTable(view.table.get(), kSkyWidth, kSkyRows, Table::Sky);
    gpu::Device::Bindings bindings;
    bindings.textures[0] = air.through.get();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear});
    bindings.textures[1] = air.scattered.get();
    bindings.samplers[1] = bindings.samplers[0];
    gpu.applyBindings(bindings);
    gpu.applyUniforms(kAirBlock, std::as_bytes(std::span(optics.getNumbers())));
    gpu.applyUniforms(kSkyBlock, std::as_bytes(std::span(&block, 1)));
    endTable();
}

// Begins the pass of a table with the pipeline that draws it, which the turn of its vertex stage follows, since a block reaches only the pipeline before it.
void AirTables3D::beginTable(gpu::Device::Image image, int width, int rows, Table table) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Pipeline pipeline = getPipeline(table);
    const gpu::Device::ColorAttachment color{.image = image, .load = gpu::Device::Load::DontCare, .store = gpu::Device::Store::Store};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-atmosphere3d-pass"});
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(rows)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(pipeline);
    const std::array<float, 4> turn{1.0F, 0.0F, 0.0F, 1.0F};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(turn)));
}

void AirTables3D::endTable() {
    device.getGpu().draw(0, 3, 1);
    composer.endPass();
}

gpu::Device::Pipeline AirTables3D::getPipeline(Table table) {
    if (shader == nullptr) {
        shader = &shaders.get("atmosphere3d");
        shader->prepare(device);
    }

    const auto key = static_cast<std::uint64_t>(table);
    if (const gpu::Device::Pipeline found = shader->findPipeline(key); found.isValid()) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = kFormat};
    const graphics::Shader::Program& made = shader->getProgram(device, kPrograms[static_cast<std::size_t>(table)]);
    return shader->keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .label = "haylen-atmosphere3d"}));
}

} // namespace haylen::graphics3d
