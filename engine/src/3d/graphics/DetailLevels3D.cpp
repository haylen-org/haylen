#include "3d/graphics/DetailLevels3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/ImageLayout3D.hpp"
#include "haylen/3d/graphics/LodGroups3D.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// Asks for the levels of the streamed textures of a surface that its draw shows, by the pixels that one repeat of each texture covers at the point of the instance nearest to the camera. A texture that the surface reads another way, such as through a shader of the app, asks for every level.
void DetailLevels3D::askLevels(const ViewState3D& view, const TexturedSurface& surface, const Material3D& material) const {
    const Material3D::Options& options = material.getOptions();
    if (options.shader.isValid()) {
        for (const graphics::Shader::TextureSlot& slot : options.shader.getTextures()) {
            shared.device.requestLevels(material.getTexture(slot.name));
        }

        return;
    }

    shared.device.requestLevels(options.matcapTexture);
    shared.device.requestLevels(options.mapTexture);

    const float scale = options.projection == Material3D::Projection::World ? 1.0F : surface.scale;
    const float images = options.imageLayout == ImageLayout3D::Mono ? 1.0F : 2.0F;
    const float pixels = ViewState3D::getPixelsPerMeter(view, surface.sphere) * scale * images;
    const std::array<const graphics::Texture*, 5> textures{&options.baseColorTexture, &options.metallicRoughnessTexture, &options.normalTexture, &options.occlusionTexture, &options.emissiveTexture};
    const std::array<const Material3D::TextureTransform*, 5> transforms = Material3D::getTransforms(options);
    for (std::size_t index = 0; index < textures.size(); ++index) {
        if (!textures[index]->isStreamed()) {
            continue;
        }

        const Material3D::TextureTransform& transform = *transforms[index];
        const float repeat = surface.mesh != nullptr ? surface.mesh->getRepeatSize(surface.slot, transform.texCoord) : 1.0F;
        const float meters = options.projection == Material3D::Projection::Uv ? repeat : 1.0F / options.projectionScale;
        const float repeats = std::min(std::abs(transform.scale.x), std::abs(transform.scale.y));
        shared.device.requestLevels(*textures[index], pixels * meters / repeats);
    }
}

// The shadows of a surface with holes read its textures at the size of a tile of the shadow atlas alone.
void DetailLevels3D::askCutoutLevels(const Material3D& material) const {
    const Material3D::Options& options = material.getOptions();
    if (options.shader.isValid()) {
        for (const graphics::Shader::TextureSlot& slot : options.shader.getTextures()) {
            shared.device.requestLevels(material.getTexture(slot.name), kCutoutPixels);
        }
    } else if (options.alphaMode != Material3D::AlphaMode::Opaque) {
        shared.device.requestLevels(options.baseColorTexture, kCutoutPixels);
        shared.device.requestLevels(options.mapTexture, kCutoutPixels);
    }
}

// A view keeps its levels while it draws one world from frame to frame. Its levels change at once in the first frame of a view, after a cut of its camera, in a capture, for a camera without a duration, and in an app that leaves out the alpha mask, whose programs leave points out.
void DetailLevels3D::beginLevels(ViewState3D& view) const {
    if (view.levelsWorld.lock() != view.world) {
        view.levels.reset();
        view.groupLevels.reset();
        view.blockLevels.clear();
        view.levelsWorld = view.world;
    }

    const float duration = ViewState3D::getSightCamera(view).lodFadeDuration;
    const bool fades = duration > 0.0F && shared.shaders.getFeatures().has(Features3D::kAlphaMask);
    view.askedDraws.clear();
    view.lodPrograms.begin();
    const LodLevels3D::Frame next{.number = shared.frame, .continues = view.continues && view.capture == 0 && fades, .seconds = shared.frameSeconds, .duration = duration};
    view.levels.begin(next);
    view.groupLevels.begin(next);
    view.levelsFrame = next;
}

// Whether the view needs its next frame for a level of detail that changes or waits for its programs.
bool DetailLevels3D::changesLevels(const ViewState3D& view) noexcept {
    return view.levels.isChanging() || view.groupLevels.isChanging() || std::ranges::any_of(view.blockLevels, [](const auto& entry) { return entry.second.levels.isChanging(); });
}

LodLevels3D::Instance DetailLevels3D::getLevelsInstance(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    const std::uint32_t slot = instances.slots[place];
    return {.slot = slot, .generation = instances.generations[slot], .mesh = instances.meshes[place].getId()};
}

std::uint32_t DetailLevels3D::pickLevel(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place) const noexcept {
    const float share = ViewState3D::getShare(view, instances.bounds[place], ViewState3D::getProjectionScale(view)) * instances.lodBiases[place];
    const std::uint32_t current = view.levels.getLevel(getLevelsInstance(instances, place), std::as_const(*view.world).getLodLevels()[place]);
    return LodLevels3D::pick(instances.meshes[place].getLodLimits(), getSight(view, share), current);
}

LodLevels3D::Sight DetailLevels3D::getSight(const ViewState3D& view, float share) const noexcept {
    return {.share = share, .pixels = static_cast<float>(std::min(view.tile.width, view.tile.height)), .trianglePixels = shared.quality.levels.trianglePixels};
}

std::uint32_t DetailLevels3D::pickGroupLevel(const ViewState3D& view, std::uint32_t slot) noexcept {
    const LodGroups3D::Group& group = view.world->getLodGroups().getGroups()[slot];
    const float share = ViewState3D::getShare(view, group.bounds, ViewState3D::getProjectionScale(view)) * group.options.lodBias;
    const std::uint32_t current = view.groupLevels.getLevel({.slot = slot, .generation = group.generation}, group.level);
    return std::max(LodLevels3D::pick(group.options.screenSizes, share, current), group.options.minLodLevel);
}

// The step at which the members of a group at a level draw, 0 for those that draw in full, or none for those that draw nothing.
std::optional<int> DetailLevels3D::getMemberStep(const ViewState3D& view, std::uint32_t group, std::uint32_t level) noexcept {
    const ViewState3D::SeenGroup& seen = view.groups[group];
    if (seen.hidden) {
        return std::nullopt;
    }

    if (level == seen.shown.level) {
        return seen.step != 0 ? seen.step : seen.shown.step;
    }

    const bool leaves = seen.step == 0 && seen.shown.step > 0 && level == seen.shown.leaving;
    return leaves ? std::optional(-seen.shown.step) : std::nullopt;
}

// A group keeps the level that the view shows it at. A draw of a run keeps the level of every instance of the run, an instance whose level changes keeps the one that comes, an instance at a level that draws nothing keeps that level, and a batch that draws by its blocks keeps the level of each and the finest of them.
void DetailLevels3D::keepLevels(ViewState3D& view) {
    for (const std::uint32_t slot : view.world->getLodGroups().getOrder()) {
        if (!view.groups[slot].hidden) {
            view.world->keepLodGroupLevel(slot, view.groups[slot].shown.level);
        }
    }

    const std::span<std::uint8_t> lodLevels = view.world->getLodLevels();
    for (const DrawItem3D& draw : view.draws) {
        if (draw.fade < 0 || draw.range.count > 0) {
            continue;
        }

        const auto level = static_cast<std::uint8_t>(draw.level);
        if (draw.copies == 1) {
            lodLevels[draw.place] = level;
            continue;
        }

        for (std::uint32_t member = draw.first; member < draw.first + draw.copies; ++member) {
            lodLevels[view.stream.runPlaces[member]] = level;
        }
    }

    for (const DrawItem3D& hidden : view.hiddenLevels) {
        lodLevels[hidden.place] = static_cast<std::uint8_t>(hidden.level);
    }

    for (const RecordStream3D::BatchRun& batch : view.shownBatches) {
        const std::span<const std::uint8_t> levels = std::span<const std::uint8_t>(view.shownLevels).subspan(batch.first, batch.count);
        view.world->keepBlockLevels(batch.place, levels);
        lodLevels[batch.place] = std::ranges::min(levels);
    }
}

} // namespace haylen::graphics3d
