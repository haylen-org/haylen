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
            throw std::invalid_argument(std::format("Item {} of \"graphics3d.features\" in \"haylen.json\" must be one of {}.", index + 1, listNames()));
        }

        const std::uint32_t bit = std::uint32_t{1} << *place;
        if ((features.kept & bit) != 0) {
            throw std::invalid_argument(std::format("The feature \"{}\" appears twice in \"graphics3d.features\" in \"haylen.json\".", kFeatures[*place]));
        }

        features.kept |= bit;
    }

    return features;
}

Features3D Features3D::of(std::span<const std::string_view> names, std::string_view place) {
    // A list without names keeps the plain surfaces, since only an empty list of the app leaves 3D out, so the features stay undeclared.
    Features3D features;
    features.kept = 0;
    for (const std::string_view name : names) {
        const std::optional<std::size_t> found = find(name);
        if (!found) {
            throw std::invalid_argument(std::format("{} name \"{}\", while a feature of 3D is one of {}.", place, name, listNames()));
        }

        const std::uint32_t bit = std::uint32_t{1} << *found;
        if ((features.kept & bit) != 0) {
            throw std::invalid_argument(std::format("{} name \"{}\" twice.", place, name));
        }

        features.kept |= bit;
    }

    return features;
}

Features3D Features3D::borrowingFrom(const Features3D& other, std::string_view otherApp) const {
    if (!hasAny()) {
        return *this;
    }

    Features3D features = *this;
    features.host = otherApp;
    features.leftOutByHost = kept & ~other.kept;
    features.kept = kept & other.kept;
    features.declared = declared || other.declared;
    return features;
}

std::string Features3D::listNames() {
    std::string names;
    for (std::size_t index = 0; index < kFeatures.size(); ++index) {
        const std::string_view separator = index == 0 ? "" : index + 1 == kFeatures.size() ? " and " : ", ";
        names += std::format("{}\"{}\"", separator, kFeatures[index]);
    }

    return names;
}

std::optional<std::size_t> Features3D::find(std::string_view feature) noexcept {
    const auto found = std::ranges::find(kFeatures, feature);
    return found == kFeatures.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - kFeatures.begin()));
}

bool Features3D::has(std::string_view feature) const noexcept {
    const std::optional<std::size_t> place = find(feature);
    return place && (kept & (std::uint32_t{1} << *place)) != 0;
}

bool Features3D::isLeftOutByHost(std::string_view feature) const noexcept {
    const std::optional<std::size_t> place = find(feature);
    return place && (leftOutByHost & (std::uint32_t{1} << *place)) != 0;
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
    return hasAny() ? findMissing(shaderFeatures, *this) : std::string_view();
}

std::optional<std::string_view> Features3D::findMissing(std::span<const std::string_view> shaderFeatures, const Features3D& app) const noexcept {
    for (const std::string_view shaderFeature : shaderFeatures) {
        const auto found = std::ranges::find(kShaderFeatures, shaderFeature, &ShaderFeature::name);
        if (found != kShaderFeatures.end() && !keeps(*found)) {
            const auto listed = std::ranges::find_if(found->keptBy, [&app](std::string_view name) { return app.has(name); });
            return listed != found->keptBy.end() ? *listed : found->keptBy[0];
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

std::string Features3D::describeMissing(std::string_view feature, std::string_view shader) const {
    if (feature.empty()) {
        return "The app draws in 3D, while \"graphics3d.features\" in \"haylen.json\" is an empty list, which leaves 3D out of the app. List the features of 3D the app draws with, or remove the key so the app keeps every feature.";
    }

    return describeMissingFor(shader.empty() ? "The draw" : std::format("The draw of the shader \"{}\"", shader), feature, "remove the key so the app keeps every feature");
}

std::string Features3D::describeMissingFor(std::string_view user, std::string_view feature, std::string_view otherWay) const {
    if (isLeftOutByHost(feature)) {
        return std::format("{} needs the feature of 3D \"{}\". This app brings no shaders of 3D of its own, so it draws with those of the app \"{}\" around it, whose \"graphics3d.features\" in \"haylen.json\" does not list the feature. Build this app, so its package holds the shaders that it draws with, or add \"{}\" to \"graphics3d.features\" of \"{}\".", user, feature, host, feature, host);
    }

    return std::format("{} needs the feature of 3D \"{}\", which \"graphics3d.features\" in \"haylen.json\" does not list, so the app holds no shaders for it. Add \"{}\" to \"graphics3d.features\", or {}.", user, feature, feature, otherWay);
}

std::string Features3D::describeMissingInGraph(std::string_view feature, std::string_view graph) const {
    if (!has(feature) && !isLeftOutByHost(feature)) {
        return std::format("The draw needs the feature of 3D \"{}\", which neither \"graphics3d.features\" in \"haylen.json\" nor the \"features\" of the material graph \"{}\" list, so the app holds no shaders for it. Add \"{}\" to both lists.", feature, graph, feature);
    }

    return std::format("The draw needs the feature of 3D \"{}\", which the \"features\" of the material graph \"{}\" do not list, so its shader holds no code for it. Add \"{}\" to them, or remove the key so the graph keeps every feature of the app.", feature, graph, feature);
}

} // namespace haylen::graphics3d
