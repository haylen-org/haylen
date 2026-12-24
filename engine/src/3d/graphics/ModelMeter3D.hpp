#pragma once

#include <cstddef>
#include <cstdint>

#include "3d/gltf/Diagnostics3D.hpp"
#include "3d/gltf/ValueMeter3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"

namespace haylen::graphics3d {

// Counts what a model makes of a glTF document against the limits of the load, since the parts of a model that share the data of the file each take values of their own, so a small file could fill the memory. Each call comes before the model reads what it names, and throws `gltf::GltfReadError3D` past a limit.
class ModelMeter3D final {
  public:
    // Keeps the document, which outlives it.
    ModelMeter3D(const gltf::GltfDocument3D& source, const gltf::GltfLimits3D& limits);

    ModelMeter3D(const ModelMeter3D&) = delete;
    ModelMeter3D& operator=(const ModelMeter3D&) = delete;

    // The vertices that the primitives of a mesh draw, their corners and the material of each one in every variant.
    void takeMesh(std::size_t mesh);

    // The keyframes of the channels of an animation.
    void takeAnimation(std::size_t animation);

    // The matrices of the joints of a skin.
    void takeSkin(std::size_t skin);

    // The matrices of the copies that a node places.
    void takeCopies(std::size_t node);

    // The nodes of the model, once it has this many.
    void checkNodes(std::size_t count) const;

  private:
    static constexpr std::uint64_t kMatrixBytes = 64;

    void takeAccessor(std::size_t accessor, std::uint64_t count);

    const gltf::GltfDocument3D& document;
    std::size_t mostNodes;
    gltf::Diagnostics3D diagnostics;
    gltf::ValueMeter3D values;
};

} // namespace haylen::graphics3d
