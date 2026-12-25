#include "3d/graphics/CloudLayers3D.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

#include "3d/graphics/AirOptics3D.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

CloudLayers3D::CloudLayers3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, int shadowSide) : device(graphics), composer(frames), shaders(packages), side(shadowSide) {}

bool CloudLayers3D::isVisible(const lighting3d::Environment3D::Options& options) noexcept {
    return std::ranges::any_of(options.clouds, [](const std::optional<Layer>& layer) { return layer && layer->isVisible(); });
}

bool CloudLayers3D::isMoving(const lighting3d::Environment3D::Options& options) noexcept {
    return std::ranges::any_of(options.clouds, [](const std::optional<Layer>& layer) { return layer && layer->isVisible() && !layer->wind.isZero(); });
}

bool CloudLayers3D::haveMoved(const lighting3d::Environment3D::Options& options, const Places& before, const Places& now, double angle) noexcept {
    for (std::size_t index = 0; index < options.clouds.size(); ++index) {
        const bool shows = options.clouds[index] && options.clouds[index]->isVisible();
        const math::DVec3 step = now[index] - before[index];
        if (shows && std::hypot(step.x, step.z) > angle * std::max(std::abs(now[index].y), kNearRise)) {
            return true;
        }
    }

    return false;
}

float CloudLayers3D::getMeanLight(const lighting3d::Environment3D::Options& options) noexcept {
    float light = 1.0F;
    for (const std::optional<Layer>& layer : options.clouds) {
        light *= layer && layer->isVisible() ? getMeanLight(*layer) : 1.0F;
    }

    return light;
}

// The clouds of a world that a frame draws first stand where the wind took them since its time began, so every device shows the same sky at the same time.
void CloudLayers3D::place(SkySight3D& sight, const lighting3d::Environment3D& environment, std::uint64_t frame) {
    const lighting3d::Environment3D::Options& options = environment.getOptions();
    if (!isVisible(options)) {
        return;
    }

    Field& field = find(sight.world, environment.getId(), frame);
    const double seconds = sight.time - field.time;
    field.time = sight.time;
    for (std::size_t index = 0; index < options.clouds.size(); ++index) {
        const Layer layer = options.clouds[index].value_or(Layer{});
        math::DVec3& drift = field.drift[index];
        drift += math::DVec3{static_cast<double>(layer.wind.x), 0.0, static_cast<double>(layer.wind.y)} * seconds;
        sight.clouds[index] = {sight.place.x - drift.x, static_cast<double>(layer.height) - sight.height, sight.place.z - drift.z};
    }

    const Layer& caster = *getCaster(options);
    const std::array<float, 4> shape{caster.coverage, caster.density, caster.shadow, 0.0F};
    if (caster.shadow > 0.0F && (field.shape != shape || !field.shadow.isValid())) {
        if (!field.shadow.isValid()) {
            field.shadow = device.createRenderTarget(side, side, {.filter = graphics::Texture::Filter::Linear, .colorSpace = graphics::Texture::ColorSpace::Linear}, {.colors = {kFormat}, .announcesLoss = false});
        }
        field.shape = shape;
        field.waits = true;
    }
}

// The layer that casts the picture passes from the picture to its mean as the light sinks, so the share that every surface takes and the strength of the picture together keep the mean light at every height of the sun.
CloudLayers3D::Shadow CloudLayers3D::findShadow(const lighting3d::Environment3D& environment, const SkySight3D& sight, const SkyBodies3D::Body& body, bool throwsPicture) const {
    Shadow shadow;
    const lighting3d::Environment3D::Options& options = environment.getOptions();
    const Layer* caster = getCaster(options);
    for (std::size_t index = 0; index < options.clouds.size(); ++index) {
        const std::optional<Layer>& layer = options.clouds[index];
        if (!layer || !layer->isVisible() || layer->shadow <= 0.0F) {
            continue;
        }

        const float passage = std::max(layer->thickness, kPassage);
        const float under = std::clamp((static_cast<float>(sight.clouds[index].y) + layer->thickness) / passage, 0.0F, 1.0F);
        const float mean = 1.0F - under * layer->shadow * (1.0F - getMeanLight(*layer));
        const float climb = std::clamp((body.toward.y - kLowLight) / (kHighLight - kLowLight), 0.0F, 1.0F);
        const float thrown = &*layer == caster && !throwsPicture ? climb * climb * (3.0F - 2.0F * climb) : 0.0F;
        const float light = std::lerp(mean, 1.0F, thrown);
        shadow.light *= light;
        if (thrown <= 0.0F) {
            continue;
        }

        const auto field = std::ranges::find_if(fields, [&](const Field& entry) { return entry.world == sight.world && entry.environment == environment.getId(); });
        const double area = static_cast<double>(layer->size) * static_cast<double>(kClouds);
        const math::DVec3& origin = sight.world->getOrigin();
        shadow.picture = field->shadow.getTexture();
        shadow.area = static_cast<float>(area);
        shadow.level = static_cast<float>(static_cast<double>(layer->height) + static_cast<double>(layer->thickness) * 0.5 + options.atmosphere.seaLevel - origin.y);
        shadow.top = shadow.level + layer->thickness * 0.5F;
        shadow.passage = passage;
        shadow.offset = {getSharedOffset(origin.x - field->drift[index].x, area, index), getSharedOffset(origin.z - field->drift[index].z, area, index)};
        shadow.strength = thrown / light;
    }

    return shadow;
}

// The clouds draw from the farthest layer to the closest one, and each layer takes the light that the layers over it let through.
CloudLayers3D::Block CloudLayers3D::makeBlock(const lighting3d::Environment3D::Options& options, const SkySight3D& sight, float scale, Share share) noexcept {
    std::array<std::size_t, lighting3d::Environment3D::kMaxCloudLayers> order{0, 1};
    if (getAway(options.clouds[1].value_or(Layer{}), sight.clouds[1].y) > getAway(options.clouds[0].value_or(Layer{}), sight.clouds[0].y)) {
        std::swap(order[0], order[1]);
    }

    const bool veiled = isVeiled(options, sight);
    Block block{.air = AirOptics3D(options.atmosphere).getNumbers()};
    std::size_t count = 0;
    for (const std::size_t index : order) {
        const std::optional<Layer>& layer = options.clouds[index];
        if (!layer || !layer->isVisible()) {
            continue;
        }

        const bool before = veiled && !layer->isVolume();
        if (share != Share::Flat && before != (share == Share::Before)) {
            continue;
        }

        float above = 1.0F;
        for (const std::optional<Layer>& other : options.clouds) {
            above *= other && other->isVisible() && other->height > layer->height ? getMeanLight(*other) : 1.0F;
        }

        const double area = static_cast<double>(layer->size) * static_cast<double>(kClouds);
        const math::Color color = layer->color.getLinear();
        block.place[count] = {getSharedOffset(sight.clouds[index].x, area, index), getSharedOffset(sight.clouds[index].z, area, index), static_cast<float>(1.0 / area), layer->height};
        block.shape[count] = {layer->coverage, layer->density, getMeanThickness(*layer), above};
        block.color[count] = {color.r, color.g, color.b, share == Share::Behind && layer->isVolume() ? 1.0F : 0.0F};
        ++count;
    }

    block.eye = {static_cast<float>(sight.height), static_cast<float>(count), static_cast<float>(kTileSide), 0.0F};
    std::size_t place = 0;
    for (const SkyBodies3D::Body& body : {sight.bodies.sun, sight.bodies.moon}) {
        const math::Vec3 light = body.getShine() / scale;
        block.toward[place] = {body.toward.x, body.toward.y, body.toward.z, body.edge};
        block.light[place] = {light.x, light.y, light.z, 0.0F};
        ++place;
    }
    return block;
}

bool CloudLayers3D::isVeiled(const lighting3d::Environment3D::Options& options, const SkySight3D& sight) noexcept {
    const std::optional<Layer>& first = options.clouds[0];
    const std::optional<Layer>& second = options.clouds[1];
    if (!first || !second || !first->isVisible() || !second->isVisible() || first->isVolume() == second->isVolume()) {
        return false;
    }

    const std::size_t body = first->isVolume() ? 0 : 1;
    const std::size_t flat = 1 - body;
    return getAway(*options.clouds[flat], sight.clouds[flat].y) <= getAway(*options.clouds[body], sight.clouds[body].y);
}

// The meters between the height of an eye and the closest part of a layer, whose base stands at a rise over the eye.
double CloudLayers3D::getAway(const Layer& layer, double rise) noexcept {
    const double top = rise + static_cast<double>(layer.thickness);
    return rise <= 0.0 && top >= 0.0 && layer.isVolume() ? 0.0 : std::min(std::abs(rise), std::abs(top));
}

void CloudLayers3D::bind(gpu::Device::Bindings& bindings, const AirTables3D::Sky& sky) const {
    const gpu::Device::Sampler linear = device.getSampler({.filter = graphics::Texture::Filter::Linear});
    bindings.textures[kTextures] = tile.get();
    bindings.samplers[kTextures] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat, .wrapV = graphics::Texture::Wrap::Repeat, .mipmaps = true, .anisotropy = std::min(8, device.getGpu().getCapabilities().maxAnisotropy)});
    bindings.textures[kTextures + 1] = sky.through;
    bindings.samplers[kTextures + 1] = linear;
    bindings.textures[kTextures + 2] = sky.scattered;
    bindings.samplers[kTextures + 2] = linear;
}

// A direction d meets the flat layer at a height h over the eye at d h / d.y, and an eye that stood s behind this one over the clouds saw that place along d h / d.y + s, which is d + s d.y / h but for its length, a linear map of d. It moves nothing at the horizon, where the clouds are far away.
CloudLayers3D::WayBack CloudLayers3D::getWayBack(const lighting3d::Environment3D::Options& options, const Places& now, const Places& before) noexcept {
    std::size_t closest = options.clouds.size();
    for (std::size_t index = 0; index < options.clouds.size(); ++index) {
        const bool shows = options.clouds[index] && options.clouds[index]->isVisible();
        if (shows && (closest == options.clouds.size() || std::abs(now[index].y) < std::abs(now[closest].y))) {
            closest = index;
        }
    }

    const math::DVec3 step = now[closest] - before[closest];
    const double rise = std::copysign(std::max(std::abs(now[closest].y), kLeastRise), now[closest].y);
    WayBack back{.turn = math::Mat4::identity(), .side = rise > 0.0 ? 1.0F : -1.0F};
    back.turn.values[4] = static_cast<float>(step.x / rise);
    back.turn.values[6] = static_cast<float>(step.z / rise);
    return back;
}

void CloudLayers3D::draw() {
    if (fields.empty()) {
        return;
    }

    if (!tile.isValid()) {
        tile = device.makeImage({.width = kTileSide, .height = kTileSide, .mipLevels = kTileLevels, .format = kFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-clouds3d-tile"}, false);
        tileWaits = true;
    }

    if (tileWaits) {
        drawTile();
        tileWaits = false;
    }

    for (Field& field : fields) {
        if (field.waits) {
            drawShadow(field);
            field.waits = false;
        }
    }
}

void CloudLayers3D::endFrame(std::uint64_t frame) {
    std::erase_if(fields, [frame](const Field& field) { return field.usedFrame + kKeptFrames < frame; });
    if (fields.empty()) {
        tile = {};
    }
}

void CloudLayers3D::refill() noexcept {
    tileWaits = true;
    for (Field& field : fields) {
        field.waits = field.shadow.isValid();
    }
}

CloudLayers3D::Field& CloudLayers3D::find(const RenderWorld3D* world, std::uint32_t environment, std::uint64_t frame) {
    auto found = std::ranges::find_if(fields, [world, environment](const Field& field) { return field.world == world && field.environment == environment; });
    if (found == fields.end()) {
        found = fields.insert(fields.end(), Field{.world = world, .environment = environment});
    }

    found->usedFrame = frame;
    return *found;
}

const CloudLayers3D::Layer* CloudLayers3D::getCaster(const lighting3d::Environment3D::Options& options) noexcept {
    const auto found = std::ranges::find_if(options.clouds, [](const std::optional<Layer>& layer) { return layer && layer->isVisible(); });
    return found != options.clouds.end() ? &**found : nullptr;
}

// The shape s of the clouds is spread evenly from 0 to 1, and the thickness is (s - 1 + c) / e between 0 and 1 for a coverage c and an edge e, so the mean of the light exp(-k t) is a sum of the open sky, the edges and the whole clouds.
float CloudLayers3D::getMeanLight(const Layer& layer) noexcept {
    const float fade = kPass * layer.density;
    const float edge = std::min(layer.coverage, kEdge);
    const float edges = -kEdge * std::expm1(-fade * edge / kEdge) / fade;
    return 1.0F - layer.coverage + edges + (layer.coverage - edge) * std::exp(-fade);
}

float CloudLayers3D::getMeanThickness(const Layer& layer) noexcept {
    return layer.coverage <= kEdge ? layer.coverage / (2.0F * kEdge) : 1.0F - kEdge / (2.0F * layer.coverage);
}

float CloudLayers3D::getSharedOffset(double meters, double area, std::size_t layer) noexcept {
    const double share = meters / area + static_cast<double>(layer) * kApart;
    return static_cast<float>(share - std::floor(share));
}

void CloudLayers3D::drawTile() {
    beginPicture(tile.get(), kTileSide, Picture::Tile);
    device.getGpu().applyBindings({});
    endPicture();
    device.getGpu().generateMipmaps(tile.get());
}

void CloudLayers3D::drawShadow(Field& field) {
    gpu::Device& gpu = device.getGpu();
    beginPicture(field.shadow.getTexture().getResource()->getImage(), side, Picture::Shadow);
    gpu::Device::Bindings bindings;
    bindings.textures[0] = tile.get();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat, .wrapV = graphics::Texture::Wrap::Repeat, .mipmaps = true});
    gpu.applyBindings(bindings);
    gpu.applyUniforms(0, std::as_bytes(std::span(field.shape)));
    endPicture();
}

// Begins the pass of a picture with the pipeline that draws it, which the turn of its vertex stage follows, since a block reaches only the pipeline before it.
void CloudLayers3D::beginPicture(gpu::Device::Image image, int texels, Picture picture) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Pipeline pipeline = getPipeline(picture);
    const gpu::Device::ColorAttachment color{.image = image, .load = gpu::Device::Load::DontCare, .store = gpu::Device::Store::Store};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-clouds3d-pass"});
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(texels), static_cast<float>(texels)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(pipeline);
    const std::array<float, 4> turn{1.0F, 0.0F, 0.0F, 1.0F};
    gpu.applyUniforms(1, std::as_bytes(std::span(turn)));
}

void CloudLayers3D::endPicture() {
    device.getGpu().draw(0, 3, 1);
    composer.endPass();
}

gpu::Device::Pipeline CloudLayers3D::getPipeline(Picture picture) {
    if (shader == nullptr) {
        shader = &shaders.get("clouds3d");
    }

    const auto key = static_cast<std::uint64_t>(picture);
    if (const gpu::Device::Pipeline found = shader->findPipeline(key); found.isValid()) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = kFormat};
    const graphics::Shader::Program& made = shader->getProgram(device, kPrograms[static_cast<std::size_t>(picture)]);
    return shader->keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .label = "haylen-clouds3d"}));
}

} // namespace haylen::graphics3d
