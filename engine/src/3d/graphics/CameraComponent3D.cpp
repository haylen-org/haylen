#include "3d/graphics/CameraComponent3D.hpp"

#include <cstddef>
#include <memory>
#include <utility>

#include "haylen/3d/graphics/DebugShapes3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

CameraComponent3D::CameraComponent3D(core::TypeRegistry& types, const Graphics3DPlugin& graphics) : ComponentType(types.add<Settings>()), plugin(graphics) {}

void CameraComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("CameraComponent3D");
    type.defaults();
    type.nested<&Settings::camera, &Camera3D::projection>("projection", {.flags = saved});
    type.nested<&Settings::camera, &Camera3D::fieldOfView>("fieldOfView", {.flags = animated, .unit = "radians"});
    type.nested<&Settings::camera, &Camera3D::fovAxis>("fovAxis", {.flags = saved});
    type.nested<&Settings::camera, &Camera3D::orthographicSize>("orthographicSize", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::camera, &Camera3D::nearPlane>("nearPlane", {.flags = animated, .unit = "meters"});
    type.nested<&Settings::camera, &Camera3D::farPlane>("farPlane", {.flags = animated, .unit = "meters"});
}

CameraComponent3D::Entry& CameraComponent3D::locate(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<Pool&>(place.pool).at(place.index);
}

Camera3D CameraComponent3D::getCamera(const nodes::Component& component) {
    return place(locate(component));
}

Camera3D CameraComponent3D::place(const Entry& entry) {
    Camera3D camera = entry.settings.camera;
    camera.position = entry.node.getWorldPosition();
    camera.rotation = entry.node.getWorldRotation();
    return camera;
}

void CameraComponent3D::setCamera(const nodes::Component& component, Camera3D camera) {
    locate(component).settings.camera = std::move(camera);
}

void CameraComponent3D::drawCameras(nodes::NodeTree& tree, DebugDraw3D& draw, math::Color color) const {
    nodes::ComponentStore& components = tree.getComponents();
    for (std::size_t column = 0; column < components.getColumnCount(); ++column) {
        nodes::ComponentPool& components3d = components.getColumn(column).pool;
        if (&components3d.getType() != this) {
            continue;
        }

        Pool& cameras = static_cast<Pool&>(components3d);
        for (std::size_t index = 0; index < cameras.size(); ++index) {
            const Entry& entry = cameras.at(index);
            if (entry.node.isWorldEnabled()) {
                const Camera3D camera = place(entry);
                DebugShapes3D::drawCamera(draw, camera, {}, color, {});
                draw.drawText(camera.position, entry.node.getName(), color, {});
            }
        }
    }
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> CameraComponent3D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

CameraComponent3D::Pool::Pool(const CameraComponent3D& cameraType) : ComponentPool(cameraType), plugin(cameraType.plugin) {}

void CameraComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes3d::Node3D::from(node), .settings = {.camera = plugin.makeCamera()}});
}

void CameraComponent3D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

// A clone draws with the whole camera of its source, whose view settings are no properties of the component.
void CameraComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    Camera3D camera = entries[index].settings.camera;
    ComponentPool::copy(index, node);
    entries.back().settings.camera = std::move(camera);
}

void CameraComponent3D::Pool::run(nodes::Phase, const Batch&) {}

} // namespace haylen::graphics3d
