#pragma once

#include <cstddef>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/graphics/ImageDecoders.hpp"

namespace haylen::graphics3d {

// Reads the light that a tool baked around the nodes of a glTF document, the probes of `HAYLEN_light_probes` and the reflections of `HAYLEN_reflection_probe`, into the grids and the probes that light the model.
class GltfProbes3D final {
  public:
    // The grid of a node that holds light probes. Throws `gltf::GltfReadError3D` for counts or light that a grid does not take.
    [[nodiscard]] static lighting3d::LightProbeGrid3D readGrid(const gltf::GltfDocument3D& document, std::size_t node);

    // Gives the nodes of a model their reflection probes, appends the faces of each to the textures and returns what each mirrors. Throws as `GltfEnvironment3D::read` does, and `gltf::GltfReadError3D` for a side of the faces that a probe does not take.
    [[nodiscard]] static std::vector<ModelData3D::Reflections> readReflections(const gltf::GltfDocument3D& document, const graphics::ImageDecoders& decoders, std::vector<ModelData3D::Texture>& textures, std::vector<ModelData3D::Node>& nodes);
};

} // namespace haylen::graphics3d
