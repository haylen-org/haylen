#include "model/VertexAnimationBaker.hpp"

#include <cstdint>
#include <format>
#include <memory>
#include <stdexcept>

#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/VertexAnimationBaker3D.hpp"
#include "haylen/3d/graphics/VertexAnimationData3D.hpp"
#include "haylen/io/Package.hpp"
#include "model/OutputFile.hpp"

namespace haylen::tools::model {

void VertexAnimationBaker::Options::describe(core::TypeBuilder<Options>& type) {
    type.name("VertexAnimationBake");
    type.field<&Options::framesPerSecond>("framesPerSecond", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 1.0, .max = 240.0, .step = 1.0}, .unit = "frames", .hint = "The frames that each second of a clip keeps."});
    type.field<&Options::levels>("levels", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 8.0, .step = 1.0}, .unit = "levels", .hint = "The levels of detail to add to the mesh, each with half the triangles of the one before it."});
    type.field<&Options::tangents>("tangents", {.flags = {.serialize = true, .inspect = true}, .hint = "Whether the tangents bake too, which only a surface that reads normal maps needs."});
    type.defaults();
}

VertexAnimationBaker::Result VertexAnimationBaker::bake(const Request& request) {
    const std::unique_ptr<io::Package> package = io::Package::openDirectory(request.app);
    const graphics3d::ModelData3D model = graphics3d::ModelData3D::fromGltfWithoutImages(gltf::Reader::read(*package, request.model));

    graphics3d::VertexAnimationBaker3D::Options options{.node = request.node, .clips = request.clips, .heldClips = request.heldClips, .framesPerSecond = request.options.framesPerSecond, .tangents = request.options.tangents};
    if (request.options.levels > 0) {
        options.lods = graphics3d::MeshTools3D::LodOptions{.levels = static_cast<int>(request.options.levels)};
    }

    const graphics3d::VertexAnimationData3D animation = graphics3d::VertexAnimationBaker3D::bake(model, options);
    const std::vector<std::uint8_t> bytes = animation.encode();
    OutputFile::write(placeOutput(request), bytes);

    Result result{.vertices = animation.getMesh().getVertexCount(), .bytes = bytes.size()};
    for (const graphics3d::VertexAnimationData3D::Clip& clip : animation.getClips()) {
        result.clips.push_back({.name = clip.name, .frames = clip.frameCount, .duration = clip.getDuration()});
    }

    return result;
}

std::filesystem::path VertexAnimationBaker::placeOutput(const Request& request) {
    const std::filesystem::path name(request.output);
    if (name.extension() != ".vertexanimation") {
        throw std::invalid_argument(std::format("The output \"{}\" is no vertex animation. Name a \".vertexanimation\" file.", request.output));
    }

    const std::filesystem::path path = request.app / "content" / name;
    std::filesystem::create_directories(path.parent_path());
    return path;
}

} // namespace haylen::tools::model
