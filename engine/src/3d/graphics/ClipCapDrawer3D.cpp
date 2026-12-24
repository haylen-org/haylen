#include "3d/graphics/ClipCapDrawer3D.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

#include "3d/graphics/ClipOwners3D.hpp"
#include "3d/graphics/InstanceRecord3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ClipGroups3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

void ClipCapDrawer3D::beginCaps() {
    capQuads.clear();
}

// The face of a cap takes the record of its instance with the matrices of its quad, whose vertices no skin bends.
void ClipCapDrawer3D::writeCaps(ViewState3D& view, const WorldBuffer3D& buffer) {
    if (view.caps.empty()) {
        return;
    }

    RecordStream3D::CapStream& stream = view.stream.caps;
    stream.records.resize(view.caps.size());
    for (const DrawItem3D& draw : view.capDraws) {
        if (draw.part != DrawItem3D::Part::CapFace) {
            continue;
        }

        const ClipCap3D& shape = view.caps[draw.cap].shape;
        InstanceRecord3D& record = stream.records[draw.cap];
        record = buffer.records[draw.place];
        record.deform = 0.0F;
        const std::array<std::array<float, 4>*, 3> rows{&record.row0, &record.row1, &record.row2};
        const std::array<std::array<float, 4>*, 3> previous{&record.previous0, &record.previous1, &record.previous2};
        for (std::size_t row = 0; row < rows.size(); ++row) {
            const math::Vec4 now = shape.getTransform().getRow(row);
            const math::Vec4 before = shape.getPreviousTransform().getRow(row);
            *rows[row] = {now.x, now.y, now.z, now.w};
            *previous[row] = {before.x, before.y, before.z, before.w};
        }
    }

    worldRecords.reserveIndices(stream.records.size());
    if (!stream.buffer.isValid() || stream.capacity < stream.records.size()) {
        stream.capacity = std::max(stream.records.size(), stream.capacity * 2);
        stream.buffer = shared.device.createBuffer(stream.capacity * Renderer3D::kInstanceRecordSize, worldRecords.getRecordOptions("haylen-caps3d"));
        stream.writtenRecords.clear();
    }

    if (stream.records == stream.writtenRecords) {
        return;
    }

    const std::span<const std::byte> written = std::as_bytes(std::span(stream.records));
    shared.device.writeBuffer(stream.buffer, 0, written);
    shared.stats.uploadedBytes += written.size_bytes();
    stream.writtenRecords.assign(stream.records.begin(), stream.records.end());
}

// The first of the materials of an instance that asks for caps gives those of the whole instance, whose body is solid between the faces of all its submeshes. A cap shows from the cut side of its plane alone, which only the views of one eye know ahead.
void ClipCapDrawer3D::listCaps(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, std::uint32_t capped, std::span<const DrawItem3D::CopyRange> ranges) const {
    const Camera3D& sight = ViewState3D::getSightCamera(view);
    const Mesh3D& mesh = instances.meshes[place];
    const Material3D& surface = DrawItem3D::getMaterial(instances.materials[place], mesh.getSubmeshes(level)[capped].material);
    const ClipOwners3D owners = ClipOwners3D::ofSurface(&sight, instances, place, surface);
    const Material3D& material = *owners.findCap();
    Material3D::checkClipCap(material.getOptions());

    const ClipPlanes3D planes = owners.gather();
    const bool bounded = instances.culled[place] != 0 && !view.prepares;
    const bool severalEyes = view.grouped || view.partner.has_value() || view.prepares;
    const math::Sphere3D& bounds = instances.bounds[place];
    const math::Sphere3D body = bounded ? bounds : math::Sphere3D{bounds.center, ClipCap3D::kReach};
    const std::size_t listed = view.caps.size();
    for (std::size_t index = 0; index < planes.getPlanes().size(); ++index) {
        if (bounded && !ClipCap3D::closes(planes, index, body)) {
            continue;
        }

        // An instance that teleported takes its cap along without motion.
        ClipGroups3D::Frame anchor = owners.findFrame(index, view.world->getOrigin());
        if (instances.teleported[place] != 0) {
            anchor.before = anchor.now;
        }

        const ClipCap3D shape(material, planes, index, anchor, body);
        const bool faces = sight.projection == Camera3D::Projection::Orthographic ? shape.facesDirection(sight.getForward()) : shape.facesPoint(sight.position);
        if (faces || severalEyes) {
            view.caps.push_back({.shape = shape, .submesh = capped});
            listCapDraws(view, instances, place, level, ranges, severalEyes);
        }
    }

    const std::size_t added = view.caps.size() - listed;
    if (added == 0) {
        return;
    }

    view.stencilDraws += added;
    view.digest = ViewState3D::fold(ViewState3D::fold(view.digest, place), added);
    if (stillness.foldSurface(view.digest, mesh, material)) {
        detailLevels.askLevels(view, {.sphere = bounds}, material);
    }

    view.readsTime = view.readsTime || DrawItem3D::readsTime(material);
    if (const std::optional<lighting3d::Environment3D>& environment = material.getOptions().reflectionEnvironment) {
        ViewState3D::takeReflectionEnvironment(view, *environment);
    }
}

// The draws of the last cap of the view.
void ClipCapDrawer3D::listCapDraws(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, std::span<const DrawItem3D::CopyRange> ranges, bool wipes) {
    const auto cap = static_cast<std::uint32_t>(view.caps.size() - 1);
    const std::span<const MeshData3D::Submesh> submeshes = instances.meshes[place].getSubmeshes(level);
    for (const DrawItem3D::CopyRange& range : ranges) {
        for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            const Material3D& material = DrawItem3D::getMaterial(instances.materials[place], submeshes[submesh].material);
            if (material.getId() != view.without && !material.staysOpen()) {
                view.capDraws.push_back({.key = range.mirrored ? ShadowPlanner3D::kMirroredKey : 0U, .place = place, .submesh = submesh, .level = level, .part = DrawItem3D::Part::CapMarks, .range = range, .clips = kCapClips | (cap * 2U), .cap = cap});
            }
        }
    }

    const bool cut = !view.caps.back().shape.getCut().empty();
    view.capDraws.push_back({.place = place, .part = DrawItem3D::Part::CapFace, .clips = cut ? kCapClips | (cap * 2U + 1U) : 0U, .cap = cap});
    if (cut || wipes) {
        view.capDraws.push_back({.place = place, .part = DrawItem3D::Part::CapWipe, .cap = cap});
    }
}

// Each cap of the view takes the next quad of the frame. A device without a depth that holds a stencil draws no caps, which `measureSurfaces` tells as it does for the materials with a stencil.
void ClipCapDrawer3D::prepareCaps(ViewState3D& view) {
    if (!shared.deviceSupport.getStencilDepthFormat()) {
        view.caps.clear();
        view.capDraws.clear();
        return;
    }

    const auto first = static_cast<std::uint32_t>(capQuads.size());
    for (const ViewState3D::Cap& cap : view.caps) {
        capQuads.push_back(cap.shape.getQuad());
    }

    for (DrawItem3D& draw : view.capDraws) {
        if (draw.part != DrawItem3D::Part::CapMarks) {
            draw.submesh = first + draw.cap;
        }
    }
}

// The mesh of the quads grows to hold those of the frame and takes them only when they changed.
void ClipCapDrawer3D::writeCapQuads() {
    if (capQuads.empty() || (shared.capMesh.isValid() && capQuads == writtenCapQuads)) {
        return;
    }

    if (!shared.capMesh.isValid() || shared.capMesh.getSubmeshes().size() < capQuads.size()) {
        constexpr std::size_t kFewest = 16;
        capData = ClipCap3D::makeQuads(std::max(kFewest, capQuads.size() * 2));
        shared.capMesh = Mesh3D::create(shared.device, capData, {.dynamic = true, .label = "haylen-cap-quads3d"});
    }

    ClipCap3D::placeQuads(capQuads, capData);
    shared.capMesh.updateVertices(shared.device, capData, 0);
    writtenCapQuads.assign(capQuads.begin(), capQuads.end());
}

} // namespace haylen::graphics3d
