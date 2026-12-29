#include "3d/graphics/EnvironmentBaker3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <span>
#include <string>
#include <utility>

#include "3d/graphics/AirOptics3D.hpp"
#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Mat3.hpp"

namespace haylen::graphics3d {

EnvironmentBaker3D::EnvironmentBaker3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, Tier3D tier, int shadowSide) : device(graphics), composer(frames), shaders(packages), airTables(graphics, frames, packages), clouds(graphics, frames, packages, shadowSide), pace(tier == Tier3D::Modern ? kModernClouds : kPortableClouds), skyShaders(graphics) {}

bool EnvironmentBaker3D::canBake(const gpu::Device::Capabilities& capabilities) noexcept {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(kFormat);
    return support.render && support.filter && support.mipmaps;
}

std::optional<EnvironmentBaker3D::Bake> EnvironmentBaker3D::request(const lighting3d::Environment3D& environment, const SkySight3D& sight, std::uint64_t frame) {
    if (!canBake(device.getGpu().getCapabilities())) {
        return std::nullopt;
    }

    const lighting3d::Environment3D::Options& options = environment.getOptions();
    SkySight3D place = getPlace(options, sight);
    clouds.place(place, environment, frame);
    Entry& entry = find(environment, place, frame);
    const bool first = entry.usedFrame != frame;
    entry.changingFrames = entry.usedFrame + 1 < frame ? 0 : entry.changingFrames;
    entry.usedFrame = frame;
    countWaiter(entry, frame);

    // The entry takes the turn that the request serves, by which the other requests of the frame find it, while its bodies stay those of the last bake, so a sky that turns slowly adds up to the next one.
    entry.sight.turn = place.turn;
    if (!takePrograms(entry, options)) {
        return entry.drawn ? std::optional(makeBake(entry, options, frame)) : std::nullopt;
    }

    // A change of the options bakes only what it changes: the sky draws its cubes again, and the ambient light works out its harmonics again, while the rotation, the intensities of the ambient light and the reflection and the background take effect at once.
    const bool shaded = options.sky == lighting3d::Environment3D::Sky::Shader;
    const bool reloaded = shaded && entry.shaderVersion != options.shader.getVersion();
    if (entry.bakedVersion != environment.getVersion() || reloaded) {
        const lighting3d::Environment3D::Options& baked = entry.baked;
        const bool follows = !reloaded && canFollow(entry, options, place);
        const bool airChanged = options.atmosphere != baked.atmosphere || options.clouds != baked.clouds;
        const bool painted = options.sky == lighting3d::Environment3D::Sky::Gradient;
        const bool gradientChanged = painted && options.gradient != baked.gradient;
        const bool valuesChanged = options.values != baked.values;
        const bool skyChanged = entry.bakedVersion == 0 || reloaded || options.shader != baked.shader || valuesChanged || options.sky != baked.sky || options.color != baked.color || options.texture != baked.texture || options.faces != baked.faces || options.gradient != baked.gradient || airChanged || options.resolution != baked.resolution;
        const bool dimsColor = options.ambient == lighting3d::Environment3D::Ambient::Sky && !takesSkyLight(options) && options.intensity != baked.intensity;
        const bool ambientChanged = skyChanged || dimsColor || options.ambient != baked.ambient || options.ambientColor != baked.ambientColor || options.groundColor != baked.groundColor || options.ambientHarmonics != baked.ambientHarmonics;
        entry.baked = options;
        entry.bakedVersion = environment.getVersion();
        entry.shaderVersion = shaded ? options.shader.getVersion() : 0U;
        takeShaderTextures(entry);
        // The light of a sky that follows comes with its bake, while an ambient light of its own colors needs none and takes them at once.
        const bool ambientStarts = ambientChanged && (!follows || !takesSkyLight(options));
        if (ambientStarts) {
            holdIrradiance(entry);
        }

        if (follows) {
            entry.skyMoved = entry.skyMoved || airChanged || gradientChanged || valuesChanged;
        } else if (skyChanged) {
            takeSight(entry, place);
            prepareImages(entry, options.resolution);
            entry.bakesSky = true;
            ++entry.revision;
        }

        // The cubes and the harmonics hold the sky at an intensity of 1, so a sky that fades bakes nothing and shows its new brightness at once.
        const float light = getSkyLight(entry);
        if (light != entry.light) {
            entry.light = light;
            ++entry.revision;
        }

        if (ambientStarts) {
            entry.bakesHarmonics = !workOutIrradiance(entry);
            entry.awaitsHarmonics = false;
            ++entry.harmonicsRequest;
        }
    }

    // The light of an atmosphere follows the sun, the moon and the height of the eye: its brightness at once, and its cube and its harmonics through bakes that take the newest sky as they begin, so the light moves on while the sun moves in every frame. A sky that jumped, or that of another world, bakes whole in this frame, so no frame shows the hue of the old one at the brightness of the new one.
    if (!entry.sight.isNear(place, kNearMeters, kNearShare) || !entry.sight.bodies.isNear(place.bodies)) {
        if (place.hasJumpedFrom(entry.sight)) {
            holdIrradiance(entry);
            entry.bakesSky = true;
            entry.bakesHarmonics = takesSkyLight(entry.baked);
            ++entry.harmonicsRequest;
            ++entry.revision;
        } else {
            entry.skyMoved = true;
        }
        takeSight(entry, place);
    }

    // Two eyes far apart stand under other clouds, and one bake serves both, so the first one of each frame places them.
    if (first) {
        followClouds(entry, place);
        entry.timePassed = entry.timePassed || (shaded && options.lightInterval > 0.0F && SkyShader3D::readsTime(options.shader) && hasPassed(entry, static_cast<double>(options.lightInterval)));
    }

    // A sky whose textures stream bakes again as larger levels arrive, until its cube shows all it can, and then lets go of them. Its harmonics stay, since the small levels hold the same light.
    if (!entry.bakesSky && entry.missingLevels > 0 && askLevels(entry) < entry.missingLevels) {
        entry.bakesSky = true;
        ++entry.revision;
    }

    if (entry.awaitsTextures && !isEmptied(entry)) {
        entry.awaitsTextures = false;
        entry.bakesSky = true;
        entry.bakesHarmonics = takesSkyLight(entry.baked);
        ++entry.revision;
    }

    return makeBake(entry, options, frame);
}

EnvironmentBaker3D::Bake EnvironmentBaker3D::makeBake(const Entry& entry, const lighting3d::Environment3D::Options& options, std::uint64_t frame) {
    const bool follows = isFollowing(entry, frame);
    Bake bake{.cube = entry.cube.get(), .levels = entry.levels, .light = entry.light, .reflectionIntensity = options.reflectionIntensity * entry.light, .ambient = entry.harmonicsKnown, .revision = entry.revision, .steadyRevision = entry.revision - entry.timedRevisions, .number = entry.number, .complete = !entry.bakesSky && !entry.awaitsTextures && entry.missingLevels == 0 && !follows, .follows = follows, .blends = entry.cubeBlend > 0, .pending = entry.awaitsPrograms, .changes = isChanging(entry, frame) && entry.changingFrames < kMaxChangingFrames};
    const float light = entry.holdsShares ? entry.light : 1.0F;
    const float ambientLight = options.ambientIntensity * light;
    for (std::size_t index = 0; index < bake.irradiance.size(); ++index) {
        const std::array<float, 4>& value = entry.irradiance[index];
        bake.irradiance[index] = {value[0] * ambientLight, value[1] * ambientLight, value[2] * ambientLight, 0.0F};
    }

    // The constant harmonic of the illuminance is pi times the mean of the radiance.
    const std::array<float, 4>& constant = entry.irradiance[0];
    bake.meanLight = math::Vec3{constant[0], constant[1], constant[2]} * (kConstantHarmonic * light / math::Math::kPi);
    return bake;
}

void EnvironmentBaker3D::refresh(const lighting3d::Environment3D& environment) {
    Entry& entry = find(environment, {}, bakedFrame);
    entry.bakesSky = true;
    entry.bakesHarmonics = takesSkyLight(entry.baked);
    ++entry.revision;
}

void EnvironmentBaker3D::bake(std::uint64_t frame) {
    if (bakedFrame == frame) {
        return;
    }

    bakedFrame = frame;
    clouds.draw();
    for (Entry& entry : entries) {
        if (entry.awaitsPrograms) {
            continue;
        }

        entry.changingFrames = isChanging(entry, frame) ? entry.changingFrames + 1 : 0;
        if (entry.bakesSky || entry.bakesHarmonics) {
            // An environment that no view asks for in the frame bakes too, whose programs may compile again since the device changed.
            if (areProgramsReady(entry.baked)) {
                bakeEntry(entry, frame);
            }
        } else if (entry.usedFrame == frame) {
            followSky(entry, frame);
        }
    }

    airTables.draw(frame);
}

bool EnvironmentBaker3D::isWaiting(std::uint64_t frame) const noexcept {
    return std::ranges::any_of(entries, [frame](const Entry& entry) { return entry.awaitedFrame == frame && entry.waiters > 0 && !entry.harmonicsKnown; });
}

bool EnvironmentBaker3D::isFollowing(std::uint64_t frame) const noexcept {
    return std::ranges::any_of(entries, [frame](const Entry& entry) { return entry.usedFrame == frame && isFollowing(entry, frame); });
}

void EnvironmentBaker3D::endFrame(std::uint64_t frame) {
    std::erase_if(entries, [frame](const Entry& entry) { return entry.usedFrame + kKeptFrames < frame; });
    airTables.endFrame(frame);
    clouds.endFrame(frame);
}

void EnvironmentBaker3D::forgetReads() {
    lifetime.restart();
    for (Entry& entry : entries) {
        entry.awaitsHarmonics = false;
    }
}

void EnvironmentBaker3D::refill() {
    airTables.refill();
    clouds.refill();
    for (Entry& entry : entries) {
        // The cubes lost what they held, so an entry has no bake to show until its programs compiled again.
        entry.drawn = false;
        entry.awaitsTextures = isEmptied(entry);
        // The program of a shader compiles again too, and its sky bakes as a new one once it did.
        if (entry.baked.sky == lighting3d::Environment3D::Sky::Shader) {
            entry.bakedVersion = 0;
            entry.harmonicsKnown = false;
            ++entry.revision;
            continue;
        }

        entry.bakesSky = true;
        entry.bakesHarmonics = takesSkyLight(entry.baked) && (!entry.awaitsTextures || !entry.harmonicsKnown);
        ++entry.revision;
    }
}

// The bakes of an atmosphere belong to a world and to the height of the eye, and those of a sky that moves with the time to the views or to a capture. An eye that no bake of the environment serves takes one that the frame does not use, so an eye that climbs keeps the light that it stood in until the new one arrives, and otherwise a bake of its own.
EnvironmentBaker3D::Entry& EnvironmentBaker3D::find(const lighting3d::Environment3D& environment, const SkySight3D& sight, std::uint64_t frame) {
    const std::uint32_t id = environment.getId();
    // clang-format off
    const auto found = std::ranges::find_if(entries, [&](const Entry& entry) {
        return entry.environment.getId() == id && entry.sight.isNear(sight, kNearMeters, kNearShare) && entry.sight.turn == sight.turn && entry.sight.captured == sight.captured;
    });
    const auto left = std::ranges::find_if(entries, [&](const Entry& entry) {
        return entry.environment.getId() == id && entry.usedFrame != frame && entry.sight.captured == sight.captured;
    });
    // clang-format on
    if (found != entries.end()) {
        return *found;
    }

    return left != entries.end() ? *left : entries.emplace_back(Entry{.environment = environment, .number = ++lastNumber, .sight = sight});
}

SkySight3D EnvironmentBaker3D::getPlace(const lighting3d::Environment3D::Options& options, const SkySight3D& sight) {
    using Sky = lighting3d::Environment3D::Sky;
    if (options.sky != Sky::Shader) {
        return options.sky == Sky::Atmosphere ? sight : SkySight3D{};
    }

    const bool readsBodies = SkyShader3D::readsBodies(options.shader);
    if (!readsBodies && !SkyShader3D::readsTime(options.shader)) {
        return {};
    }

    SkySight3D place{.world = sight.world, .time = sight.time, .captured = sight.captured};
    if (readsBodies) {
        place.bodies = sight.bodies;
        place.turn = sight.turn;
    }

    return place;
}

// The shader and the programs are both asked, so they compile side by side.
bool EnvironmentBaker3D::takePrograms(Entry& entry, const lighting3d::Environment3D::Options& options) {
    entry.awaitsPrograms = false;
    const bool ready = areProgramsReady(options);
    const bool taken = options.sky != lighting3d::Environment3D::Sky::Shader || takeShader(entry, options);
    entry.awaitsPrograms = entry.awaitsPrograms || !ready;
    return ready && taken;
}

bool EnvironmentBaker3D::isCompiling(const lighting3d::Environment3D& environment) {
    if (!canBake(device.getGpu().getCapabilities())) {
        return false;
    }

    const lighting3d::Environment3D::Options& options = environment.getOptions();
    const bool ready = areProgramsReady(options);
    if (options.sky != lighting3d::Environment3D::Sky::Shader) {
        return !ready;
    }

    SkyShader3D::check(options.shader);
    return !ready || skyShaders.getFaceState(options.shader, kFormat) == gpu::Device::PipelineState::Compiling;
}

EnvironmentBaker3D::Program EnvironmentBaker3D::getSourceProgram(const lighting3d::Environment3D::Options& options) noexcept {
    using Sky = lighting3d::Environment3D::Sky;
    switch (options.sky) {
    case Sky::Panorama:
        return Program::Panorama;
    case Sky::Cube:
        return Program::Cube;
    case Sky::Faces:
        return Program::Faces;
    case Sky::Atmosphere:
        return CloudLayers3D::isVisible(options) ? Program::AtmosphereClouds : Program::Atmosphere;
    default:
        return Program::Analytic;
    }
}

bool EnvironmentBaker3D::blendsCubes(const lighting3d::Environment3D::Options& options) const noexcept {
    const bool pictured = CloudLayers3D::isVisible(options) || options.sky == lighting3d::Environment3D::Sky::Shader;
    return pictured && device.getGpu().getCapabilities().getFormat(kFormat).blend;
}

bool EnvironmentBaker3D::areProgramsReady(const lighting3d::Environment3D::Options& options) {
    using Sky = lighting3d::Environment3D::Sky;
    bool ready = getProgram(Program::Filter).advance(device);
    if (options.sky != Sky::Shader) {
        ready = getProgram(getSourceProgram(options)).advance(device) && ready;
    }

    if (takesSkyLight(options)) {
        ready = getProgram(Program::Harmonics).advance(device) && ready;
    }

    if (blendsCubes(options)) {
        ready = getProgram(Program::Blend).advance(device) && ready;
    }

    if (options.sky == Sky::Atmosphere) {
        ready = airTables.isReady() && ready;
        ready = (!CloudLayers3D::isVisible(options) || clouds.isReady()) && ready;
    }

    return ready;
}

bool EnvironmentBaker3D::takeShader(Entry& entry, const lighting3d::Environment3D::Options& options) {

    const bool taken = entry.bakedVersion != 0 && entry.baked.sky == options.sky && entry.baked.shader == options.shader && entry.shaderVersion == options.shader.getVersion();
    if (taken) {
        return true;
    }

    SkyShader3D::check(options.shader);
    const gpu::Device::PipelineState state = skyShaders.getFaceState(options.shader, kFormat);
    entry.awaitsPrograms = state == gpu::Device::PipelineState::Compiling;
    return state == gpu::Device::PipelineState::Ready || (state == gpu::Device::PipelineState::Failed && entry.bakedVersion == 0);
}

void EnvironmentBaker3D::takeShaderTextures(Entry& entry) {
    entry.shaderTextures.clear();
    const lighting3d::Environment3D::Options& options = entry.baked;
    if (options.sky != lighting3d::Environment3D::Sky::Shader) {
        return;
    }

    for (const graphics::Shader::TextureSlot& slot : options.shader.getTextures()) {
        if (graphics::Texture texture = options.values.getTextureAt(options.shader, slot.slot); texture.isValid()) {
            entry.shaderTextures.push_back(std::move(texture));
        }
    }
}

void EnvironmentBaker3D::countWaiter(Entry& entry, std::uint64_t frame) noexcept {
    entry.waiters = entry.awaitedFrame == frame ? entry.waiters + 1 : 1;
    entry.awaitedFrame = frame;
}

void EnvironmentBaker3D::excuse(const lighting3d::Environment3D& environment, const SkySight3D& sight, std::uint64_t frame) {
    --find(environment, getPlace(environment.getOptions(), sight), frame).waiters;
}

const lighting3d::Environment3D* EnvironmentBaker3D::findReady(std::uint32_t id) const noexcept {
    const auto found = std::ranges::find_if(entries, [id](const Entry& entry) { return entry.environment.getId() == id && entry.bakedVersion != 0 && entry.harmonicsKnown; });
    return found != entries.end() ? &found->environment : nullptr;
}

void EnvironmentBaker3D::takeSight(Entry& entry, const SkySight3D& sight) {
    entry.sight = sight;
    entry.light = getSkyLight(entry);
}

float EnvironmentBaker3D::getSkyLight(const Entry& entry) noexcept {
    const lighting3d::Environment3D::Options& options = entry.baked;
    return options.sky == lighting3d::Environment3D::Sky::Atmosphere ? AirOptics3D(options.atmosphere).getScale(entry.sight) * options.intensity : options.intensity;
}

bool EnvironmentBaker3D::hasPassed(const Entry& entry, double seconds) noexcept {
    const double passed = entry.sight.time - entry.bakedTime;
    return passed >= seconds || passed < 0.0;
}

void EnvironmentBaker3D::followClouds(Entry& entry, const SkySight3D& sight) const {
    entry.sight.time = sight.time;
    entry.sight.place = sight.place;
    entry.sight.clouds = sight.clouds;
    entry.skyMoved = entry.skyMoved || (hasPassed(entry, pace.seconds) && CloudLayers3D::haveMoved(entry.baked, entry.bakedClouds, sight.clouds, pace.angle));
}

void EnvironmentBaker3D::holdIrradiance(Entry& entry) noexcept {
    entry.blendFrames = 0;
    if (!entry.holdsShares) {
        return;
    }

    entry.holdsShares = false;
    for (std::array<float, 4>& value : entry.irradiance) {
        value = {value[0] * entry.light, value[1] * entry.light, value[2] * entry.light, 0.0F};
    }
}

// The cube of the sky keeps every mip level, which the filter reads by the solid angle of each of its samples, and the reflection cube keeps the levels down to a side of 8 pixels, one roughness for each, from 0 at its first level to 1 at its last.
void EnvironmentBaker3D::prepareImages(Entry& entry, int resolution) {
    if (entry.resolution == resolution && entry.cube.isValid()) {
        return;
    }

    const int steps = std::countr_zero(static_cast<unsigned>(resolution));
    entry.resolution = resolution;
    entry.sourceLevels = steps + 1;
    entry.levels = std::max(steps - 2, 2);
    entry.source = device.makeImage({.type = gpu::Device::TextureType::Cube, .width = resolution, .height = resolution, .layers = 6, .mipLevels = entry.sourceLevels, .format = kFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-environment3d-sky"});
    entry.cube = makeReflectionCube(entry);
    entry.followingCube = {};
}

graphics::GpuObject<gpu::Device::Image> EnvironmentBaker3D::makeReflectionCube(const Entry& entry) {
    return device.makeImage({.type = gpu::Device::TextureType::Cube, .width = entry.resolution, .height = entry.resolution, .layers = 6, .mipLevels = entry.levels, .format = kFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-environment3d-reflection"});
}

bool EnvironmentBaker3D::canFollow(const Entry& entry, const lighting3d::Environment3D::Options& options, const SkySight3D& sight) noexcept {
    using Sky = lighting3d::Environment3D::Sky;
    const lighting3d::Environment3D::Options& baked = entry.baked;
    const bool moves = options.sky == Sky::Atmosphere || options.sky == Sky::Gradient || (options.sky == Sky::Shader && options.shader == baked.shader);
    const bool sameSky = moves && entry.bakedVersion != 0 && baked.sky == options.sky && entry.sight.world == sight.world;
    if (!sameSky || options.resolution != baked.resolution || options.ambient != baked.ambient) {
        return false;
    }

    return options.sky == Sky::Gradient ? !hasJumped(baked, options) : !AirOptics3D(options.atmosphere).hasJumpedFrom(AirOptics3D(baked.atmosphere));
}

bool EnvironmentBaker3D::hasJumped(const lighting3d::Environment3D::Options& before, const lighting3d::Environment3D::Options& now) noexcept {
    const lighting3d::Environment3D::Gradient& old = before.gradient;
    const lighting3d::Environment3D::Gradient& fresh = now.gradient;
    const std::array<std::pair<math::Color, math::Color>, 3> changes{{{old.zenithColor, fresh.zenithColor}, {old.horizonColor, fresh.horizonColor}, {old.groundColor, fresh.groundColor}}};
    float brightest = 0.0F;
    float change = 0.0F;
    for (const auto& [from, to] : changes) {
        const std::array<float, 4> last = toLinear(from, 1.0F);
        const std::array<float, 4> next = toLinear(to, 1.0F);
        for (std::size_t channel = 0; channel < 3; ++channel) {
            brightest = std::max({brightest, last[channel], next[channel]});
            change = std::max(change, std::abs(next[channel] - last[channel]));
        }
    }

    return change > kGradientJump * brightest;
}

bool EnvironmentBaker3D::isFollowing(const Entry& entry, std::uint64_t frame) noexcept {
    return entry.awaitsPrograms || entry.skyMoved || entry.timePassed || entry.followStep > 0 || entry.cubeBlend > 0 || entry.blendFrames > 0 || entry.awaitsHarmonics || entry.changedFrame == frame;
}

bool EnvironmentBaker3D::isChanging(const Entry& entry, std::uint64_t frame) noexcept {
    return entry.bakesHarmonics || isFollowing(entry, frame);
}

std::span<const graphics::Texture> EnvironmentBaker3D::getTextures(const Entry& entry) noexcept {
    using Sky = lighting3d::Environment3D::Sky;
    const lighting3d::Environment3D::Options& options = entry.baked;
    if (options.sky == Sky::Faces) {
        return options.faces;
    }

    if (options.sky == Sky::Shader) {
        return entry.shaderTextures;
    }

    return options.sky == Sky::Panorama || options.sky == Sky::Cube ? std::span<const graphics::Texture>(&options.texture, 1) : std::span<const graphics::Texture>{};
}

bool EnvironmentBaker3D::isEmptied(const Entry& entry) noexcept {
    return std::ranges::any_of(getTextures(entry), [](const graphics::Texture& texture) { return texture.getResource()->isEmptied(); });
}

// Four faces of the cube lie around the width of a panorama, one shows each face of a cube, and a shader may lay a texture over any part of its sky, so it asks for the whole of it.
int EnvironmentBaker3D::askLevels(const Entry& entry) const {
    using Sky = lighting3d::Environment3D::Sky;
    const auto pixels = static_cast<float>(entry.baked.sky == Sky::Panorama ? entry.resolution * 4 : entry.resolution);
    int missing = 0;
    for (const graphics::Texture& texture : getTextures(entry)) {
        if (!texture.isStreamed()) {
            continue;
        }

        if (entry.baked.sky == Sky::Shader) {
            device.requestLevels(texture);
            missing += texture.getLoadedLevel();
            continue;
        }

        device.requestLevels(texture, pixels);
        const auto side = static_cast<float>(std::max(texture.getWidth(), texture.getHeight()));
        const int wanted = static_cast<int>(std::floor(std::log2(std::max(side / pixels, 1.0F))));
        missing += std::max(texture.getLoadedLevel() - wanted, 0);
    }

    return missing;
}

void EnvironmentBaker3D::bakeEntry(Entry& entry, std::uint64_t frame) {
    if (entry.bakesSky) {
        drawSky(entry, frame);
        for (int level = 0; level < entry.levels; ++level) {
            for (int face = 0; face < 6; ++face) {
                filterLevel(entry, entry.cube.get(), level, face);
            }
        }
        entry.bakesSky = false;
        entry.drawn = true;
        entry.followStep = 0;
        entry.cubeBlend = 0;
    }

    if (entry.bakesHarmonics) {
        drawHarmonics(entry);
        readHarmonics(entry, false);
        entry.bakesHarmonics = false;
    }
}

// A bake that began goes on to its end whatever the sky does meanwhile, and the next one takes the newest sky, so a sun that moves in every frame never holds the light back. The views of the frame read the cube before it changes places with the new one, since they took it before the bake.
void EnvironmentBaker3D::followSky(Entry& entry, std::uint64_t frame) {
    blendIrradiance(entry, frame);
    if (entry.cubeBlend > 0) {
        blendCube(entry, frame);
        return;
    }

    if (entry.followStep == 0) {
        if ((!entry.skyMoved && !entry.timePassed) || entry.awaitsHarmonics) {
            return;
        }

        entry.followsTime = !entry.skyMoved;
        drawSky(entry, frame);
        if (takesSkyLight(entry.baked)) {
            drawHarmonics(entry);
            readHarmonics(entry, true);
        }
        entry.followStep = 1;
        return;
    }

    if (!entry.followingCube.isValid()) {
        entry.followingCube = makeReflectionCube(entry);
    }

    for (int level = 0; level < entry.levels; ++level) {
        filterLevel(entry, entry.followingCube.get(), level, entry.followStep - 1);
    }

    ++entry.followStep;
    if (entry.followStep < kFollowSteps) {
        return;
    }

    // The clouds and the pictures of a shader in a sharp reflection would jump from one cube to the next.
    entry.followStep = 0;
    if (blendsCubes(entry.baked)) {
        entry.cubeBlend = pace.blendFrames;
    } else {
        showCube(entry, frame);
    }
}

// Each frame lays the new cube over the one that the views read by 1 over the frames that are left, which moves it by the same share in every frame, and the last one shows the new cube itself.
void EnvironmentBaker3D::blendCube(Entry& entry, std::uint64_t frame) {
    const float share = 1.0F / static_cast<float>(entry.cubeBlend);
    --entry.cubeBlend;
    if (entry.cubeBlend == 0) {
        showCube(entry, frame);
        return;
    }

    gpu::Device& gpu = device.getGpu();
    gpu::Device::Bindings bindings;
    bindings.textures[0] = entry.followingCube.get();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = true});
    const SourceBlock block{.settings = {1.0F, 0.0F, share, 0.0F}};
    for (int level = 0; level < entry.levels; ++level) {
        for (int face = 0; face < 6; ++face) {
            const int side = entry.resolution >> level;
            const FaceBlock faceBlock = makeFaceBlock(face, side);
            beginFace(entry.cube.get(), level, face, side, getPipeline(Program::Blend), gpu::Device::Load::Keep);
            gpu.applyBindings(bindings);
            gpu.applyUniforms(kFaceBlock, std::as_bytes(std::span(&faceBlock, 1)));
            gpu.applyUniforms(kProgramBlock, std::as_bytes(std::span(&block, 1)));
            gpu.draw(0, 3, 1);
            composer.endPass();
        }
    }
    countRevision(entry);
}

void EnvironmentBaker3D::showCube(Entry& entry, std::uint64_t frame) noexcept {
    std::swap(entry.cube, entry.followingCube);
    entry.changedFrame = frame;
    countRevision(entry);
}

void EnvironmentBaker3D::countRevision(Entry& entry) noexcept {
    ++entry.revision;
    entry.timedRevisions += entry.followsTime ? 1U : 0U;
}

void EnvironmentBaker3D::blendIrradiance(Entry& entry, std::uint64_t frame) noexcept {
    if (entry.blendFrames == 0) {
        return;
    }

    --entry.blendFrames;
    entry.changedFrame = frame;
    const float share = 1.0F - static_cast<float>(entry.blendFrames) / static_cast<float>(kBlendFrames);
    for (std::size_t index = 0; index < entry.irradiance.size(); ++index) {
        for (std::size_t channel = 0; channel < 3; ++channel) {
            entry.irradiance[index][channel] = std::lerp(entry.blendedFrom[index][channel], entry.blendedTo[index][channel], share);
        }
    }
}

// Draws the faces of the sky of an entry, as it is now, with their mip levels, and counts the levels that its streamed textures still lack.
void EnvironmentBaker3D::drawSky(Entry& entry, std::uint64_t frame) {
    entry.missingLevels = askLevels(entry);
    AirTables3D::Sky sky;
    if (entry.baked.sky == lighting3d::Environment3D::Sky::Atmosphere) {
        sky = airTables.request(entry.baked.atmosphere, entry.sight, frame);
        airTables.draw(frame);
    }

    for (int face = 0; face < 6; ++face) {
        drawSource(entry, face, sky);
    }

    device.getGpu().generateMipmaps(entry.source.get());
    entry.skyMoved = false;
    entry.timePassed = false;
    entry.bakedTime = entry.sight.time;
    entry.bakedClouds = entry.sight.clouds;
}

// A sky of one color, a gradient, a studio and the debug faces draw through one program, an atmosphere draws from the table of its sky, and a panorama, a cube and the faces resample their texture, of which a sky of faces reads the one of the face it draws. A shader draws a black sky where it failed to compile, which the device logged. The edges of a panorama meet behind the camera, so its lookups go on around it there.
void EnvironmentBaker3D::drawSource(const Entry& entry, int face, const AirTables3D::Sky& sky) {
    using Sky = lighting3d::Environment3D::Sky;
    const lighting3d::Environment3D::Options& options = entry.baked;
    gpu::Device& gpu = device.getGpu();
    if (options.sky == Sky::Shader) {
        beginPass(entry.source.get(), 0, face, entry.resolution, gpu::Device::Load::Clear);
        if (skyShaders.getFaceState(options.shader, kFormat) == gpu::Device::PipelineState::Ready) {
            skyShaders.drawFace(options.shader, options.values, {.time = entry.sight.time, .lights = true, .bodies = entry.sight.bodies}, face, entry.resolution, 1.0F, kFormat);
        }

        composer.endPass();
        return;
    }

    const FaceBlock faceBlock = makeFaceBlock(face, entry.resolution);
    if (options.sky == Sky::Panorama || options.sky == Sky::Cube || options.sky == Sky::Faces) {
        const graphics::Texture& texture = options.sky == Sky::Faces ? options.faces[static_cast<std::size_t>(face)] : options.texture;
        beginFace(entry.source.get(), 0, face, entry.resolution, getPipeline(getSourceProgram(options)));
        gpu::Device::Bindings bindings;
        bindings.textures[0] = texture.getResource()->getImage();
        bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .wrapU = options.sky == Sky::Panorama ? graphics::Texture::Wrap::Repeat : graphics::Texture::Wrap::Clamp, .mipmaps = true});
        gpu.applyBindings(bindings);
        const SourceBlock block{.settings = {1.0F, texture.isSampledEncoded() ? 1.0F : 0.0F, 1.0F, 0.0F}};
        gpu.applyUniforms(kProgramBlock, std::as_bytes(std::span(&block, 1)));
    } else if (options.sky == Sky::Atmosphere) {
        beginFace(entry.source.get(), 0, face, entry.resolution, getPipeline(getSourceProgram(options)));
        applyAtmosphereBindings(entry, sky);
    } else {
        beginFace(entry.source.get(), 0, face, entry.resolution, getPipeline(Program::Analytic));
        applyAnalyticBindings(options);
    }

    gpu.applyUniforms(kFaceBlock, std::as_bytes(std::span(&faceBlock, 1)));
    gpu.draw(0, 3, 1);
    composer.endPass();
}

void EnvironmentBaker3D::applyAnalyticBindings(const lighting3d::Environment3D::Options& options) const {
    using Sky = lighting3d::Environment3D::Sky;
    const lighting3d::Environment3D::Gradient& gradient = options.gradient;
    const float kind = options.sky == Sky::Gradient ? 1.0F : options.sky == Sky::Studio ? 2.0F : options.sky == Sky::Debug ? 3.0F : 0.0F;
    AnalyticBlock block{
        .settings = {kind, 1.0F, 0.0F, 0.0F},
        .color = toLinear(options.color, 1.0F),
        .zenith = toLinear(gradient.zenithColor, 1.0F),
        .horizon = toLinear(gradient.horizonColor, 1.0F),
        .ground = toLinear(gradient.groundColor, 1.0F),
    };
    for (std::size_t face = 0; face < block.debug.size(); ++face) {
        block.debug[face] = toLinear(math::Color::fromHex(lighting3d::Environment3D::kDebugColors[face]), 1.0F);
    }

    device.getGpu().applyUniforms(kProgramBlock, std::as_bytes(std::span(&block, 1)));
}

// The cube of an atmosphere holds its sky divided by the scale of the table, and leaves out the disks of the sun and the moon, whose light the surfaces take from their lights.
void EnvironmentBaker3D::applyAtmosphereBindings(const Entry& entry, const AirTables3D::Sky& sky) const {
    gpu::Device& gpu = device.getGpu();
    gpu::Device::Bindings bindings;
    bindings.textures[0] = sky.table;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .wrapU = graphics::Texture::Wrap::Repeat});
    const bool cloudy = CloudLayers3D::isVisible(entry.baked);
    if (cloudy) {
        clouds.bind(bindings, sky);
    }
    gpu.applyBindings(bindings);
    if (cloudy) {
        const CloudLayers3D::Block layers = CloudLayers3D::makeBlock(entry.baked, entry.sight, sky.scale, CloudLayers3D::Share::Flat);
        gpu.applyUniforms(CloudLayers3D::kBlock, std::as_bytes(std::span(&layers, 1)));
    }

    const AtmosphereBlock block{.settings = {sky.horizon, sky.rows, 0.0F, 0.0F}};
    gpu.applyUniforms(kProgramBlock, std::as_bytes(std::span(&block, 1)));
}

// Each level of the reflection cube filters the sky at its roughness, and its first level copies the sharp sky.
void EnvironmentBaker3D::filterLevel(const Entry& entry, gpu::Device::Image cube, int level, int face) {
    gpu::Device& gpu = device.getGpu();
    const int side = entry.resolution >> level;
    beginFace(cube, level, face, side, getPipeline(Program::Filter));
    gpu::Device::Bindings bindings;
    bindings.textures[0] = entry.source.get();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = true});
    gpu.applyBindings(bindings);

    const float roughness = static_cast<float>(level) / static_cast<float>(entry.levels - 1);
    const FaceBlock faceBlock = makeFaceBlock(face, side);
    const FilterBlock block{.settings = {roughness, static_cast<float>(entry.resolution), static_cast<float>(entry.sourceLevels), 0.0F}};
    gpu.applyUniforms(kFaceBlock, std::as_bytes(std::span(&faceBlock, 1)));
    gpu.applyUniforms(kProgramBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
    composer.endPass();
}

// The nine harmonics of the radiance of the sky land in a row of nine pixels, each the integral over the faces of a small mip level of the sky.
void EnvironmentBaker3D::drawHarmonics(Entry& entry) {
    if (!entry.harmonics.isValid()) {
        entry.harmonics = device.createRenderTarget(9, 1, {.filter = graphics::Texture::Filter::Nearest}, {.colorFormats = {kFormat}, .announcesLoss = false});
    }

    gpu::Device& gpu = device.getGpu();
    const int level = std::max(std::countr_zero(static_cast<unsigned>(entry.resolution)) - std::countr_zero(static_cast<unsigned>(kHarmonicsSide)), 0);
    const gpu::Device::ColorAttachment color{.image = entry.harmonics.getTexture().getResource()->getImage(), .load = gpu::Device::Load::DontCare, .store = gpu::Device::Store::Store};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-environment3d-harmonics-pass"});
    const math::Rect2D pixels{0.0F, 0.0F, 9.0F, 1.0F};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(getPipeline(Program::Harmonics));
    gpu::Device::Bindings bindings;
    bindings.textures[0] = entry.source.get();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = true});
    gpu.applyBindings(bindings);

    const TurnBlock turn{.turn = {1.0F, 0.0F, 0.0F, 1.0F}};
    const HarmonicsBlock block{.settings = {static_cast<float>(entry.resolution >> level), static_cast<float>(level), 0.0F, 0.0F}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(kProgramBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
    composer.endPass();
}

// The read hands the harmonics of radiance over in a later frame, which turn into the harmonics of illuminance, unless the ambient light changed again since the read started. The first ones of an environment light it at once.
void EnvironmentBaker3D::readHarmonics(Entry& entry, bool blends) {
    const std::uint32_t number = entry.number;
    const std::uint32_t request = entry.harmonicsRequest;
    entry.awaitsHarmonics = true;
    // clang-format off
    device.readTargetLight(entry.harmonics, [this, number, request, blends](core::Result<graphics::Device::TargetLight> light) {
        const auto found = std::ranges::find(entries, number, &Entry::number);
        if (found == entries.end()) {
            return;
        }

        if (found->harmonicsRequest != request) {
            return;
        }

        found->awaitsHarmonics = false;
        const bool moves = blends && found->holdsShares;
        found->harmonicsKnown = true;
        found->holdsShares = true;
        found->blendFrames = 0;
        if (!light.isOk()) {
            core::Log::error("The ambient light of an environment of 3D could not be read back from the GPU, so its surfaces take no ambient light from it: {}", light.getFailure().message);
            found->irradiance = {};
            return;
        }

        Harmonics& taken = moves ? found->blendedTo : found->irradiance;
        for (std::size_t index = 0; index < taken.size(); ++index) {
            const float band = lighting3d::LightHarmonics3D::kIlluminance[index];
            taken[index] = {light.getValue().values[index * 4] * band, light.getValue().values[index * 4 + 1] * band, light.getValue().values[index * 4 + 2] * band, 0.0F};
        }

        if (moves) {
            found->blendedFrom = found->irradiance;
            found->blendFrames = kBlendFrames;
        }
    }, lifetime.getLifetime());
    // clang-format on
}

graphics::ShaderPipeline& EnvironmentBaker3D::getProgram(Program program) {
    if (pipelines.empty()) {
        using Factor = gpu::Device::BlendFactor;
        const graphics::Shader& shader = shaders.get("environment3d");
        for (std::size_t index = 0; index < kPrograms.size(); ++index) {
            gpu::Device::ColorTarget color{.format = kFormat};
            if (index == static_cast<std::size_t>(Program::Blend)) {
                color.blend = {.enabled = true, .sourceColor = Factor::SourceAlpha, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::Zero, .destinationAlpha = Factor::One};
            }

            pipelines.emplace_back(shader, std::string(kPrograms[index]), "environment/", color);
        }
    }

    return pipelines[static_cast<std::size_t>(program)];
}

gpu::Device::Pipeline EnvironmentBaker3D::getPipeline(Program program) {
    return getProgram(program).get(device);
}

void EnvironmentBaker3D::beginPass(gpu::Device::Image image, int level, int face, int side, gpu::Device::Load load) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment color{.image = image, .mipLevel = level, .layer = face, .load = load, .store = gpu::Device::Store::Store};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-environment3d-pass"});
    const auto size = static_cast<float>(side);
    const math::Rect2D pixels{0.0F, 0.0F, size, size};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
}

// Begins the pass of a face of a cube with the pipeline that draws it, which the turn of its vertex stage follows, since a block reaches only the pipeline before it.
void EnvironmentBaker3D::beginFace(gpu::Device::Image image, int level, int face, int side, gpu::Device::Pipeline pipeline, gpu::Device::Load load) {
    beginPass(image, level, face, side, load);
    gpu::Device& gpu = device.getGpu();
    gpu.applyPipeline(pipeline);
    const TurnBlock turn{.turn = {1.0F, 0.0F, 0.0F, 1.0F}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
}

EnvironmentBaker3D::FaceBlock EnvironmentBaker3D::makeFaceBlock(int face, int side) noexcept {
    return {.settings = {static_cast<float>(face), static_cast<float>(side), 0.0F, 0.0F}};
}

// A rotation R of the sky takes the direction d of the sky to R d, so the light it gives a direction d is its light along R^T d. The harmonics of first order are a vector k with f(d) = k . d, which turns into R k, and those of second order a symmetric matrix M with f(d) = d^T M d, which turns into R M R^T, while the constant harmonic stays as it is.
std::array<std::array<float, 4>, 9> EnvironmentBaker3D::turnIrradiance(const std::array<std::array<float, 4>, 9>& irradiance, const math::Quat& rotation) noexcept {
    const math::Mat3 turn = rotation.toMatrix();
    std::array<std::array<float, 4>, 9> turned = irradiance;
    for (std::size_t channel = 0; channel < 3; ++channel) {
        const math::Vec3 first = turn * math::Vec3{irradiance[3][channel], irradiance[1][channel], irradiance[2][channel]};
        turned[3][channel] = first.x;
        turned[1][channel] = first.y;
        turned[2][channel] = first.z;

        const float xy = irradiance[4][channel] * kSecondOrder[0] * 0.5F;
        const float yz = irradiance[5][channel] * kSecondOrder[1] * 0.5F;
        const float zonal = irradiance[6][channel] * kSecondOrder[2];
        const float xz = irradiance[7][channel] * kSecondOrder[3] * 0.5F;
        const float difference = irradiance[8][channel] * kSecondOrder[4];
        const math::Mat3 form = math::Mat3::fromColumns({-zonal + difference, xy, xz}, {xy, -zonal - difference, yz}, {xz, yz, 2.0F * zonal});
        const math::Mat3 second = turn * form * turn.getTransposed();

        turned[4][channel] = 2.0F * second.get(0, 1) / kSecondOrder[0];
        turned[5][channel] = 2.0F * second.get(1, 2) / kSecondOrder[1];
        turned[6][channel] = 0.5F * second.get(2, 2) / kSecondOrder[2];
        turned[7][channel] = 2.0F * second.get(0, 2) / kSecondOrder[3];
        turned[8][channel] = 0.5F * (second.get(0, 0) - second.get(1, 1)) / kSecondOrder[4];
    }

    return turned;
}

bool EnvironmentBaker3D::takesSkyLight(const lighting3d::Environment3D::Options& options) noexcept {
    return options.ambient == lighting3d::Environment3D::Ambient::Sky && options.sky != lighting3d::Environment3D::Sky::Color;
}

// Ambient harmonics give their illuminance at once, a sky of one color gives every surface the illuminance of pi times its radiance, as an ambient light of one color does, and a sky of two halves gives a surface that faces up by the cosine c of its angle the illuminance pi (1 + c) / 2 of the half above and pi (1 - c) / 2 of the half below, which the constant harmonic and the harmonic along the up axis hold exactly.
bool EnvironmentBaker3D::workOutIrradiance(Entry& entry) {
    using Ambient = lighting3d::Environment3D::Ambient;
    const lighting3d::Environment3D::Options& options = entry.baked;
    if (takesSkyLight(options)) {
        return false;
    }

    // Harmonics of radiance turn into harmonics of illuminance through the cosine lobe of each band.
    if (options.ambient == Ambient::Harmonics) {
        for (std::size_t index = 0; index < entry.irradiance.size(); ++index) {
            const math::Vec3& radiance = options.ambientHarmonics[index];
            entry.irradiance[index] = {radiance.x * lighting3d::LightHarmonics3D::kIlluminance[index], radiance.y * lighting3d::LightHarmonics3D::kIlluminance[index], radiance.z * lighting3d::LightHarmonics3D::kIlluminance[index], 0.0F};
        }

        entry.harmonicsKnown = true;
        return true;
    }

    const bool skyColor = options.ambient == Ambient::Sky;
    const std::array<float, 4> above = skyColor ? toLinear(options.color, options.intensity) : toLinear(options.ambientColor, 1.0F);
    const std::array<float, 4> below = options.ambient == Ambient::Hemisphere ? toLinear(options.groundColor, 1.0F) : above;
    const float half = 3.14159265F * 0.5F;
    entry.irradiance = {};
    for (std::size_t channel = 0; channel < 3; ++channel) {
        entry.irradiance[0][channel] = half * (above[channel] + below[channel]) / kConstantHarmonic;
        entry.irradiance[1][channel] = half * (above[channel] - below[channel]) / kUpHarmonic;
    }
    entry.harmonicsKnown = true;
    return true;
}

std::array<float, 4> EnvironmentBaker3D::toLinear(math::Color color, float scale) noexcept {
    const math::Color linear = color.getLinear();
    return {linear.r * scale, linear.g * scale, linear.b * scale, 1.0F};
}

} // namespace haylen::graphics3d
