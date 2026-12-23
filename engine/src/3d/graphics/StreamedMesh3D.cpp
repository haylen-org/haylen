#include "3d/graphics/StreamedMesh3D.hpp"

#include <algorithm>
#include <utility>

namespace haylen::graphics3d {

StreamedMesh3D::StreamedMesh3D(const Mesh3D& target, std::shared_ptr<const MeshStream3D> source) : mesh(target.state), stream(std::move(source)), starts(stream->getStarts().begin(), stream->getStarts().end()) {
    target.beginStreaming(*stream, static_cast<std::uint32_t>(getSmallest()));
    box = target.getBox();
    const std::size_t bytes = target.countBytes();
    const std::size_t spare = starts.back().bytes - std::min(starts.back().bytes, bytes);
    for (Start& start : starts) {
        start.bytes -= spare;
    }
}

// The levels of a mesh change with a margin of their own as the renderer picks them.
std::optional<std::size_t> StreamedMesh3D::takeRequest(std::size_t) noexcept {
    const std::optional<std::uint32_t> asked = Mesh3D(mesh.lock()).takeRequest();
    return asked ? std::optional(std::min<std::size_t>(*asked, getSmallest())) : std::nullopt;
}

std::unique_ptr<StreamedMesh3D::Load> StreamedMesh3D::makeLoad(std::size_t start) const {
    return std::make_unique<Levels>(stream, start);
}

// The bounds in the file of a compressed mesh tell of the vertices before the compression, so a level that decoded may reach past them.
void StreamedMesh3D::show(graphics::Device& device, std::size_t start, Load& load) {
    const ModelData3D::Mesh& levels = static_cast<const Levels&>(load).getMesh();
    const Mesh3D fresh = Mesh3D::create(device, levels.data, {.contourNormals = &*levels.contourNormals, .skinWeights = levels.skinWeights ? &*levels.skinWeights : nullptr, .indexType = stream->getIndexType(), .keepContent = false});
    starts[start].bytes = fresh.countBytes() + (start < getSmallest() ? starts.back().bytes : 0);

    Mesh3D shown(mesh.lock());
    if (shown.getBox() == box) {
        shown.setBounds(box.merged(fresh.getBox()));
        box = shown.getBox();
    }

    shown.exchange(fresh, static_cast<std::uint32_t>(start));
    if (!lowest.isValid() && start < getSmallest()) {
        lowest = fresh;
    }
}

void StreamedMesh3D::showSmallest(graphics::Device&) {
    if (lowest.isValid()) {
        Mesh3D(mesh.lock()).exchange(lowest, static_cast<std::uint32_t>(getSmallest()));
        lowest = {};
    }
}

// The lowest level lives on the GPU alone, so it comes back from the file.
bool StreamedMesh3D::restore(graphics::Device&) {
    lowest = {};
    return false;
}

} // namespace haylen::graphics3d
