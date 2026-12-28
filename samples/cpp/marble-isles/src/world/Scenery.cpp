#include "world/Scenery.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <span>
#include <utility>

#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Texture.hpp"

namespace marble {

using haylen::gltf::GltfDocument3D;
using haylen::gltf::GltfReader3D;
using haylen::graphics3d::Material3D;
using haylen::graphics3d::Model3D;
using haylen::graphics3d::ModelData3D;
using haylen::math::Color;
using haylen::math::Mat4;
using haylen::physics3d::Body3D;
using haylen::physics3d::CollisionShape3D;

Scenery::Scenery(Stage& owner, const CourseData& data) : stage(owner) {
    showIslands(data);
    addBodies(data);
    plant(data);
}

void Scenery::showIslands(const CourseData& data) {
    const Material3D ground = makeGround(data, data.look.ground, 0.92F);
    const Material3D ice = makeGround(data, data.look.ice.value_or(data.look.ground), 0.16F);
    const Model3D course = stage.loadModel(std::format("courses/{}", data.name));

    for (const ModelData3D::Node& node : course.getNodes()) {
        const std::size_t mesh = *node.mesh;
        const std::span<const Material3D> own = course.getMeshMaterials(mesh);
        std::vector<Material3D> materials(own.begin(), own.end());
        if (course.findMaterialSlot(mesh, "ground")) {
            materials = {ground};
        } else if (course.findMaterialSlot(mesh, "ice")) {
            materials = {ice};
        }

        stage.getView()->add({.mesh = course.getMeshes()[mesh], .materials = std::move(materials)});
    }
}

// The file of the surfaces names each one by what it is: the ground, the ice and the crowns of the trees, which stop the camera alone.
void Scenery::addBodies(const CourseData& data) {
    const GltfDocument3D document = GltfReader3D::read(stage.getEngine().getPackage(), std::format("courses/{}-solid.glb", data.name));
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        const std::string& name = document.nodes[node].name;
        Body3D::Options options;
        options.type = Body3D::Type::Static;
        options.shape = stage.makeShape(CollisionShape3D::Mesh::fromGltf(document, node));
        options.friction = name == "ice" ? kIceFriction : 1.0F;
        options.filter = {.category = stage.getCategory(name == "crowns" ? "crowns" : "world")};
        stage.getPhysics().addBody(options);
    }
}

void Scenery::plant(const CourseData& data) {
    const Material3D tree = makePlant(0.006F);
    const Material3D grass = makePlant(0.10F);

    for (const auto& [kind, places] : data.props) {
        if (kind == "windmill") {
            continue;
        }

        const Model3D model = stage.loadModel(std::format("models/still/{}", kind));
        const bool isGrass = kind == "tuft";
        const auto copies = isGrass || isTree(kind) ? stage.addCopies(model, places, isGrass ? grass : tree) : stage.addCopies(model, places);
        if (isGrass) {
            stage.getView()->setTint(copies, Color::lerp(data.look.ground.grass, data.look.ground.lush, 0.35F));
        }

        // The grass and the flowers are too small for a shadow that anyone sees, and there are hundreds of them.
        stage.getView()->setCastsShadows(copies, !isGrass && kind != "flowers");
    }
}

bool Scenery::isTree(std::string_view kind) {
    static constexpr std::array<std::string_view, 7> kTrees{"oak", "maple", "blossom", "pine", "fir", "bush", "flowers"};
    return std::ranges::find(kTrees, kind) != kTrees.end();
}

Material3D Scenery::makeGround(const CourseData& data, const CourseLook::Ground& colors, float roughness) const {
    Material3D material = Material3D::create({.shader = stage.loadShader("ground")});
    material.set("color_grass", colors.grass.getLinear());
    material.set("color_lush", colors.lush.getLinear());
    material.set("color_path", colors.path.getLinear());
    material.set("color_edge", colors.edge.getLinear());
    material.set("color_soil", colors.soil.getLinear());
    material.set("color_clay", colors.clay.getLinear());
    material.set("color_stone", colors.stone.getLinear());
    material.set("ground_feel", std::array{roughness, kPathNear, kPathFar, 0.0F});

    const haylen::core::Json options{{"colorSpace", "linear"}, {"filter", "linear"}, {"wrap", "clamp"}};
    material.setTexture("path_picture", stage.getEngine().getAssets().load<haylen::graphics::Texture>("texture", std::format("courses/{}-path.png", data.name), options));
    material.set("path_area", std::array{data.pathArea.x, data.pathArea.y, data.pathArea.width, data.pathArea.height});
    return material;
}

Material3D Scenery::makePlant(float sway) const {
    Material3D material = Material3D::create({.shader = stage.loadShader("plant")});
    material.set("plant_sway", std::array{sway, 1.7F, 1.4F, 0.0F});
    return material;
}

} // namespace marble
