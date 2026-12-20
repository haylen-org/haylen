#include "haylen/3d/graphics/Features3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

Features3D::Features3D() noexcept : kept((std::uint32_t{1} << kFeatures.size()) - 1U) {}

Features3D Features3D::readSection(const core::Json& section) {
    Features3D features;
    if (!section.is_object()) {
        throw std::invalid_argument("The \"graphics3d\" section of \"haylen.json\" must be an object, such as {\"features\": [\"shadows\"]}.");
    }

    for (const auto& [key, value] : section.items()) {
        if (std::ranges::find(kKeys, key) == kKeys.end()) {
            throw std::invalid_argument(std::format("Unknown key \"{}\" in the \"graphics3d\" section of \"haylen.json\". The section takes \"features\".", key));
        }
    }

    const auto found = section.find("features");
    if (found == section.end()) {
        return features;
    }

    if (!found->is_array()) {
        throw std::invalid_argument("The value of \"graphics3d.features\" in \"haylen.json\" must be a list of the features of 3D the app draws with, such as [\"shadows\", \"materialTextures\"], or [] for an app without 3D.");
    }

    features.declared = true;
    features.kept = 0;
    for (std::size_t index = 0; index < found->size(); ++index) {
        const core::Json& entry = (*found)[index];
        const std::optional<std::size_t> place = entry.is_string() ? find(entry.get_ref<const std::string&>()) : std::nullopt;
        if (!place) {
            throw std::invalid_argument(std::format("Item {} of \"graphics3d.features\" in \"haylen.json\" must be one of \"alphaMask\", \"logarithmicDepth\", \"materialTextures\", \"morphTargets\", \"outlines\", \"screenEffects\", \"shadows\", \"skinning\", \"softShadows\", \"transmission\", \"transparentViews\", \"vertexColors\" and \"weightedTransparency\".", index + 1));
        }

        const std::uint32_t bit = std::uint32_t{1} << *place;
        if ((features.kept & bit) != 0) {
            throw std::invalid_argument(std::format("The feature \"{}\" appears twice in \"graphics3d.features\" in \"haylen.json\".", kFeatures[*place]));
        }

        features.kept |= bit;
    }

    return features;
}

std::optional<std::size_t> Features3D::find(std::string_view feature) noexcept {
    const auto found = std::ranges::find(kFeatures, feature);
    return found == kFeatures.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - kFeatures.begin()));
}

bool Features3D::has(std::string_view feature) const noexcept {
    const std::optional<std::size_t> place = find(feature);
    return place && (kept & (std::uint32_t{1} << *place)) != 0;
}

bool Features3D::keeps(const ShaderFeature& feature) const noexcept {
    for (const std::string_view appFeature : feature.keptBy) {
        if (!appFeature.empty() && has(appFeature)) {
            return true;
        }
    }

    return false;
}

std::vector<std::string_view> Features3D::getLeftOutShaderFeatures() const {
    std::vector<std::string_view> leftOut;
    for (const ShaderFeature& feature : kShaderFeatures) {
        if (!keeps(feature)) {
            leftOut.push_back(feature.name);
        }
    }

    return leftOut;
}

std::optional<std::string_view> Features3D::findMissing(std::span<const std::string_view> shaderFeatures) const noexcept {
    if (!hasAny()) {
        return std::string_view();
    }

    for (const std::string_view shaderFeature : shaderFeatures) {
        const auto found = std::ranges::find(kShaderFeatures, shaderFeature, &ShaderFeature::name);
        if (found != kShaderFeatures.end() && !keeps(*found)) {
            return found->keptBy[0];
        }
    }

    return std::nullopt;
}

std::optional<std::string_view> Features3D::findMissingPackage(std::string_view package) const {
    const auto found = std::ranges::find(kPackages, package, &Package::name);
    if (found == kPackages.end()) {
        throw std::invalid_argument(std::format("The shader package \"{}\" is no shader package of 3D.", package));
    }

    if (!hasAny()) {
        return std::string_view();
    }

    for (const std::string_view needed : found->needs) {
        if (!needed.empty() && !has(needed)) {
            return needed;
        }
    }

    return std::nullopt;
}

std::string Features3D::describeMissing(std::string_view feature) {
    if (feature.empty()) {
        return "The app draws in 3D, while \"graphics3d.features\" in \"haylen.json\" is an empty list, which leaves 3D out of the app. List the features of 3D the app draws with, or remove the key so the app keeps every feature.";
    }

    return std::format("The draw needs the feature of 3D \"{}\", which \"graphics3d.features\" in \"haylen.json\" does not list, so the app holds no shaders for it. Add \"{}\" to \"graphics3d.features\", or remove the key so the app keeps every feature.", feature, feature);
}

} // namespace haylen::graphics3d
