#include "haylen/3d/graphics/MaterialPresets3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/Wind3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

Material3D::Options MaterialPresets3D::getOptions(Preset preset) {
    switch (preset) {
    case Preset::ColorMap:
        return {.model = Material3D::Model::Unlit, .toneMapped = false};
    case Preset::Cut:
    case Preset::Dissolve:
        return {.alphaMode = Material3D::AlphaMode::Mask, .doubleSided = true};
    case Preset::FlakedPaint:
        return {.baseColor = {0.55F, 0.04F, 0.05F}, .metallic = 0.3F, .roughness = 0.45F, .clearcoat = 1.0F, .clearcoatRoughness = 0.03F, .flakes = 0.55F, .flakeDensity = 140.0F, .flakeTilt = 0.35F, .flakeRoughness = 0.25F, .flakeColor = {1.0F, 0.75F, 0.7F}};
    case Preset::Foliage:
        return {.alphaMode = Material3D::AlphaMode::Mask, .doubleSided = true};
    case Preset::FrostedGlass:
        return {.roughness = 0.45F, .transmission = 1.0F, .ior = 1.5F, .refraction = Material3D::Refraction::Planar, .thickness = 0.01F};
    case Preset::Hologram:
        return {.model = Material3D::Model::Unlit, .alphaMode = Material3D::AlphaMode::Blend};
    case Preset::Ice:
        return {.roughness = 0.12F, .transmission = 0.9F, .ior = 1.31F, .refraction = Material3D::Refraction::Planar, .thickness = 0.2F, .attenuationColor = {0.62F, 0.86F, 0.95F}, .attenuationDistance = 0.4F};
    case Preset::SeeThrough:
        return {.alphaMode = Material3D::AlphaMode::Hashed};
    case Preset::Shield:
        return {.model = Material3D::Model::Unlit, .alphaMode = Material3D::AlphaMode::Blend, .doubleSided = true, .softDistance = 0.02F};
    case Preset::Silhouette:
        return {.model = Material3D::Model::Unlit, .baseColor = {0.25F, 0.65F, 1.0F, 0.6F}, .alphaMode = Material3D::AlphaMode::Blend, .depthWrite = Material3D::DepthWrite::Never, .depthTest = Material3D::DepthTest::Farther};
    case Preset::Water:
        return {.alphaMode = Material3D::AlphaMode::Blend};
    case Preset::Brick:
    case Preset::Checker:
    case Preset::Lava:
    case Preset::Marble:
    case Preset::Wet:
    case Preset::Wood:
        break;
    }

    return {};
}

std::string_view MaterialPresets3D::getSurface(Preset preset) noexcept {
    switch (preset) {
    case Preset::FlakedPaint:
    case Preset::FrostedGlass:
    case Preset::Ice:
    case Preset::Silhouette:
        return {};
    case Preset::Foliage:
        return "foliage";
    case Preset::Water:
        return "water";
    case Preset::Hologram:
    case Preset::Shield:
        return "energy";
    case Preset::Brick:
    case Preset::Checker:
    case Preset::ColorMap:
    case Preset::Cut:
    case Preset::Dissolve:
    case Preset::Lava:
    case Preset::Marble:
    case Preset::SeeThrough:
    case Preset::Wet:
    case Preset::Wood:
        break;
    }

    return "effects";
}

void MaterialPresets3D::writeValues(Preset preset, Material3D& material) {
    const std::string_view surface = getSurface(preset);
    if (surface == "effects") {
        writeEffects(preset, material);
        writePattern(preset, material);
    } else if (surface == "energy") {
        writeEnergy(preset, material);
    } else if (surface == "foliage") {
        write(material, std::array<Value, 2>{{{"foliage_color", {0.13F, 0.3F, 0.05F, 1.0F}, 4}, {"foliage_settings", {0.8F, 1.0F, 0.0F, 0.0F}, 4}}});
        Wind3D{}.writeTo(material);
    } else if (surface == "water") {
        write(material, std::array<Value, 4>{{{"water_color", {0.02F, 0.12F, 0.16F, 0.85F}, 4}, {"water_foam", {0.9F, 0.95F, 1.0F, 0.3F}, 4}, {"water_surface", {0.05F, 0.2F, 2.0F, 0.5F}, 4}, {"water_transmission", {0.0F, 1.0F, 4.0F, 0.0F}, 4}}});
    }
}

void MaterialPresets3D::checkOption(Preset preset, std::string_view option, std::string_view textures) {
    const std::string_view surface = getSurface(preset);
    const auto unread = std::ranges::find(kUnreadOptions, option, &UnreadOption::name);
    if (surface.empty() || unread == kUnreadOptions.end()) {
        return;
    }

    const std::string_view name = core::EnumNames<Preset>::name(preset);
    const std::string_view value = surface == "effects" ? unread->effects : surface == "energy" ? unread->energy : surface == "foliage" ? unread->foliage : unread->water;
    if (value.empty()) {
        throw std::invalid_argument(std::format("The preset \"{}\" never reads \"{}\", so leave it out.", name, option));
    }

    throw std::invalid_argument(std::format("The preset \"{}\" takes its {} from \"{}\" in \"{}\", not from \"{}\".", name, unread->subject, value, option == "baseColorTexture" ? textures : "values", option));
}

Material3D MaterialPresets3D::create(Preset preset, const Shaders3D& shaders) {
    Material3D::Options options = getOptions(preset);
    if (const std::string_view surface = getSurface(preset); !surface.empty()) {
        options.shader = shaders.getSurface(surface);
    }

    Material3D material = Material3D::create(options);
    writeValues(preset, material);
    return material;
}

void MaterialPresets3D::write(Material3D& material, std::span<const Value> values) {
    for (const Value& value : values) {
        material.set(value.name, std::span(value.numbers).first(value.count));
    }
}

// The texture of a preset starts as a picture that loads as usual, whose sRGB values the sampler does not decode. Every effect starts off with numbers that suit it once its amount rises, so an app adds a dissolve or the rain to any of these materials with one value.
void MaterialPresets3D::writeEffects(Preset preset, Material3D& material) {
    write(material, std::array<Value, 13>{{
                        {"surface_color", {1.0F, 1.0F, 1.0F, 1.0F}, 4},
                        {"surface_roughness", {0.8F}},
                        {"surface_texture_encoded", {1.0F}},
                        {"pattern_size", {1.0F, 1.0F, 1.0F}, 3},
                        {"color_map_range", {0.0F, 1.0F}, 2},
                        {"dissolve_size", {0.15F}},
                        {"dissolve_edge_width", {0.08F}},
                        {"dissolve_edge_color", {8.0F, 2.0F, 0.3F}, 3},
                        {"cut_inside_color", {0.45F, 0.08F, 0.05F, 1.0F}, 4},
                        {"cut_edge_color", {1.0F, 0.6F, 0.2F}, 3},
                        {"see_through_feather", {0.3F}},
                        {"wet_puddle_size", {1.5F}},
                        {"wet_puddles", {0.5F}},
                    }});
    if (preset == Preset::Dissolve) {
        material.set("dissolve_amount", 0.5F);
    } else if (preset == Preset::Cut) {
        write(material, std::array<Value, 1>{{{"cut_plane", {0.0F, 1.0F, 0.0F, 1.0F}, 4}}});
    } else if (preset == Preset::Wet) {
        material.set("wet_amount", 1.0F);
    }
}

void MaterialPresets3D::writePattern(Preset preset, Material3D& material) {
    Pattern pattern = Pattern::None;
    if (preset == Preset::Brick) {
        pattern = Pattern::Brick;
        write(material, std::array<Value, 7>{{{"pattern_first", {0.36F, 0.1F, 0.06F}, 3}, {"pattern_second", {0.42F, 0.4F, 0.36F}, 3}, {"pattern_size", {0.24F, 0.08F, 0.24F}, 3}, {"pattern_gap", {0.012F}}, {"pattern_relief", {0.004F}}, {"pattern_variation", {0.35F}}, {"surface_roughness", {0.85F}}}});
    } else if (preset == Preset::Checker) {
        pattern = Pattern::Checker;
        write(material, std::array<Value, 4>{{{"pattern_first", {0.75F, 0.75F, 0.75F}, 3}, {"pattern_second", {0.06F, 0.06F, 0.07F}, 3}, {"pattern_size", {0.5F, 0.5F, 0.5F}, 3}, {"surface_roughness", {0.5F}}}});
    } else if (preset == Preset::ColorMap) {
        pattern = Pattern::ColorMap;
    } else if (preset == Preset::Lava) {
        pattern = Pattern::Lava;
        write(material, std::array<Value, 9>{{{"pattern_first", {0.04F, 0.03F, 0.028F}, 3}, {"pattern_second", {1.0F, 0.2F, 0.025F}, 3}, {"pattern_size", {0.35F, 0.35F, 0.35F}, 3}, {"pattern_gap", {0.35F}}, {"pattern_relief", {0.02F}}, {"pattern_variation", {0.6F}}, {"pattern_speed", {0.02F}}, {"pattern_glow", {6.0F}}, {"surface_roughness", {0.9F}}}});
    } else if (preset == Preset::Marble) {
        pattern = Pattern::Marble;
        write(material, std::array<Value, 7>{{{"pattern_first", {0.85F, 0.84F, 0.82F}, 3}, {"pattern_second", {0.2F, 0.21F, 0.24F}, 3}, {"pattern_size", {0.5F, 0.5F, 0.5F}, 3}, {"pattern_gap", {0.06F}}, {"pattern_turbulence", {1.2F}}, {"pattern_variation", {0.3F}}, {"surface_roughness", {0.15F}}}});
    } else if (preset == Preset::Wood) {
        pattern = Pattern::Wood;
        write(material, std::array<Value, 7>{{{"pattern_first", {0.42F, 0.23F, 0.1F}, 3}, {"pattern_second", {0.2F, 0.09F, 0.035F}, 3}, {"pattern_size", {0.04F, 0.04F, 0.04F}, 3}, {"pattern_relief", {0.0003F}}, {"pattern_turbulence", {2.5F}}, {"pattern_variation", {0.5F}}, {"surface_roughness", {0.55F}}}});
    }

    material.set("pattern_kind", static_cast<float>(pattern));
}

void MaterialPresets3D::writeEnergy(Preset preset, Material3D& material) {
    write(material, std::array<Value, 8>{{
                        {"energy_color", {0.15F, 0.7F, 1.0F, 1.0F}, 4},
                        {"energy_additive", {1.0F}},
                        {"line_size", {0.02F}},
                        {"net_size", {0.25F}},
                        {"contact_width", {0.25F}},
                        {"hit_color", {2.0F, 2.0F, 2.5F}, 3},
                        {"hit_speed", {2.0F}},
                        {"hit_duration", {0.8F}},
                    }});
    if (preset == Preset::Hologram) {
        write(material, std::array<Value, 9>{{{"energy_fill", {0.25F}}, {"energy_rim", {1.5F}}, {"energy_rim_power", {2.0F}}, {"line_strength", {0.6F}}, {"line_speed", {0.03F}}, {"energy_flicker", {0.15F}}, {"jitter_distance", {0.03F}}, {"jitter_height", {0.08F}}, {"jitter_speed", {8.0F}}}});
    } else {
        write(material, std::array<Value, 5>{{{"energy_fill", {0.04F}}, {"energy_rim", {1.2F}}, {"energy_rim_power", {3.0F}}, {"net_strength", {0.7F}}, {"contact_strength", {1.5F}}}});
    }
}

} // namespace haylen::graphics3d
