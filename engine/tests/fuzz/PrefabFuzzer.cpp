#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/nodes/ListenerComponent2D.hpp"
#include "3d/graphics/CameraComponent3D.hpp"
#include "3d/graphics/ClipGroupComponent3D.hpp"
#include "3d/graphics/LodGroupComponent3D.hpp"
#include "3d/nodes/ListenerComponent3D.hpp"
#include "3d/physics/BodyComponent3D.hpp"
#include "3d/physics/TreeWorlds3D.hpp"
#include "3d/physics/VehicleComponent3D.hpp"
#include "3d/physics/VehicleWheelComponent3D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/MissingNode.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeSerializer.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/Prefab.hpp"
#include "haylen/nodes/PrefabContent.hpp"
#include "haylen/nodes/PrefabKinds.hpp"
#include "nodes/PrefabLoader.hpp"
#include "nodes/PrefabResolver.hpp"

namespace haylen::nodes {

// Reads an input as the changes of an instance of a prefab that the fuzzer holds, or as a `.prefab` file when it names a dimension, and builds what reads in a tree. A tree whose build fails holds no node, and a tree that stands saves to a description that builds as many nodes again, which in 2D save to the same description. An input that names a prefab ends after the check of its shape, since the fuzzer holds no package.
class PrefabFuzzer final {
  public:
    static int run(const std::uint8_t* data, std::size_t size) {
        static const PrefabFuzzer fuzzer;
        const std::string_view input(reinterpret_cast<const char*>(data), size);
        try {
            const core::Json document = core::JsonReader::parse(input, "fuzz.prefab");
            if (document.is_object() && document.contains("dimension")) {
                fuzzer.buildFile(document);
            } else {
                fuzzer.buildInstance(document);
            }
        } catch (const std::invalid_argument&) {}
        return 0;
    }

  private:
    PrefabFuzzer() {
        // The bodies have no physics world, so they check their options as every body does and never build.
        components.add(std::make_shared<const nodes2d::ListenerComponent2D>(values, audio::MixerClient()));
        components.add(std::make_shared<const nodes3d::ListenerComponent3D>(values, audio::MixerClient()));
        components.add(std::make_shared<const graphics3d::CameraComponent3D>(values, [] { return graphics3d::Camera3D(); }));
        components.add(std::make_shared<const graphics3d::LodGroupComponent3D>(values));
        components.add(std::make_shared<const graphics3d::ClipGroupComponent3D>(values, [](const std::string&) { return graphics3d::Material3D::create(); }));
        const auto treeWorlds = std::make_shared<const physics3d::TreeWorlds3D>();
        const auto wheels = std::make_shared<const physics3d::VehicleWheelComponent3D>(values);
        components.add(std::make_shared<const physics3d::BodyComponent3D>(values, treeWorlds, std::make_shared<const physics3d::VehicleComponent3D>(values, treeWorlds, wheels)));
        // clang-format off
        tank = PrefabResolver::resolve(core::Json::parse(R"({"dimension": 2, "name": "tank", "tags": ["unit"], "children": [
            {"name": "hull", "x": 4, "components": {"listener2d": {"doppler": false}}},
            {"name": "turret", "children": [{"name": "gun"}, {"name": "gun"}, {"rotation": 1}]}
        ]})"), "tank.prefab", kinds, nullptr);
        // clang-format on
    }

    void buildFile(const core::Json& document) const {
        const Prefab prefab = Prefab::parse(document);
        if (!prefab.getPrefabs().empty()) {
            return;
        }

        const bool flat = prefab.getDimension() == Dimension::TwoD;
        const auto build = [&](NodeTree& tree, const core::Json& description) { return NodeSerializer::load(tree, {}, description, components, kinds); };
        check(flat, document, build);
    }

    void buildInstance(const core::Json& changes) const {
        NodeSerializer::validateOverrides(changes);
        if (!Prefab::findPrefabs(changes).empty()) {
            return;
        }

        // The changes of nodes that the prefab lacks leave the build alone, so an input reaches the changes behind them.
        // clang-format off
        const auto build = [this](NodeTree& tree, const core::Json& description) {
            core::Json overrides = description;
            overrides.erase("dimension");
            overrides.erase("prefab");
            std::vector<MissingNode> missing;
            return PrefabLoader::load(tree, {}, PrefabResolver::instantiate(tank, overrides, kinds, &missing), Dimension::TwoD, components);
        };
        // clang-format on
        check(true, changes, build);
    }

    template <typename Build> static void check(bool flat, const core::Json& description, const Build& build) {
        const std::shared_ptr<NodeTree> tree = makeTree(flat);
        Node root;
        try {
            root = build(*tree, description);
        } catch (const std::invalid_argument&) {
            require(tree->size() == 0);
            throw;
        }

        const core::Json saved = NodeSerializer::save(root);
        const std::shared_ptr<NodeTree> copies = makeTree(flat);
        Node copy;
        try {
            copy = build(*copies, saved);
        } catch (const std::invalid_argument&) {
            require(false);
        }

        // The rotation of a 3D node takes the length of one again as it loads, which may move its last bit.
        require(copies->size() == tree->size());
        require(!flat || NodeSerializer::save(copy) == saved);
    }

    [[nodiscard]] static std::shared_ptr<NodeTree> makeTree(bool flat) {
        if (flat) {
            return nodes2d::NodeTree2D::create();
        }

        return nodes3d::NodeTree3D::create();
    }

    static void require(bool holds) {
        if (!holds) {
            std::abort();
        }
    }

    core::TypeRegistry values;
    ComponentTypes components;
    PrefabKinds kinds;
    std::shared_ptr<const PrefabContent> tank;
};

} // namespace haylen::nodes

// The entry point libFuzzer calls with each input it generates, which must either build nodes that save and build again, or fail with the error of a description that is not valid.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    return haylen::nodes::PrefabFuzzer::run(data, size);
}
