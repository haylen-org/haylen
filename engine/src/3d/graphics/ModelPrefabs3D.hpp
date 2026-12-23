#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/ModelCopies3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/PrefabContent.hpp"
#include "haylen/nodes/PrefabKinds.hpp"

namespace haylen::graphics3d {

// The models as prefabs, so a description of 3D nodes places a model by the key `prefab`, with its option `scene`, changes the nodes of the file and saves only what it changed. The nodes of a model are those that `ModelCopies3D` places.
class ModelPrefabs3D final {
  public:
    // The nodes, the assets and the copies outlive the prefabs.
    ModelPrefabs3D(nodes::NodesPlugin& plugin, assets::Manager& manager, ModelCopies3D& placing) noexcept : nodes(plugin), assets(manager), copies(placing) {}

    // Returns the kind that the models are, which calls these prefabs.
    [[nodiscard]] nodes::PrefabKinds::Kind makeKind();

    // Lets go of the nodes of a model that hot reload reads again, so the next instances build those of the new file.
    void reload(std::string_view path);

  private:
    // The nodes of a scene of a model, or of the scene that its file shows, which last while an instance or a prefab holds them.
    struct Entry {
        std::string path;
        std::optional<std::string> scene;
        std::weak_ptr<const nodes::PrefabContent> content;
    };

    static void checkOptions(const core::Json& options);
    [[nodiscard]] nodes::PrefabContent::Use open(std::string_view path, const core::Json& options);

    nodes::NodesPlugin& nodes;
    assets::Manager& assets;
    ModelCopies3D& copies;
    std::vector<Entry> entries;
};

} // namespace haylen::graphics3d
