#include "3d/graphics/ModelPrefabs3D.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"

namespace haylen::graphics3d {

nodes::PrefabKinds::Kind ModelPrefabs3D::makeKind() {
    return {.assetType = "model3d", .check = &ModelPrefabs3D::checkOptions, .open = [this](std::string_view path, const core::Json& options) { return open(path, options); }};
}

void ModelPrefabs3D::checkOptions(const core::Json& options) {
    for (const auto& [key, value] : options.items()) {
        if (key != "scene") {
            throw std::invalid_argument("Unknown option \"" + key + "\" in the \"prefabOptions\" of a model, which take the name of a \"scene\" of its file.");
        }

        if (!value.is_string()) {
            throw std::invalid_argument("The option \"scene\" in the \"prefabOptions\" of a model must be the name of a scene of its file.");
        }
    }
}

nodes::PrefabContent::Use ModelPrefabs3D::open(std::string_view path, const core::Json& options) {
    const auto model = assets.load<Model3D>("model3d", path);
    const auto named = options.find("scene");
    const std::optional<std::string> scene = named != options.end() ? std::optional(named->get<std::string>()) : std::nullopt;
    const auto asset = std::make_shared<const Model3D>(model);
    std::erase_if(entries, [](const Entry& entry) { return entry.content.expired(); });
    const auto held = std::ranges::find_if(entries, [&](const Entry& entry) { return entry.path == path && entry.scene == scene; });
    if (held != entries.end()) {
        return {.content = held->content.lock(), .asset = asset};
    }

    const std::optional<std::size_t> place = scene ? std::optional(ModelCopies3D::requireScene(model, *scene)) : std::nullopt;

    // clang-format off
    const auto build = [this, model, place](nodes::NodeTree& tree, const nodes::Node& parent) -> nodes::Node {
        const nodes3d::Node3D under = parent.isValid() ? nodes3d::Node3D::from(parent) : nodes3d::Node3D{};
        return copies.instantiate(model, static_cast<nodes3d::NodeTree3D&>(tree), under, {}, place);
    };
    // clang-format on
    const std::shared_ptr<const nodes::PrefabContent> content = nodes.createContent(std::string(path), options, nodes::Dimension::ThreeD, build);
    entries.push_back({.path = std::string(path), .scene = scene, .content = content});
    return {.content = content, .asset = asset};
}

void ModelPrefabs3D::reload(std::string_view path) {
    // clang-format off
    std::erase_if(entries, [path](const Entry& entry) {
        const std::shared_ptr<const nodes::PrefabContent> content = entry.content.lock();
        const bool changed = entry.path == path;
        if (changed && content) {
            content->retire();
        }

        return changed;
    });
    // clang-format on
}

} // namespace haylen::graphics3d
