#include "3d/graphics/SurfaceNeeds3D.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <limits>

#include "haylen/3d/graphics/Shaders3D.hpp"

namespace haylen::graphics3d {

std::string SurfaceNeeds3D::describe(std::string_view package, const graphics::Shader& shader, std::span<const std::string_view> asked) {
    const std::vector<std::string_view> needs = findNeeds(shader, asked);
    if (needs.empty()) {
        return "Haylen hit an internal error, since a surface of the engine has no shader for this draw. Report it with the steps that led to it.";
    }

    std::string list;
    for (const std::string_view need : needs) {
        const std::string_view joiner = list.empty() ? "" : need == needs.back() ? " and " : ", ";
        list += std::format("{}{}", joiner, need);
    }

    return std::format("{} needs {}, which this draw does not have.", getSubject(package), list);
}

std::string SurfaceNeeds3D::getSubject(std::string_view package) {
    const auto surface = std::ranges::find(Shaders3D::kSurfaces, package, &std::pair<std::string_view, std::string_view>::second);
    if (surface != Shaders3D::kSurfaces.end()) {
        return std::format("The surface shader \"{}\" of the engine", surface->first);
    }

    const auto object = std::ranges::find(kObjects, package, &std::pair<std::string_view, std::string_view>::first);
    return std::string(object != kObjects.end() ? object->second : "The standard surface");
}

// The variant of the pass that differs least from the draw tells what to change, and a pass without a variant is one that the surface never draws in.
std::vector<std::string_view> SurfaceNeeds3D::findNeeds(const graphics::Shader& shader, std::span<const std::string_view> asked) {
    std::vector<std::string_view> nearest;
    std::size_t fewest = std::numeric_limits<std::size_t>::max();
    for (const std::vector<std::string_view>& variant : shader.getVariants(shader.getSourcePrograms().front())) {
        if (std::ranges::any_of(kPasses, [&variant, asked](std::string_view pass) { return holds(variant, pass) != holds(asked, pass); })) {
            continue;
        }

        std::size_t differences = 0;
        std::vector<std::string_view> needs;
        for (const std::string_view feature : variant) {
            if (!holds(asked, feature)) {
                ++differences;
                needs.push_back(findText(feature, true));
            }
        }

        for (const std::string_view feature : asked) {
            if (!holds(variant, feature) && !holds(kAttributes, feature)) {
                ++differences;
                needs.push_back(findText(feature, false));
            }
        }

        if (differences < fewest) {
            fewest = differences;
            nearest = std::move(needs);
        }
    }

    if (fewest == std::numeric_limits<std::size_t>::max()) {
        const auto pass = std::ranges::find_if(asked, [](std::string_view feature) { return holds(kPasses, feature); });
        if (pass != asked.end()) {
            nearest.push_back(findText(*pass, false));
        }
    }

    std::erase(nearest, std::string_view());
    return nearest;
}

std::string_view SurfaceNeeds3D::findText(std::string_view feature, bool taken) {
    const auto need = std::ranges::find(kNeeds, feature, &Need::feature);
    if (need == kNeeds.end()) {
        return {};
    }

    return taken ? need->taken : need->refused;
}

bool SurfaceNeeds3D::holds(std::span<const std::string_view> names, std::string_view name) {
    return std::ranges::find(names, name) != names.end();
}

} // namespace haylen::graphics3d
