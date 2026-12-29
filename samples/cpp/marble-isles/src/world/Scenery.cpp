#include "world/Scenery.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <span>
#include <utility>

#include "haylen/math/Rect2D.hpp"

namespace marble {

using haylen::graphics3d::Material3D;
using haylen::graphics3d::Model3D;
using haylen::graphics3d::ModelData3D;
using haylen::math::Color;
using haylen::math::Mat4;
using haylen::physics3d::Body3D;

Scenery::Scenery(Stage& owner, const Course& course) : stage(owner) {
    showIslands(course);
    addBodies(course);
    plant(course.data);
}

void Scenery::showIslands(const Course& course) {
    const CourseLook& look = course.data.look;
    const Material3D ground = makeGround(course, look.ground, 0.92F);
    const Material3D ice = makeGround(course, look.ice.value_or(look.ground), 0.16F);
    const Model3D& islands = course.islands;

    for (const ModelData3D::Node& node : islands.getNodes()) {
        // The levels of detail that the build adds stand in nodes of their own, which hold no mesh, since the mesh of the island draws them.
        if (!node.mesh) {
            continue;
        }

        const std::size_t mesh = *node.mesh;
        const std::span<const Material3D> own = islands.getMeshMaterials(mesh);
        std::vector<Material3D> materials(own.begin(), own.end());
        if (islands.findMaterialSlot(mesh, "ground")) {
            materials = {ground};
        } else if (islands.findMaterialSlot(mesh, "ice")) {
            materials = {ice};
        }

        stage.getView()->add({.mesh = islands.getMeshes()[mesh], .materials = std::move(materials)});
    }
}

void Scenery::addBodies(const Course& course) {
    for (const Course::Surface& surface : course.surfaces) {
        Body3D::Options options;
        options.type = Body3D::Type::Static;
        options.shape = surface.shape;
        options.friction = surface.name == "ice" ? kIceFriction : 1.0F;
        options.filter = {.category = stage.getCategory(surface.name == "crowns" ? "crowns" : "world")};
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

Material3D Scenery::makeGround(const Course& course, const CourseLook::Ground& colors, float roughness) const {
    Material3D material = Material3D::create({.shader = stage.loadShader("ground")});
    material.set("color_grass", colors.grass.getLinear());
    material.set("color_lush", colors.lush.getLinear());
    material.set("color_path", colors.path.getLinear());
    material.set("color_edge", colors.edge.getLinear());
    material.set("color_soil", colors.soil.getLinear());
    material.set("color_clay", colors.clay.getLinear());
    material.set("color_stone", colors.stone.getLinear());
    material.set("ground_feel", std::array{roughness, kPathNear, kPathFar, 0.0F});

    const haylen::math::Rect2D& area = course.data.pathArea;
    material.setTexture("path_picture", course.path);
    material.set("path_area", std::array{area.x, area.y, area.width, area.height});
    return material;
}

Material3D Scenery::makePlant(float sway) const {
    Material3D material = Material3D::create({.shader = stage.loadShader("plant")});
    material.set("plant_sway", std::array{sway, 1.7F, 1.4F, 0.0F});
    return material;
}

} // namespace marble
