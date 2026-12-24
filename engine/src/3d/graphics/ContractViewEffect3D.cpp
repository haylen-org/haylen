#include "3d/graphics/ContractViewEffect3D.hpp"

#include <algorithm>
#include <format>

#include "3d/graphics/ContractEffectImages3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::graphics3d {

ViewEffect3D::Support ContractViewEffect3D::getSupport(Tier3D tier, const gpu::Device::Capabilities&) const {
    if (!client.isPresent()) {
        return {.state = Support::State::Unsupported, .reason = "The plugin of the effect stopped."};
    }

    const ViewEffect3DClient::Support support = client.getSupport(core::ContractEnums::convert<ViewEffect3DClient::Tier>(tier, "tier"));
    return {.state = core::ContractEnums::convert<Support::State>(support.state, "support of an effect of 3D views"), .reason = std::string(support.reason)};
}

ViewEffect3D::Needs ContractViewEffect3D::getNeeds(Tier3D tier, const gpu::Device::Capabilities&) const {
    if (!client.isPresent()) {
        return {};
    }

    const ViewEffect3DClient::Needs needs = client.getNeeds(core::ContractEnums::convert<ViewEffect3DClient::Tier>(tier, "tier"));
    return {.motion = needs.motion, .previousLight = needs.previousLight, .voxelSize = needs.voxelSize, .voxelCenterDistance = needs.voxelCenterDistance};
}

ViewEffect3D::Outputs ContractViewEffect3D::getOutputs(Tier3D tier, const gpu::Device::Capabilities&) const {
    if (!client.isPresent()) {
        return outputs;
    }

    const ViewEffect3DClient::Outputs written = client.getOutputs(core::ContractEnums::convert<ViewEffect3DClient::Tier>(tier, "tier"));
    if (written.occlusion > kChannels) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("An effect of 3D views names the channels {} of the occlusion image, which has the channels 1, 2, 4 and 8.", written.occlusion));
    }

    outputs = {.occlusion = static_cast<gpu::Device::ColorMask>(written.occlusion), .reflections = written.reflections, .indirect = written.indirect};
    return outputs;
}

math::Vec4 ContractViewEffect3D::toRow(const std::array<float, 4>& numbers) noexcept {
    return {numbers[0], numbers[1], numbers[2], numbers[3]};
}

std::span<const HaylenGraphics3DViewEffect3DEye> ContractViewEffect3D::writeEyes(std::span<const Eye> eyes, Eyes& written) {
    // clang-format off
    std::ranges::transform(eyes, written.begin(), [](const Eye& eye) {
        const Reconstruction& numbers = eye.reconstruction;
        return ViewEffect3DClient::Eye::toC({
            .viewMatrix = eye.viewMatrix,
            .projection = eye.projection,
            .size = toRow(numbers.size),
            .scales = toRow(numbers.projection),
            .offsets = toRow(numbers.offsets),
            .depth = toRow(numbers.depth),
        });
    });
    // clang-format on
    return std::span(written).first(eyes.size());
}

bool ContractViewEffect3D::render(const Surfaces& surfaces) {
    if (!client.isPresent()) {
        clearOutputs(surfaces);
        return false;
    }

    Eyes eyes{};
    Eyes previousEyes{};
    std::array<HaylenGraphics3DViewEffect3DContactLight, kMaxContactLights> lights{};
    // clang-format off
    std::ranges::transform(surfaces.contactLights, lights.begin(), [](const ContactLight& light) {
        return ViewEffect3DClient::ContactLight::toC({.direction = light.direction, .position = light.position, .positional = light.positional, .range = light.range, .channel = static_cast<std::uint32_t>(light.channel)});
    });
    // clang-format on

    std::array<HaylenGraphics3DViewEffect3DVoxelLevel, Voxels::kLevels> levels{};
    ViewEffect3DClient::Voxels voxels;
    if (surfaces.voxels != nullptr) {
        const Voxels& volume = *surfaces.voxels;
        for (std::size_t level = 0; level < levels.size(); ++level) {
            levels[level] = ViewEffect3DClient::VoxelLevel::toC({
                .light = volume.light[level].id,
                .surfaces = volume.surfaces[level].id,
                .normals = volume.normals[level].id,
                .place = toRow(volume.block.places[level]),
                .lowest = toRow(volume.block.lowest[level]),
                .highest = toRow(volume.block.highest[level]),
            });
        }

        voxels = {.levels = levels, .counts = toRow(volume.block.counts), .sampler = volume.sampler.id};
    }

    const ViewTile3D& tile = surfaces.tile;
    const Outputs& written = surfaces.written;
    ContractEffectImages3D images(surfaces.images, surfaces.device.getGpu().getCapabilities());
    return client.render({
        .view = surfaces.view,
        .images = images.getClient(),
        .frame = surfaces.frame,
        .stillFrames = surfaces.stillFrames,
        .tier = core::ContractEnums::convert<ViewEffect3DClient::Tier>(surfaces.tier, "tier"),
        .size = {static_cast<float>(surfaces.width), static_cast<float>(surfaces.height)},
        .eyes = writeEyes(surfaces.eyes, eyes),
        .depth = surfaces.depth.id,
        .farDepth = surfaces.farDepth,
        .normals = surfaces.normals.id,
        .motion = surfaces.motion.id,
        .history = surfaces.history,
        .previousDepth = surfaces.previousDepth.id,
        .previousEyes = writeEyes(surfaces.previousEyes, previousEyes),
        .previousLight = surfaces.previousLight.id,
        .voxels = voxels,
        .occlusion = surfaces.occlusion.id,
        .reflections = surfaces.reflections.id,
        .indirect = surfaces.indirect.id,
        .written = {.occlusion = static_cast<std::uint32_t>(written.occlusion), .reflections = written.reflections, .indirect = written.indirect},
        .contactLights = std::span(lights).first(surfaces.contactLights.size()),
        .pixelsPerPoint = surfaces.pixelsPerPoint,
        .tile = {.x = tile.x, .y = tile.y, .width = tile.width, .height = tile.height, .reach = tile.reach, .capture = tile.capture},
    });
}

void ContractViewEffect3D::clear(const Surfaces& surfaces, gpu::Device::Image image, math::Color color) {
    const std::array<gpu::Device::ColorAttachment, 1> colors{{{.image = image, .clear = color}}};
    surfaces.composer.beginPass({.colors = colors, .label = "haylen-effect3d-left", .views = static_cast<int>(surfaces.eyes.size())});
    surfaces.composer.endPass();
}

// The images that no effect wrote hold nothing of this frame, so they take the light of a view without effects: the sky reaches every pixel, no contact shadow falls and nothing takes the place of the light of the sky.
void ContractViewEffect3D::clearOutputs(const Surfaces& surfaces) const {
    if (outputs.occlusion != gpu::Device::ColorMask::None && surfaces.written.occlusion == gpu::Device::ColorMask::None) {
        clear(surfaces, surfaces.occlusion, math::Color::white());
    }

    if (outputs.reflections && !surfaces.written.reflections) {
        clear(surfaces, surfaces.reflections, math::Color::transparent());
    }

    if (outputs.indirect && !surfaces.written.indirect) {
        clear(surfaces, surfaces.indirect, math::Color::transparent());
    }
}

std::vector<std::string> ContractViewEffect3D::getTileChanges(int reach) const {
    std::vector<std::string> changes;
    if (client.isPresent()) {
        client.listTileChanges(static_cast<std::uint32_t>(reach), HaylenSink{.write = &ContractViewEffect3D::collect, .user = &changes});
    }

    return changes;
}

void ContractViewEffect3D::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const ViewEffect3DClient::TileChange change = ViewEffect3DClient::TileChange::fromC(*static_cast<const HaylenGraphics3DViewEffect3DTileChange*>(item));
        static_cast<std::vector<std::string>*>(user)->emplace_back(change.sentence);
    });
    // clang-format on
}

} // namespace haylen::graphics3d
