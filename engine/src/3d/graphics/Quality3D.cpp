#include "haylen/3d/graphics/Quality3D.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "3d/graphics/DeviceSupport3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"

namespace haylen::graphics3d {

Quality3D::Shadows Quality3D::Shadows::resolve(const lighting3d::Light3D& light) const noexcept {
    return {.mapSize = light.shadowMapSize.value_or(mapSize), .cascades = light.shadowCascades.value_or(cascades), .distance = light.shadowDistance.value_or(distance), .filter = light.shadowFilter.value_or(filter)};
}

bool Quality3D::Clouds::isResolution(float value) noexcept {
    return value == 1.0F || value == 0.5F || value == 0.25F;
}

Quality3D Quality3D::getPreset(Preset preset) {
    Quality3D quality;
    switch (preset) {
    case Preset::Low:
        quality.shadows.mapSize = 512;
        quality.shadows.cascades = 2;
        quality.lightProbes.raysPerFrame = 8192;
        quality.voxels = {.resolution = 64, .blocksPerFrame = 8};
        quality.fog = {.resolution = Fog::kMinResolution, .slices = Fog::kMinSlices};
        quality.clouds.volumes = false;
        quality.samples = 1;
        quality.resolutionScale = 0.75F;
        break;
    case Preset::Medium:
        quality.shadows.cascades = 3;
        quality.lightProbes.raysPerFrame = 16384;
        quality.voxels = {.resolution = 64, .blocksPerFrame = 16};
        quality.fog = {.resolution = 1.0F / 24.0F, .slices = 48};
        quality.clouds = {.resolution = 0.25F, .steps = 32, .lightSteps = 3};
        quality.antialiasing = "fxaa";
        quality.samples = 1;
        break;
    case Preset::High:
        quality.antialiasing = "temporal";
        break;
    }

    return quality;
}

Quality3D Quality3D::getDefault(const gpu::Device::Capabilities& device) {
    Quality3D quality;
    if (device.mobileGpu) {
        quality = getPreset(DeviceSupport3D(device).getTier() == Tier3D::Modern ? Preset::Medium : Preset::Low);

        // Where nothing measures the GPU, the size of the views starts from the density of the screen and grows with the pace of the frames.
        quality.resolutionScale = device.gpuTiming ? quality.resolutionScale : 1.0F;
    }

    quality.adaptive = Adaptive{};
    return quality;
}

Quality3D Quality3D::read(const core::JsonReader& reader, const Quality3D& start, std::uint32_t budget) {
    // clang-format off
    const auto readPreset = [&start](const core::JsonReader& name) {
        Quality3D preset = getPreset(name.readName<Preset>());
        preset.adaptive = start.adaptive;
        return preset;
    };
    // clang-format on
    if (reader.getValue().is_string()) {
        return readPreset(reader);
    }

    if (!reader.getValue().is_object()) {
        reader.fail("the name of a preset, \"low\", \"medium\" or \"high\", or an object with the values of a quality");
    }

    reader.requireObject(kKeys);
    const std::optional<core::JsonReader> preset = reader.find("preset");
    Quality3D quality = preset ? readPreset(*preset) : start;
    if (const std::optional<core::JsonReader> values = reader.find("shadows")) {
        quality.readShadows(*values);
    }

    if (const std::optional<core::JsonReader> count = reader.find("lights")) {
        const std::int64_t taken = count->readInteger();
        if (taken < 1 || taken > budget) {
            count->fail(std::format("a whole number from 1 to {}, the lights that \"graphics3d.lights\" of \"haylen.json\" makes room for", budget));
        }

        quality.lights = static_cast<std::uint32_t>(taken);
    }

    if (const std::optional<core::JsonReader> probes = reader.find("reflectionProbes")) {
        probes->requireObject(ReflectionProbes::kKeys);
        if (const std::optional<core::JsonReader> faces = probes->find("facesPerFrame")) {
            quality.reflectionProbes.facesPerFrame = faces->readWhole<int>();
            if (quality.reflectionProbes.facesPerFrame < 1 || quality.reflectionProbes.facesPerFrame > lighting3d::ReflectionProbe3D::kMaxFacesPerFrame) {
                faces->fail(std::format("a whole number from 1 to {}", lighting3d::ReflectionProbe3D::kMaxFacesPerFrame));
            }
        }
    }

    if (const std::optional<core::JsonReader> probes = reader.find("lightProbes")) {
        probes->requireObject(LightProbes::kKeys);
        if (const std::optional<core::JsonReader> rays = probes->find("raysPerFrame")) {
            quality.lightProbes.raysPerFrame = rays->readWhole<int>();
            if (quality.lightProbes.raysPerFrame < LightProbes::kMinRays || quality.lightProbes.raysPerFrame > LightProbes::kMaxRays) {
                rays->fail(std::format("a whole number from {} to {}", LightProbes::kMinRays, LightProbes::kMaxRays));
            }
        }
    }

    if (const std::optional<core::JsonReader> values = reader.find("voxels")) {
        quality.readVoxels(*values);
    }

    if (const std::optional<core::JsonReader> values = reader.find("fog")) {
        quality.readFog(*values);
    }

    if (const std::optional<core::JsonReader> values = reader.find("clouds")) {
        quality.readClouds(*values);
    }

    if (const std::optional<core::JsonReader> values = reader.find("levels")) {
        quality.readDetailLevels(*values);
    }

    if (const std::optional<core::JsonReader> name = reader.find("antialiasing")) {
        quality.antialiasing = name->getValue().is_null() ? std::string{} : name->readText();
    }

    if (const std::optional<core::JsonReader> count = reader.find("samples")) {
        quality.samples = count->getValue().is_null() ? std::nullopt : std::optional(readSamples(*count));
    }

    if (const std::optional<core::JsonReader> scale = reader.find("resolutionScale")) {
        quality.resolutionScale = readResolutionScale(*scale);
    }

    if (const std::optional<core::JsonReader> values = reader.find("adaptive")) {
        quality.readAdaptive(*values);
    }

    return quality;
}

// The value `true` takes the defaults, `false` holds the quality, and an object takes the defaults for the options that it leaves out.
void Quality3D::readAdaptive(const core::JsonReader& reader) {
    if (reader.getValue().is_boolean()) {
        adaptive = reader.readBool() ? std::optional(Adaptive{}) : std::nullopt;
        return;
    }

    if (!reader.getValue().is_object()) {
        reader.fail("true, false or an object with the options that change");
    }

    reader.requireObject(Adaptive::kKeys);
    Adaptive options;
    if (const std::optional<core::JsonReader> seconds = reader.find("budget")) {
        options.budget = seconds->readFloat();
        if (*options.budget <= 0.0F) {
            seconds->fail("a number of seconds above 0, such as 0.014");
        }
    }

    if (const std::optional<core::JsonReader> scale = reader.find("minScale")) {
        options.minScale = scale->readFloat(kMinAdaptiveScale, 1.0F);
    }

    for (const auto& [key, field] : {std::pair{"resolution", &Adaptive::resolution}, {"clouds", &Adaptive::clouds}, {"shadows", &Adaptive::shadows}, {"probes", &Adaptive::probes}, {"thermal", &Adaptive::thermal}, {"powerSaving", &Adaptive::powerSaving}}) {
        if (const std::optional<core::JsonReader> value = reader.find(key)) {
            options.*field = value->readBool();
        }
    }

    adaptive = options;
}

void Quality3D::readShadows(const core::JsonReader& reader) {
    reader.requireObject(Shadows::kKeys);
    if (const std::optional<core::JsonReader> size = reader.find("mapSize")) {
        shadows.mapSize = size->readWhole<int>();
        if (!lighting3d::Light3D::isShadowMapSize(shadows.mapSize)) {
            size->fail(std::format("a power of 2 from {} to {}", lighting3d::Light3D::kMinShadowMapSize, lighting3d::Light3D::kMaxShadowMapSize));
        }
    }

    if (const std::optional<core::JsonReader> count = reader.find("cascades")) {
        shadows.cascades = count->readWhole<int>();
        if (shadows.cascades < 1 || shadows.cascades > lighting3d::Light3D::kMaxShadowCascades) {
            count->fail(std::format("a whole number from 1 to {}", lighting3d::Light3D::kMaxShadowCascades));
        }
    }

    if (const std::optional<core::JsonReader> reach = reader.find("distance")) {
        shadows.distance = reach->readFloat();
        if (shadows.distance <= 0.0F) {
            reach->fail("a number of meters above 0");
        }
    }

    if (const std::optional<core::JsonReader> name = reader.find("filter")) {
        shadows.filter = name->readName<lighting3d::Light3D::ShadowFilter>();
    }
}

void Quality3D::readVoxels(const core::JsonReader& reader) {
    reader.requireObject(Voxels::kKeys);
    if (const std::optional<core::JsonReader> count = reader.find("resolution")) {
        voxels.resolution = count->readWhole<int>();
        if (!Voxels::isResolution(voxels.resolution)) {
            count->fail(std::format("a multiple of {} from {} to {}", Voxels::kStep, Voxels::kMinResolution, Voxels::kMaxResolution));
        }
    }

    if (const std::optional<core::JsonReader> blocks = reader.find("blocksPerFrame")) {
        voxels.blocksPerFrame = blocks->readWhole<int>();
        if (voxels.blocksPerFrame < 1 || voxels.blocksPerFrame > Voxels::kMaxBlocks) {
            blocks->fail(std::format("a whole number from 1 to {}", Voxels::kMaxBlocks));
        }
    }
}

void Quality3D::readFog(const core::JsonReader& reader) {
    reader.requireObject(Fog::kKeys);
    if (const std::optional<core::JsonReader> cells = reader.find("resolution")) {
        fog.resolution = cells->readFloat(Fog::kMinResolution, Fog::kMaxResolution);
    }

    if (const std::optional<core::JsonReader> count = reader.find("slices")) {
        fog.slices = count->readWhole<int>();
        if (fog.slices < Fog::kMinSlices || fog.slices > Fog::kMaxSlices) {
            count->fail(std::format("a whole number from {} to {}", Fog::kMinSlices, Fog::kMaxSlices));
        }
    }
}

void Quality3D::readClouds(const core::JsonReader& reader) {
    reader.requireObject(Clouds::kKeys);
    if (const std::optional<core::JsonReader> value = reader.find("volumes")) {
        clouds.volumes = value->readBool();
    }

    if (const std::optional<core::JsonReader> share = reader.find("resolution")) {
        clouds.resolution = share->readFloat();
        if (!Clouds::isResolution(clouds.resolution)) {
            share->fail("1, 0.5 or 0.25");
        }
    }

    if (const std::optional<core::JsonReader> count = reader.find("steps")) {
        clouds.steps = count->readWhole<int>();
        if (clouds.steps < Clouds::kMinSteps || clouds.steps > Clouds::kMaxSteps) {
            count->fail(std::format("a whole number from {} to {}", Clouds::kMinSteps, Clouds::kMaxSteps));
        }
    }

    if (const std::optional<core::JsonReader> count = reader.find("lightSteps")) {
        clouds.lightSteps = count->readWhole<int>();
        if (clouds.lightSteps < 1 || clouds.lightSteps > Clouds::kMaxLightSteps) {
            count->fail(std::format("a whole number from 1 to {}", Clouds::kMaxLightSteps));
        }
    }
}

void Quality3D::readDetailLevels(const core::JsonReader& reader) {
    reader.requireObject(Levels::kKeys);
    if (const std::optional<core::JsonReader> pixels = reader.find("trianglePixels")) {
        levels.trianglePixels = pixels->readFloat(Levels::kMinPixels, Levels::kMaxPixels);
    }
}

int Quality3D::readSamples(const core::JsonReader& reader) {
    const int count = reader.readWhole<int>();
    if (count != 1 && count != 2 && count != 4 && count != 8) {
        reader.fail("1, 2, 4 or 8");
    }

    return count;
}

float Quality3D::readResolutionScale(const core::JsonReader& reader) {
    return reader.readFloat(0.25F, 4.0F);
}

void Quality3D::check(const Features3D& features, std::uint32_t budget) const {
    if (!lighting3d::Light3D::isShadowMapSize(shadows.mapSize)) {
        throw std::invalid_argument(std::format("The shadow maps of a quality of 3D take a power of 2 from {} to {} texels on a side, not {}.", lighting3d::Light3D::kMinShadowMapSize, lighting3d::Light3D::kMaxShadowMapSize, shadows.mapSize));
    }

    if (shadows.cascades < 1 || shadows.cascades > lighting3d::Light3D::kMaxShadowCascades) {
        throw std::invalid_argument(std::format("The shadows of a quality of 3D take from 1 to {} cascades, not {}.", lighting3d::Light3D::kMaxShadowCascades, shadows.cascades));
    }

    if (!(std::isfinite(shadows.distance) && shadows.distance > 0.0F)) {
        throw std::invalid_argument("The shadow distance of a quality of 3D must be a finite number of meters above 0.");
    }

    if (lights && (*lights < 1 || *lights > budget)) {
        throw std::invalid_argument(std::format("The lights of a quality of 3D must be from 1 to {}, the lights that \"graphics3d.lights\" of \"haylen.json\" makes room for, not {}.", budget, *lights));
    }

    if (reflectionProbes.facesPerFrame < 1 || reflectionProbes.facesPerFrame > lighting3d::ReflectionProbe3D::kMaxFacesPerFrame) {
        throw std::invalid_argument(std::format("The reflection probes of a quality of 3D draw from 1 to {} faces in a frame, not {}.", lighting3d::ReflectionProbe3D::kMaxFacesPerFrame, reflectionProbes.facesPerFrame));
    }

    if (lightProbes.raysPerFrame < LightProbes::kMinRays || lightProbes.raysPerFrame > LightProbes::kMaxRays) {
        throw std::invalid_argument(std::format("The light probes of a quality of 3D trace from {} to {} rays in a frame, not {}.", LightProbes::kMinRays, LightProbes::kMaxRays, lightProbes.raysPerFrame));
    }

    if (!Voxels::isResolution(voxels.resolution)) {
        throw std::invalid_argument(std::format("The volumes of voxels of a quality of 3D take a multiple of {} from {} to {} voxels along their width, not {}.", Voxels::kStep, Voxels::kMinResolution, Voxels::kMaxResolution, voxels.resolution));
    }

    if (voxels.blocksPerFrame < 1 || voxels.blocksPerFrame > Voxels::kMaxBlocks) {
        throw std::invalid_argument(std::format("The volumes of voxels of a quality of 3D fill from 1 to {} blocks in a frame, not {}.", Voxels::kMaxBlocks, voxels.blocksPerFrame));
    }

    if (!(fog.resolution >= Fog::kMinResolution && fog.resolution <= Fog::kMaxResolution)) {
        throw std::invalid_argument(std::format("The resolution of the fog of a quality of 3D must be a number from {} to {}.", Fog::kMinResolution, Fog::kMaxResolution));
    }

    if (fog.slices < Fog::kMinSlices || fog.slices > Fog::kMaxSlices) {
        throw std::invalid_argument(std::format("The fog of a quality of 3D takes from {} to {} slices, not {}.", Fog::kMinSlices, Fog::kMaxSlices, fog.slices));
    }

    if (!(levels.trianglePixels >= Levels::kMinPixels && levels.trianglePixels <= Levels::kMaxPixels)) {
        throw std::invalid_argument(std::format("The triangles of the levels of detail of a quality of 3D take from {} to {} pixels.", Levels::kMinPixels, Levels::kMaxPixels));
    }

    if (!Clouds::isResolution(clouds.resolution)) {
        throw std::invalid_argument("The resolution of the clouds of a quality of 3D must be 1, 0.5 or 0.25.");
    }

    if (clouds.steps < Clouds::kMinSteps || clouds.steps > Clouds::kMaxSteps) {
        throw std::invalid_argument(std::format("The clouds of a quality of 3D take from {} to {} steps along a ray, not {}.", Clouds::kMinSteps, Clouds::kMaxSteps, clouds.steps));
    }

    if (clouds.lightSteps < 1 || clouds.lightSteps > Clouds::kMaxLightSteps) {
        throw std::invalid_argument(std::format("The clouds of a quality of 3D take from 1 to {} steps toward a light, not {}.", Clouds::kMaxLightSteps, clouds.lightSteps));
    }

    if (samples && samples != 1 && samples != 2 && samples != 4 && samples != 8) {
        throw std::invalid_argument(std::format("The samples of a quality of 3D must be 1, 2, 4 or 8, not {}. Leave them out for the count that suits the device.", *samples));
    }

    if (adaptive && adaptive->budget && !(std::isfinite(*adaptive->budget) && *adaptive->budget > 0.0F)) {
        throw std::invalid_argument("The budget of an adaptive quality of 3D must be a finite number of seconds above 0, such as 0.014.");
    }

    if (adaptive && !(adaptive->minScale >= kMinAdaptiveScale && adaptive->minScale <= 1.0F)) {
        throw std::invalid_argument(std::format("The smallest scale of an adaptive quality of 3D must be a number from {} to 1.", kMinAdaptiveScale));
    }

    Camera3D::checkResolutionScale(resolutionScale);
    if (shadows.filter == lighting3d::Light3D::ShadowFilter::Pcf) {
        return;
    }

    const std::array<std::string_view, 1> needed{shadows.filter == lighting3d::Light3D::ShadowFilter::Pcss ? "pcss" : "moments"};
    if (const std::optional<std::string_view> missing = features.findMissing(needed); missing && !missing->empty()) {
        const std::string_view name = core::EnumNames<lighting3d::Light3D::ShadowFilter>::name(shadows.filter);
        throw std::invalid_argument(features.describeMissingFor(std::format("The shadow filter \"{}\" of the quality", name), *missing, "pick the filter \"pcf\""));
    }
}

void Quality3D::applyTo(Camera3D& camera) const {
    camera.antialiasing = antialiasing;
    camera.resolutionScale = resolutionScale;
}

} // namespace haylen::graphics3d
