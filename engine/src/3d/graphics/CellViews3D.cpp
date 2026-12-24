#include "3d/graphics/CellViews3D.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <span>

#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/ViewImages3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Every cell takes the light of the world, so a change of it reaches all of them, and a world whose light moves by itself keeps the cells drawing.
void CellViews3D::findChangedCells(const RenderWorld3D& world, ViewCells3D& cells) {
    std::uint64_t light = ViewState3D::fold(world.getLightsVersion(), std::bit_cast<std::uint32_t>(shared.pixelsPerPoint));
    const bool moves = probeFaces.foldSurroundings(light, world, {});
    const std::size_t count = cells.getCapacity();
    cellDigests.assign(count, light);
    cellMoves.assign(count, moves ? 1 : 0);
    const RenderWorld3D::Instances instances = world.getInstances();
    for (std::uint32_t place = 0; place < instances.meshes.size(); ++place) {
        const std::uint32_t cell = cells.findCell(instances.slots[place]);
        if (cell != ViewCells3D::kNone && instances.visible[place] != 0 && foldInstance(cellDigests[cell], instances, place)) {
            cellMoves[cell] = 1;
        }
    }

    for (std::uint32_t cell = 0; cell < count; ++cell) {
        if (cells.contains(cell)) {
            cells.note(cell, cellDigests[cell], cellMoves[cell] != 0);
        }
    }
}

// A surface that reads the time or a texture that streams may show something else in every frame.
bool CellViews3D::foldInstance(std::uint64_t& digest, const RenderWorld3D::Instances& instances, std::uint32_t place) const {
    // clang-format off
    const auto foldFloats = [&digest](std::span<const float> values) {
        for (const float value : values) {
            digest = ViewState3D::fold(digest, std::bit_cast<std::uint32_t>(value));
        }
    };
    // clang-format on
    const RenderWorld3D::Batch& batch = instances.batches[place];
    const math::Color& tint = instances.tints[place];
    const math::Vec4& custom = instances.customData[place];
    foldFloats(instances.transforms[place].values);
    foldFloats(std::array{tint.r, tint.g, tint.b, tint.a, custom.x, custom.y, custom.z, custom.w, instances.lodBiases[place]});
    for (const math::Vec4& attribute : instances.attributes[place]) {
        foldFloats(std::array{attribute.x, attribute.y, attribute.z, attribute.w});
    }

    const math::Vec4& baked = instances.lightMapPlaces[place];
    foldFloats(std::array{baked.x, baked.y, baked.z, baked.w});

    const std::uint64_t flags = (std::uint64_t{instances.stencils[place]} << 8U) | (instances.shadowOnly[place] != 0 ? 1U : 0U) | (instances.castsShadows[place] != 0 ? 2U : 0U) | (instances.receivesShadows[place] != 0 ? 4U : 0U);
    digest = ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(digest, flags), instances.layers[place]), instances.deformVersions[place]);
    digest = ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(digest, batch.revision), batch.shown), instances.clips->getVersion(instances.clipGroups[place]));
    bool moves = false;
    for (const Material3D& material : instances.materials[place]) {
        moves = stillness.foldSurface(digest, instances.meshes[place], material) || DrawItem3D::readsTime(material) || moves;
    }

    return moves;
}

void CellViews3D::clearCells(ViewCells3D& cells) {
    if (!cells.isEmpty()) {
        return;
    }

    const gpu::Device::ColorAttachment color{.image = cells.getImage().getColorAttachment(0), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    shared.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-cells3d-clear"});
    shared.composer.endPass();
    ++shared.stats.passes;
    cells.finishClear();
}

void CellViews3D::landCells(ViewState3D& view) {
    ViewCells3D& cells = *view.cells;
    clearCells(cells);
    if (view.isWaiting()) {
        return;
    }

    const graphics::RenderTarget& image = cells.getImage();
    const math::Vec2 size = image.getSize();
    const gpu::Device::ColorAttachment color{.image = image.getColorAttachment(0), .load = gpu::Device::Load::Keep};
    shared.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-cells3d-pass"});
    ++shared.stats.passes;

    gpu::Device& gpu = shared.device.getGpu();
    gpu.applyViewport(view.area);
    const graphics::FramePass pass{.kind = graphics::FramePass::Kind::Image, .transparent = true, .color = image.getTexture().getFormat(), .bounds = {0.0F, 0.0F, size.x, size.y}};
    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(ViewImages3D::kIdentity, gpu.getPassTurns());
    const ViewOutput3D::TurnBlock turn{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    for (const std::uint32_t cell : cells.getChanged()) {
        gpu.applyScissor(cells.getArea(cell));
        viewOutput.drawOutput(view, pass, false, turn);
        ++shared.stats.drawCalls;
    }

    shared.composer.endPass();
    cells.finishDrawing();
}

} // namespace haylen::graphics3d
