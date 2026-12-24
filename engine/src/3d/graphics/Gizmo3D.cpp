#include "haylen/3d/graphics/Gizmo3D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "3d/graphics/ObliqueView3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

Gizmo3D::Gizmo3D(graphics::Device& graphicsDevice, const graphics::Gizmo::Options& options) : device(graphicsDevice), gizmo(options) {}

Gizmo3D::~Gizmo3D() {
    removeInstances();
}

graphics::GizmoView Gizmo3D::getView(const Camera3D& camera, const math::Rect2D& destination) {
    const math::Rect2D area = camera.getViewArea(destination);
    const std::optional<Camera3D> background = ObliqueView3D::findBackgroundCamera(camera, area.getSize());
    const math::Mat4 projection = (background ? *background : camera).getProjectionMatrix(area.getSize(), math::Mat4::DepthRange::ZeroToOne, false);
    return {projection * camera.getViewMatrix(), area};
}

bool Gizmo3D::update(const Camera3D& camera, const math::Rect2D& destination, const graphics::Gizmo::Input& input, float deltaTime) {
    const graphics::GizmoView view = getView(camera, destination);
    const bool changed = gizmo.update(view, input, deltaTime);
    placePieces();
    return changed;
}

void Gizmo3D::draw(const Camera3D& camera, const math::Rect2D& destination) {
    gizmo.layout(getView(camera, destination));
    placePieces();
}

void Gizmo3D::placePieces() {
    if (!world) {
        return;
    }
    if (!visible) {
        hideFrom(0);
        return;
    }

    prepare();
    const std::span<const graphics::GizmoPiece> pieces = gizmo.getPieces();
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        place(index, pieces[index]);
    }

    hideFrom(pieces.size());
}

void Gizmo3D::setWorld(std::shared_ptr<RenderWorld3D> value) {
    if (value == world) {
        return;
    }

    removeInstances();
    world = std::move(value);
}

void Gizmo3D::setVisible(bool value) {
    visible = value;
    if (!visible) {
        hideFrom(0);
    }
}

void Gizmo3D::setLayers(std::uint32_t value) {
    layers = value;
    if (!world) {
        return;
    }

    for (const Slot& slot : slots) {
        world->setLayers(slot.surface, value);
        world->setLayers(slot.overlay, value);
    }
}

// The unit shapes turn from the axis `y` of the primitives to the axis `z` of the pieces, and lines and cones start at the origin.
void Gizmo3D::prepare() {
    if (surfaceMaterial.isValid()) {
        return;
    }

    const math::Quat turn = math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, math::Math::kHalfPi);
    const math::Mat4 standUp = math::Mat4::compose({0.0F, 0.0F, 0.5F}, turn, {1.0F, 1.0F, 1.0F});
    const MeshData3D line = Primitives3D::cylinder({.topRadius = 1.0F, .bottomRadius = 1.0F, .height = 1.0F, .radialSegments = 12, .heightSegments = 1, .capped = true, .tangents = false});
    const MeshData3D cone = Primitives3D::cylinder({.topRadius = 0.0F, .bottomRadius = 1.0F, .height = 1.0F, .radialSegments = 24, .heightSegments = 1, .capped = true, .tangents = false});
    meshes[static_cast<std::size_t>(graphics::GizmoPiece::Shape::Line)] = Mesh3D::create(device, MeshTools3D::merge(std::span(&line, 1), std::span(&standUp, 1)), {.contour = false});
    meshes[static_cast<std::size_t>(graphics::GizmoPiece::Shape::Cone)] = Mesh3D::create(device, MeshTools3D::merge(std::span(&cone, 1), std::span(&standUp, 1)), {.contour = false});
    meshes[static_cast<std::size_t>(graphics::GizmoPiece::Shape::Cube)] = Mesh3D::create(device, Primitives3D::box({.size = {2.0F, 2.0F, 2.0F}, .widthSegments = 1, .heightSegments = 1, .depthSegments = 1, .inward = false, .tangents = false}), {.contour = false});
    meshes[static_cast<std::size_t>(graphics::GizmoPiece::Shape::Sphere)] = Mesh3D::create(device, Primitives3D::sphere({.radius = 1.0F, .widthSegments = 20, .heightSegments = 10, .tangents = false}), {.contour = false});
    meshes.back() = Mesh3D::create(device, Primitives3D::quad({.size = {2.0F, 2.0F}, .tangents = false}), {.contour = false});

    Material3D::Options surface{};
    surface.model = Material3D::Model::Unlit;
    surface.alphaMode = Material3D::AlphaMode::Blend;
    surface.depthWrite = Material3D::DepthWrite::Always;
    surface.doubleSided = true;
    surfaceMaterial = Material3D::create(surface);

    Material3D::Options overlay = surface;
    overlay.depthWrite = Material3D::DepthWrite::Never;
    overlay.overlay = true;
    overlayMaterial = Material3D::create(overlay);
}

// A ring takes the mesh of its tube, made the first time a tube asks for it, and the oldest of the meshes of rings leaves once the gizmo keeps the most of them.
const Mesh3D& Gizmo3D::getMesh(const graphics::GizmoPiece& piece) {
    switch (piece.shape) {
    case graphics::GizmoPiece::Shape::Line:
    case graphics::GizmoPiece::Shape::Cone:
    case graphics::GizmoPiece::Shape::Cube:
    case graphics::GizmoPiece::Shape::Sphere:
        return meshes[static_cast<std::size_t>(piece.shape)];
    case graphics::GizmoPiece::Shape::Quad:
        return meshes.back();
    case graphics::GizmoPiece::Shape::Ring:
        break;
    }

    const float tube = std::max(std::round(piece.tube / kTubeStep), 1.0F) * kTubeStep;
    for (const RingMesh& ring : rings) {
        if (ring.tube == tube) {
            return ring.mesh;
        }
    }

    if (rings.size() >= kMaxRingMeshes) {
        rings.erase(rings.begin());
    }

    const math::Mat4 lieDown = math::Mat4::compose({}, math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, math::Math::kHalfPi), {1.0F, 1.0F, 1.0F});
    const MeshData3D torus = Primitives3D::torus({.radius = 1.0F, .tube = tube, .radialSegments = 8, .tubularSegments = 96, .arc = math::Math::kTau, .tangents = false});
    rings.push_back({.tube = tube, .mesh = Mesh3D::create(device, MeshTools3D::merge(std::span(&torus, 1), std::span(&lieDown, 1)), {.contour = false})});
    return rings.back().mesh;
}

void Gizmo3D::place(std::size_t index, const graphics::GizmoPiece& piece) {
    const math::Color hidden = piece.color.withAlpha(piece.color.a * kHiddenOpacity);
    if (index == slots.size()) {
        const Mesh3D& mesh = getMesh(piece);
        RenderWorld3D::InstanceOptions options{};
        options.mesh = mesh;
        options.materials = {surfaceMaterial};
        options.transform = piece.transform;
        options.tint = piece.color;
        options.layers = layers;
        options.castsShadows = false;
        const MeshInstance3D surface = world->add(options);
        options.materials = {overlayMaterial};
        options.tint = hidden;
        slots.push_back({.surface = surface, .overlay = world->add(options), .shape = piece.shape, .tube = piece.tube, .transform = piece.transform, .color = piece.color, .shown = true});
        return;
    }

    // A piece that drew the same in the frame before changes nothing in the world, so the renderer sends nothing for it.
    Slot& slot = slots[index];
    if (slot.shape != piece.shape || slot.tube != piece.tube) {
        const Mesh3D& mesh = getMesh(piece);
        world->setMesh(slot.surface, mesh);
        world->setMesh(slot.overlay, mesh);
        slot.shape = piece.shape;
        slot.tube = piece.tube;
    }
    if (!(slot.transform == piece.transform)) {
        world->setTransform(slot.surface, piece.transform);
        world->setTransform(slot.overlay, piece.transform);
        slot.transform = piece.transform;
    }
    if (slot.color != piece.color) {
        world->setTint(slot.surface, piece.color);
        world->setTint(slot.overlay, hidden);
        slot.color = piece.color;
    }
    if (!slot.shown) {
        world->setVisible(slot.surface, true);
        world->setVisible(slot.overlay, true);
        slot.shown = true;
    }
}

void Gizmo3D::hideFrom(std::size_t index) {
    if (!world) {
        return;
    }

    for (std::size_t place = index; place < slots.size(); ++place) {
        Slot& slot = slots[place];
        if (slot.shown) {
            world->setVisible(slot.surface, false);
            world->setVisible(slot.overlay, false);
            slot.shown = false;
        }
    }
}

void Gizmo3D::removeInstances() {
    if (world) {
        for (const Slot& slot : slots) {
            world->remove(slot.surface);
            world->remove(slot.overlay);
        }
    }

    slots.clear();
}

} // namespace haylen::graphics3d
