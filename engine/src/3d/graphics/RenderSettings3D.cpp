#include "haylen/3d/graphics/RenderSettings3D.hpp"

#include <cstdint>
#include <format>
#include <optional>
#include <string>

namespace haylen::graphics3d {

RenderSettings3D RenderSettings3D::readSection(const core::JsonReader& section, const Quality3D& start) {
    section.requireObject(kKeys);
    RenderSettings3D settings;
    settings.features = Features3D::readSection(section.getValue());

    if (const std::optional<core::JsonReader> lights = section.find("lights")) {
        const std::int64_t count = lights->readInteger();
        if (count < 1 || count > kMaxLights) {
            lights->fail(std::format("a whole number from 1 to {}", kMaxLights));
        }

        settings.lights = static_cast<std::uint32_t>(count);
    }

    if (const std::optional<core::JsonReader> size = section.find("decalTextureSize")) {
        settings.decalTextureSize = size->readWhole<int>();
        if (!isDecalTextureSize(settings.decalTextureSize)) {
            size->fail(std::format("a power of 2 from {} to {}", kMinDecalTextureSize, kMaxDecalTextureSize));
        }
    }

    if (const std::optional<core::JsonReader> points = section.find("maxPoints")) {
        settings.maxPoints = points->readWhole<std::size_t>();
        if (settings.maxPoints < kMinPointBudget || settings.maxPoints > kMaxPointBudget) {
            points->fail(std::format("a whole number from {} to {}", kMinPointBudget, kMaxPointBudget));
        }
    }

    settings.quality = start;
    settings.readQuality(section);
    settings.readCamera(section);
    return settings;
}

// The quality gives the values of a new camera, and each key of the section then changes one of them.
void RenderSettings3D::readQuality(const core::JsonReader& section) {
    if (const std::optional<core::JsonReader> chosen = section.find("quality")) {
        quality = Quality3D::read(*chosen, quality, lights);
        sizeNamed = chosen->getValue().is_string() || chosen->find("preset") || chosen->find("resolutionScale");
    }

    if (const std::optional<core::JsonReader> antialiasing = section.find("antialiasing")) {
        const bool named = antialiasing->getValue().is_string() && !antialiasing->getValue().get_ref<const std::string&>().empty();
        if (!named && !antialiasing->getValue().is_null()) {
            antialiasing->fail("the name of an antialiasing, such as \"temporal\", \"fxaa\" or \"smaa\", or null for none");
        }

        quality.antialiasing = named ? antialiasing->readText() : std::string{};
    }

    if (const std::optional<core::JsonReader> samples = section.find("samples")) {
        quality.samples = Quality3D::readSamples(*samples);
    }

    if (const std::optional<core::JsonReader> scale = section.find("resolutionScale")) {
        quality.resolutionScale = Quality3D::readResolutionScale(*scale);
        sizeNamed = true;
    }

    quality.check(features, lights);
}

void RenderSettings3D::readCamera(const core::JsonReader& section) {
    quality.applyTo(camera);
    if (const std::optional<core::JsonReader> toneMapping = section.find("toneMapping")) {
        const std::string name = toneMapping->readText();
        if (name.empty()) {
            toneMapping->fail("the name of a tone mapping, such as \"agx\", \"aces\", \"reinhard\", \"cineon\", \"neutral\" or \"none\"");
        }

        camera.post.toneMapping = name;
    }

    if (const std::optional<core::JsonReader> upscaling = section.find("upscaling")) {
        camera.upscaling = upscaling->readName<Camera3D::Upscaling>();
    }

    if (const std::optional<core::JsonReader> sharpness = section.find("sharpness")) {
        camera.sharpness = sharpness->readFloat(0.0F, 1.0F);
    }
}

} // namespace haylen::graphics3d
